#include "script/live_session.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

class WorldSink: public vangers::script::LiveCommandSink {
  public:
	explicit WorldSink(std::map<std::uint32_t, vangers::core::ActorState> &actors)
		: actors_(actors) {}

	bool Apply(const vangers::script::LiveCommand &command, std::string *error) override {
		auto found = actors_.find(command.actor_id);
		if (found == actors_.end()) {
			if (error != nullptr) {
				*error = "unknown desync actor";
			}
			return false;
		}
		vangers::core::ActorState &actor = found->second;
		switch (command.type) {
		case vangers::script::LiveCommandType::AddItem:
			return actor.inventory.Add(command.item, command.count, error);
		case vangers::script::LiveCommandType::RemoveItem:
			return actor.inventory.Remove(command.item, command.count, error);
		case vangers::script::LiveCommandType::Move:
			actor.x = command.x;
			actor.y = command.y;
			return true;
		default:
			if (error != nullptr) {
				*error = "unsupported desync command";
			}
			return false;
		}
	}

  private:
	std::map<std::uint32_t, vangers::core::ActorState> &actors_;
};

std::map<std::uint32_t, vangers::core::ActorState> MakeWorld() {
	std::map<std::uint32_t, vangers::core::ActorState> world;
	vangers::core::ActorState player;
	player.id = 1;
	player.name = "Player";
	player.kind = "player";
	player.world = "TestWorld";
	player.town = "TestTown";
	player.armor = 100;
	player.max_armor = 100;
	player.energy = 300;
	player.max_energy = 400;
	player.credits = 100;
	std::string error;
	player.inventory.Add("TEST_GUN", 2, &error);
	world.emplace(player.id, player);

	vangers::core::ActorState npc;
	npc.id = 2;
	npc.name = "Npc";
	npc.kind = "vanger";
	npc.world = "TestWorld";
	npc.town = "TestTown";
	npc.armor = 50;
	npc.max_armor = 50;
	npc.energy = 50;
	npc.max_energy = 50;
	world.emplace(npc.id, npc);
	return world;
}

struct NetRun {
	std::vector<std::uint64_t> hashes;
	std::map<std::uint32_t, vangers::core::ActorState> world;
	std::map<std::uint32_t, vangers::core::ActorState> world_at_six;
	std::string state_at_six;
};

bool LoadReplayScript(vangers::script::ScriptEngine &engine, std::string *error) {
	return engine.LoadString(
		R"lua(
vangers.events.on("world.tick", function(ev)
	local roll = vangers.rng.int("net_desync", 3)
	vangers.save.set("net_roll", roll)
	if ev.tick % 2 == 0 then
		local ok, err = vangers.game.command.add_item(1, "TEST_GUN", 1)
		assert(ok, err)
	end
	if ev.tick % 3 == 0 then
		local ok, err = vangers.game.command.move(2, ev.tick * 7, ev.tick * 5)
		assert(ok, err)
	end
end)
)lua",
		"net desync script",
		error
	);
}

// Runs ticks [from, to]. `energy_delta_tick` injects an external actor-state
// difference before publishing that tick, simulating a lost or corrupted
// snapshot on one peer.
bool RunTicks(
	NetRun *run,
	std::uint64_t from,
	std::uint64_t to,
	std::uint64_t energy_delta_tick,
	std::uint64_t save_tick,
	std::string *error
) {
	using namespace vangers::script;

	run->world = MakeWorld();
	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	if (!session.Initialize(error)) {
		Check(false, "initialize desync session", *error);
		return false;
	}
	if (!LoadReplayScript(session.Engine(), error)) {
		Check(false, "load desync script", *error);
		return false;
	}
	WorldSink sink(run->world);
	session.SetCommandSink(&sink);

	for (std::uint64_t tick = from; tick <= to; ++tick) {
		if (tick == energy_delta_tick) {
			run->world[1].energy += 1;
		}
		std::vector<vangers::core::ActorState> actors;
		actors.reserve(run->world.size());
		for (const auto &entry : run->world) {
			actors.push_back(entry.second);
		}
		if (!session.SetActors(std::move(actors), error)) {
			Check(false, "publish desync actors", *error);
			return false;
		}
		if (!session.Tick(tick, error)) {
			Check(false, "tick desync session", *error);
			return false;
		}
		for (const LiveCommandResult &result : session.CommandResults()) {
			Check(result.applied, "desync command applied", result.error);
		}
		run->hashes.push_back(session.StateHash());
		if (tick == save_tick) {
			run->world_at_six = run->world;
			if (!session.SaveScriptState(&run->state_at_six, error)) {
				Check(false, "save desync state", *error);
				return false;
			}
		}
	}
	session.Shutdown();
	return true;
}

