#include "core/state_hash.h"
#include "script/live_session.h"
#include "script/script_engine.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>
#include <utility>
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

std::string HashToHex(std::uint64_t value) {
	static const char digits[] = "0123456789abcdef";
	std::string text(16, '0');
	for (int i = 0; i < 16; ++i) {
		text[15 - i] = digits[value & 0xfu];
		value >>= 4;
	}
	return text;
}

class WorldSink: public vangers::script::LiveCommandSink {
  public:
	explicit WorldSink(std::map<std::uint32_t, vangers::core::ActorState> &actors)
		: actors_(actors) {}

	bool Apply(const vangers::script::LiveCommand &command, std::string *error) override {
		auto found = actors_.find(command.actor_id);
		if (found == actors_.end()) {
			if (error != nullptr) {
				*error = "unknown replay actor";
			}
			return false;
		}

		vangers::core::ActorState &actor = found->second;
		switch (command.type) {
		case vangers::script::LiveCommandType::AddItem:
			++adds;
			return actor.inventory.Add(command.item, command.count, error);
		case vangers::script::LiveCommandType::RemoveItem:
			++removes;
			return actor.inventory.Remove(command.item, command.count, error);
		case vangers::script::LiveCommandType::Move:
			++moves;
			actor.x = command.x;
			actor.y = command.y;
			return true;
		case vangers::script::LiveCommandType::SetEnergy:
			++energy_sets;
			actor.energy = std::max(0, std::min(command.count, actor.max_energy));
			return true;
		case vangers::script::LiveCommandType::SetOxygen:
			++oxygen_sets;
			actor.oxygen = std::max(0, std::min(command.count, actor.max_oxygen));
			return true;
		default:
			if (error != nullptr) {
				*error = "unsupported replay command";
			}
			return false;
		}
	}

	int adds = 0;
	int removes = 0;
	int moves = 0;
	int energy_sets = 0;
	int oxygen_sets = 0;

  private:
	std::map<std::uint32_t, vangers::core::ActorState> &actors_;
};

struct LiveRun {
	std::vector<std::uint64_t> hashes;
	std::string script_state;
	std::uint32_t rng_state = 0;
	std::uint64_t world_hash = 0;
	int adds = 0;
	int removes = 0;
	int moves = 0;
	int energy_sets = 0;
	int oxygen_sets = 0;
};

bool EvaluateUInt32(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	std::uint32_t *value
) {
	std::string error;
	double number = 0;
	if (!engine.EvaluateNumber(expression, &number, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	*value = static_cast<std::uint32_t>(number);
	return true;
}

bool RunLive(LiveRun *out) {
	using namespace vangers::script;
	namespace core = vangers::core;

	std::map<std::uint32_t, core::ActorState> world;
	core::ActorState player;
	player.id = 1;
	player.name = "Player";
	player.kind = "player";
	player.world = "TestWorld";
	player.town = "TestTown";
	player.x = 10;
	player.y = 20;
	player.armor = 100;
	player.max_armor = 120;
	player.has_unit = true;
	player.energy = 300;
	player.max_energy = 400;
	player.oxygen = 50;
	player.max_oxygen = 100;
	player.volume = 7;
	player.max_volume = 10;
	player.mech_type = 3;
	player.credits = 500;
	std::string error;
	if (!player.inventory.Add("TEST_GUN", 2, &error)) {
		Check(false, "player inventory", error);
		return false;
	}
	world.emplace(player.id, player);

	core::ActorState npc;
	npc.id = 2;
	npc.name = "Npc";
	npc.kind = "vanger";
	npc.world = "TestWorld";
	npc.town = "TestTown";
	npc.x = 1;
	npc.y = 2;
	npc.armor = 80;
	npc.energy = 10;
	npc.max_energy = 100;
	npc.oxygen = 5;
	npc.max_oxygen = 50;
	world.emplace(npc.id, npc);

	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	if (!session.Initialize(&error)) {
		Check(false, "initialize live session", error);
		return false;
	}

	LiveShop shop;
	shop.open = true;
	shop.town = "TestTown";
	shop.items.push_back(LiveShopItem{"TEST_GUN", 100, 40, 7, 9});
	shop.mechs.push_back(LiveShopMech{"TEST_MECH", 5, 1000, 400, 0, 1, 2, false});
	shop.owned_mechs.push_back(LiveShopMech{"TEST_MECH_OLD", 5, 1, 250, 0, 1, 2, true});
	session.SetShop(shop);

	WorldSink sink(world);
	session.SetCommandSink(&sink);

	if (!session.Engine().LoadString(
			R"lua(
vangers.events.on("world.tick", function(ev)
	local roll = vangers.rng.int("live_replay", 4) + 1
	vangers.save.set("replay_roll", roll)
	vangers.save.set("replay_tick", ev.tick)
	if ev.tick % 2 == 0 then
		local ok, err = vangers.world.command.add_item(1, "TEST_GUN", roll)
		assert(ok, err)
	else
		local ok, err = vangers.world.command.remove_item(1, "TEST_GUN", 1)
		assert(ok, err)
	end
	if ev.tick % 5 == 0 then
		local ok, err = vangers.world.command.move(2, ev.tick * 11, ev.tick * 13)
		assert(ok, err)
	end
	if ev.tick % 4 == 0 then
		local ok, err = vangers.world.command.set_energy(2, 100 + ev.tick)
		assert(ok, err)
		local ok2, err2 = vangers.world.command.set_oxygen(2, ev.tick)
		assert(ok2, err2)
	end
	vangers.save.set("replay_hash_in_event", vangers.world.state_hash())
end)
)lua",
			"live replay script",
			&error
		)) {
		Check(false, "load live replay script", error);
		return false;
	}

	out->hashes.reserve(40);
	for (std::uint64_t tick = 1; tick <= 40; ++tick) {
		std::vector<core::ActorState> actors;
		actors.reserve(world.size());
		for (const auto &entry : world) {
			actors.push_back(entry.second);
		}
		if (!session.SetActors(std::move(actors), &error)) {
			Check(false, "publish replay actors", error);
			return false;
		}
		if (!session.Tick(tick, &error)) {
			Check(false, "tick live replay", error);
			return false;
		}

		for (const LiveCommandResult &result : session.CommandResults()) {
			Check(result.applied, "replay command applied", result.error);
		}
		out->hashes.push_back(session.StateHash());

		if (tick == 10 || tick == 40) {
			const std::string expected = HashToHex(session.StateHash());
			if (!session.Engine().LoadString(
					"assert(vangers.world.state_hash() == '" + expected +
						"', 'state hash mismatch')",
					"live state hash",
					&error
				)) {
				Check(false, "lua live state hash", error);
				return false;
			}
		}
	}

	if (!session.Engine().SaveState(&out->script_state, &error)) {
		Check(false, "save replay script state", error);
		return false;
	}
	if (!EvaluateUInt32(
			session.Engine(), "vangers.rng.get_state('live_replay')", &out->rng_state
		)) {
		return false;
	}

	core::StateHasher world_hasher;
	world_hasher.AddUInt32(static_cast<std::uint32_t>(world.size()));
	for (const auto &entry : world) {
		core::HashActor(world_hasher, entry.second);
	}
	out->world_hash = world_hasher.Value();
	out->adds = sink.adds;
	out->removes = sink.removes;
	out->moves = sink.moves;
	out->energy_sets = sink.energy_sets;
	out->oxygen_sets = sink.oxygen_sets;

	session.Shutdown();
	return true;
}

} // namespace

