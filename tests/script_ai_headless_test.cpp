#include "script/game_data.h"
#include "script/headless_save.h"
#include "script/headless_world.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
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

void RunTicks(
	vangers::script::HeadlessWorld &world,
	vangers::script::LuaGameplayHooks &hooks,
	std::uint64_t from,
	std::uint64_t to,
	std::string *error
) {
	for (std::uint64_t tick = from; tick <= to; ++tick) {
		Check(world.Tick(hooks, tick, error), "tick " + std::to_string(tick), *error);
	}
}

bool MakeSession(
	vangers::script::GameData &data,
	vangers::script::ScriptEngine &engine,
	vangers::script::HeadlessWorld &world,
	vangers::script::ScriptHost *&host,
	vangers::script::LuaGameplayHooks *&hooks,
	std::string *error
) {
	Check(engine.Initialize(error), "initialize engine", *error);
	Check(data.RegisterLua(engine, error), "register data", *error);
	Check(world.RegisterLua(engine, error), "register simulation", *error);
	host = new vangers::script::ScriptHost(engine, TEST_SCRIPTS_DIR);
	Check(host->Load("ai/universe.lua", error), "load ai policy", *error);
	Check(host->Load("headless/ai.lua", error), "load ai driver", *error);
	hooks = new vangers::script::LuaGameplayHooks(engine);
	return failures == 0;
}

struct Spawned {
	vangers::script::EntityHandle handle;
	std::string world;
	std::string town;
};