// Reconnects from a saved state: loads the reference state into a fresh
// session and continues with the reference actor world.
bool ResumeFromState(
	NetRun *run,
	const NetRun &reference,
	std::uint64_t from,
	std::uint64_t to,
	std::string *error
) {
	using namespace vangers::script;

	run->world = reference.world_at_six;
	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	if (!session.Initialize(error)) {
		Check(false, "initialize resumed session", *error);
		return false;
	}
	if (!LoadReplayScript(session.Engine(), error)) {
		Check(false, "load resumed script", *error);
		return false;
	}
	if (!session.LoadScriptState(reference.state_at_six, error)) {
		Check(false, "load resumed state", *error);
		return false;
	}
	WorldSink sink(run->world);
	session.SetCommandSink(&sink);

	for (std::uint64_t tick = from; tick <= to; ++tick) {
		std::vector<vangers::core::ActorState> actors;
		actors.reserve(run->world.size());
		for (const auto &entry : run->world) {
			actors.push_back(entry.second);
		}
		if (!session.SetActors(std::move(actors), error)) {
			Check(false, "publish resumed actors", *error);
			return false;
		}
		if (!session.Tick(tick, error)) {
			Check(false, "tick resumed session", *error);
			return false;
		}
		for (const LiveCommandResult &result : session.CommandResults()) {
			Check(result.applied, "resumed command applied", result.error);
		}
		run->hashes.push_back(session.StateHash());
	}
	session.Shutdown();
	return true;
}

std::size_t FirstMismatch(
	const std::vector<std::uint64_t> &left,
	const std::vector<std::uint64_t> &right
) {
	const std::size_t count = std::min(left.size(), right.size());
	for (std::size_t index = 0; index < count; ++index) {
		if (left[index] != right[index]) {
			return index + 1;
		}
	}
	return left.size() == right.size() ? 0 : count + 1;
}

} // namespace

int main() {
	using namespace vangers::script;

	NetRun reference;
	std::string error;
	Check(
		RunTicks(&reference, 1, 12, 0, 6, &error),
		"reference desync run",
		error
	);
	Check(reference.hashes.size() == 12, "reference tick count");

	NetRun divergent;
	error.clear();
	Check(
		RunTicks(&divergent, 1, 12, 6, 0, &error),
		"divergent desync run",
		error
	);
	Check(
		FirstMismatch(reference.hashes, divergent.hashes) == 6,
		"desync is detected on the first divergent tick",
		std::to_string(FirstMismatch(reference.hashes, divergent.hashes))
	);

	NetRun resumed;
	error.clear();
	Check(
		ResumeFromState(&resumed, reference, 7, 12, &error),
		"resume from reference state",
		error
	);
	Check(resumed.hashes.size() == 6, "resumed tick count");
	std::vector<std::uint64_t> reference_tail(
		reference.hashes.begin() + 6,
		reference.hashes.end()
	);
	Check(
		resumed.hashes == reference_tail,
		"restored peer reconverges without a desync"
	);

	Check(!reference.state_at_six.empty(), "reference state is saved");

	return failures == 0 ? 0 : 1;
}