int main() {
	LiveRun first;
	LiveRun second;
	Check(RunLive(&first), "first live replay run");
	Check(RunLive(&second), "second live replay run");

	Check(first.hashes.size() == 40, "first replay ticks");
	Check(first.hashes == second.hashes, "live replay hashes are identical");
	Check(!first.script_state.empty(), "first replay script state");
	Check(first.script_state == second.script_state, "live replay script state is identical");
	Check(first.rng_state == second.rng_state, "live replay RNG state is identical");
	Check(first.world_hash == second.world_hash, "live replay world state is identical");
	Check(
		first.adds == second.adds && first.removes == second.removes &&
			first.moves == second.moves && first.energy_sets == second.energy_sets &&
			first.oxygen_sets == second.oxygen_sets,
		"live replay command counts are identical"
	);
	Check(
		first.adds > 0 && first.removes > 0 && first.moves > 0 && first.energy_sets > 0 &&
			first.oxygen_sets > 0,
		"live replay exercised commands"
	);

	if (!first.hashes.empty()) {
		Check(first.hashes.front() != first.hashes.back(), "live replay changed state");
	}

	// A single mutated field must change the snapshot hash. This guards the
	// hash from silently ignoring a state domain.
	{
		using namespace vangers::script;
		namespace core = vangers::core;
		LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		std::string error;
		Check(session.Initialize(&error), "sensitivity session", error);
		core::ActorState actor;
		actor.id = 1;
		actor.name = "Sensitive";
		actor.kind = "vanger";
		actor.world = "TestWorld";
		actor.credits = 10;
		Check(session.SetActors({actor}, &error), "sensitivity actor", error);
		Check(session.Tick(5, &error), "sensitivity tick", error);
		const std::uint64_t before = session.StateHash();
		actor.credits = 11;
		Check(session.SetActors({actor}, &error), "sensitivity update", error);
		const std::uint64_t after = session.StateHash();
		Check(before != after, "credits change alters state hash");

		actor.credits = 10;
		actor.inventory.Clear();
		Check(actor.inventory.Add("TEST_GUN", 1, &error), "sensitivity inventory", error);
		Check(session.SetActors({actor}, &error), "sensitivity inventory update", error);
		const std::uint64_t inventory_hash = session.StateHash();
		Check(inventory_hash != before, "inventory change alters state hash");

		session.Shutdown();
	}

	return failures == 0 ? 0 : 1;
}