std::vector<Spawned> SpawnNpcs(vangers::script::HeadlessWorld &world) {
	std::vector<Spawned> npcs;
	for (int i = 0; i < 6; ++i) {
		const std::string name = "TestNpc" + std::to_string(i);
		vangers::script::EntityHandle handle =
			world.Spawn(name, "npc", i * 10, -i * 10, 100, 0, "TestWorld");
		npcs.push_back({handle, "TestWorld", ""});
	}
	for (int i = 0; i < 4; ++i) {
		const std::string name = "SecondNpc" + std::to_string(i);
		vangers::script::EntityHandle handle =
			world.Spawn(name, "npc", i * 10, i * 10, 100, 0, "Second");
		npcs.push_back({handle, "Second", ""});
	}
	return npcs;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine_a;
	HeadlessWorld world_a(data);
	ScriptHost *host_a = nullptr;
	LuaGameplayHooks *hooks_a = nullptr;
	MakeSession(data, engine_a, world_a, host_a, hooks_a, &error);
	const std::vector<Spawned> npcs_a = SpawnNpcs(world_a);
	RunTicks(world_a, *hooks_a, 1, 40, &error);

	ScriptEngine engine_b;
	HeadlessWorld world_b(data);
	ScriptHost *host_b = nullptr;
	LuaGameplayHooks *hooks_b = nullptr;
	MakeSession(data, engine_b, world_b, host_b, hooks_b, &error);
	const std::vector<Spawned> npcs_b = SpawnNpcs(world_b);
	RunTicks(world_b, *hooks_b, 1, 40, &error);

	std::string bundle_a;
	std::string bundle_b;
	Check(SaveHeadlessState(world_a, engine_a, &bundle_a, &error), "save ai bundle a", error);
	Check(SaveHeadlessState(world_b, engine_b, &bundle_b, &error), "save ai bundle b", error);
	Check(bundle_a == bundle_b, "headless AI replay is deterministic");

	int moved = 0;
	for (const Spawned &npc : npcs_a) {
		const HeadlessEntity *entity = world_a.Get(npc.handle);
		Check(entity != nullptr, "AI NPC exists");
		if (entity != nullptr && (entity->world != npc.world || entity->town != npc.town)) {
			++moved;
		}
	}
	Check(moved > 0, "headless AI moved at least one NPC");

	// Restore the world, script state and RNG streams, then continue. The
	// restored run must match the continuous run byte for byte.
	ScriptEngine engine_c;
	HeadlessWorld world_c(data);
	Check(engine_c.Initialize(&error), "initialize restored engine", error);
	Check(LoadHeadlessState(world_c, engine_c, bundle_a, &error), "load ai bundle", error);
	Check(data.RegisterLua(engine_c, &error), "register restored data", error);
	Check(world_c.RegisterLua(engine_c, &error), "register restored simulation", error);
	ScriptHost host_c(engine_c, TEST_SCRIPTS_DIR);
	Check(host_c.Load("ai/universe.lua", &error), "load restored ai policy", error);
	Check(host_c.Load("headless/ai.lua", &error), "load restored ai driver", error);
	LuaGameplayHooks hooks_c(engine_c);

	RunTicks(world_b, *hooks_b, 41, 60, &error);
	RunTicks(world_c, hooks_c, 41, 60, &error);

	std::string bundle_b_end;
	std::string bundle_c_end;
	Check(SaveHeadlessState(world_b, engine_b, &bundle_b_end, &error), "save ai b end", error);
	Check(SaveHeadlessState(world_c, engine_c, &bundle_c_end, &error), "save ai c end", error);
	Check(bundle_b_end == bundle_c_end, "restored AI continues deterministically");

	// The pure policy accepts explicit lists and leaves actor state untouched.
	Check(
		engine_a.LoadString(
			"ai_check = vangers.ai.universe.choose("
			"{world='TestWorld', town=''}, {'TestWorld','Second'}, "
			"{[1]={name='TestTown', world='TestWorld'}}, "
			"vangers.rng.legacy('ai.check'))",
			"pure AI policy",
			&error
		),
		"call pure AI policy",
		error
	);
	double action = 0;
	Check(
		engine_a.EvaluateNumber(
			"(ai_check.action == 'enter_town' or ai_check.action == 'travel') and 1 or 0",
			&action,
			&error
		),
		"pure AI policy result",
		error
	);
	Check(action == 1.0, "pure AI policy chooses an order");

	for (bool bunch_kill_flag : {false, true}) {
		for (int killer_count = 0; killer_count <= 3; ++killer_count) {
			for (bool sleeping : {false, true}) {
				const bool expected =
					core::KillerEligible(bunch_kill_flag, killer_count, sleeping);
				double actual = 0;
				Check(
					engine_a.EvaluateNumber(
						std::string("(vangers.ai.universe.killer_eligible(") +
							(bunch_kill_flag ? "true" : "false") + ", " +
							std::to_string(killer_count) + ", " +
							(sleeping ? "true" : "false") + ") and 1 or 0)",
						&actual,
						&error
					),
					"killer eligibility evaluate",
					error
				);
				Check(
					(actual != 0.0) == expected,
					"killer eligibility shadow"
				);
			}
		}
	}

	for (bool caravan_mech : {false, true}) {
		for (bool bunch_unable : {false, true}) {
			for (bool has_artifact : {false, true}) {
				for (bool has_part : {false, true}) {
					const core::CaravanCargo expected =
						core::ChooseCaravanCargo(
							caravan_mech,
							bunch_unable,
							has_artifact,
							has_part
						);
					const char *expected_name = "none";
					if (expected == core::CaravanCargo::Artifact) {
						expected_name = "artifact";
					} else if (expected == core::CaravanCargo::MechosPart) {
						expected_name = "mech_part";
					}
					double actual = 0;
					Check(
						engine_a.EvaluateNumber(
							std::string("(vangers.ai.universe.caravan_cargo(") +
								(caravan_mech ? "true" : "false") + ", " +
								(bunch_unable ? "true" : "false") + ", " +
								(has_artifact ? "true" : "false") + ", " +
								(has_part ? "true" : "false") + ") == '" +
								expected_name + "' and 1 or 0)",
							&actual,
							&error
						),
						"caravan cargo evaluate",
						error
					);
					Check(actual == 1.0, "caravan cargo shadow");
				}
			}
		}
	}

	delete hooks_a;
	delete host_a;
	delete hooks_b;
	delete host_b;
	return failures == 0 ? 0 : 1;
}
