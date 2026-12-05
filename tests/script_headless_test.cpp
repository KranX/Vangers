#include "script/game_data.h"
#include "script/gameplay_hooks.h"
#include "script/headless_world.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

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

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);

	HeadlessWorld world(data);
	Check(world.RegisterLua(engine, &error), "register simulation", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("headless/scenario.lua", &error), "load scenario", error);

	const EntityHandle buyer = world.Spawn("Buyer", "buyer", 0, 0, 10, 250);
	const EntityHandle npc = world.Spawn("Npc", "npc", 0, 0, 100, 0);
	Check(world.Alive(buyer), "buyer spawned");
	Check(world.Alive(npc), "npc spawned");

	LuaGameplayHooks hooks(engine);
	Check(world.Tick(hooks, 1, &error), "tick 1", error);
	Check(world.Tick(hooks, 2, &error), "tick 2", error);

	const HeadlessEntity *buyer_state = world.Get(buyer);
	Check(buyer_state != nullptr, "buyer state exists");
	Check(
		buyer_state != nullptr && buyer_state->credits == 50,
		"buyer credits",
		std::to_string(buyer_state != nullptr ? buyer_state->credits : -1)
	);
	Check(buyer_state != nullptr && buyer_state->inventory.at("TEST_GUN") == 2, "buyer inventory");

	const HeadlessEntity *npc_state = world.Get(npc);
	Check(
		npc_state != nullptr && npc_state->x == 2,
		"npc moved",
		std::to_string(npc_state != nullptr ? npc_state->x : -1)
	);

	std::string save;
	Check(world.Save(&save, &error), "save world", error);
	std::string script_state;
	Check(engine.SaveState(&script_state, &error), "save script state", error);

	// Deterministic replay: an identical fresh session must produce identical
	// world and script state bytes.
	ScriptEngine replay_engine;
	Check(replay_engine.Initialize(&error), "initialize replay engine", error);
	Check(data.RegisterLua(replay_engine, &error), "register replay data", error);
	HeadlessWorld replay_world(data);
	Check(replay_world.RegisterLua(replay_engine, &error), "register replay simulation", error);
	ScriptHost replay_host(replay_engine, TEST_SCRIPTS_DIR);
	Check(replay_host.Load("headless/scenario.lua", &error), "load replay scenario", error);
	const EntityHandle replay_buyer = replay_world.Spawn("Buyer", "buyer", 0, 0, 10, 250);
	const EntityHandle replay_npc = replay_world.Spawn("Npc", "npc", 0, 0, 100, 0);
	LuaGameplayHooks replay_hooks(replay_engine);
	Check(replay_world.Tick(replay_hooks, 1, &error), "replay tick 1", error);
	Check(replay_world.Tick(replay_hooks, 2, &error), "replay tick 2", error);
	std::string replay_save;
	std::string replay_script_state;
	Check(replay_world.Save(&replay_save, &error), "save replay world", error);
	Check(replay_engine.SaveState(&replay_script_state, &error), "save replay script state", error);
	Check(replay_save == save, "world replay is deterministic");
	Check(replay_script_state == script_state, "script replay is deterministic");
	Check(replay_world.Get(replay_buyer) != nullptr, "replay buyer exists");
	Check(replay_world.Get(replay_npc) != nullptr, "replay npc exists");
	replay_engine.Shutdown();

	HeadlessWorld restored(data);
	Check(restored.Load(save, &error), "load world", error);
	const HeadlessEntity *restored_buyer = restored.Get(buyer);
	Check(restored_buyer != nullptr, "restored buyer exists");
	Check(
		restored_buyer != nullptr && restored_buyer->credits == 50 &&
			restored_buyer->inventory.at("TEST_GUN") == 2,
		"restored buyer state"
	);
	const HeadlessEntity *restored_npc = restored.Get(npc);
	Check(restored_npc != nullptr && restored_npc->x == 2, "restored npc state");

	ScriptEngine restored_engine;
	Check(restored_engine.Initialize(&error), "initialize restored engine", error);
	Check(restored_engine.LoadState(script_state, &error), "load script state", error);
	Check(data.RegisterLua(restored_engine, &error), "register restored data", error);
	Check(restored.RegisterLua(restored_engine, &error), "register restored simulation", error);
	ScriptHost restored_host(restored_engine, TEST_SCRIPTS_DIR);
	Check(restored_host.Load("headless/scenario.lua", &error), "load restored scenario", error);

	LuaGameplayHooks restored_hooks(restored_engine);
	Check(restored.Tick(restored_hooks, 3, &error), "restored tick", error);
	const HeadlessEntity *restored_buyer_after = restored.Get(buyer);
	Check(
		restored_buyer_after != nullptr && restored_buyer_after->credits == 50 &&
			restored_buyer_after->inventory.at("TEST_GUN") == 2,
		"restored script state prevents a second purchase"
	);
	const HeadlessEntity *restored_npc_after = restored.Get(npc);
	Check(
		restored_npc_after != nullptr && restored_npc_after->x == 3,
		"restored script keeps moving the npc"
	);
	restored_engine.Shutdown();

	// A command that fails validation must not partially change the entity.
	HeadlessCommand expensive;
	expensive.type = HeadlessCommandType::Buy;
	expensive.entity = buyer;
	expensive.town = "TestTown";
	expensive.item = "TEST_GUN";
	expensive.count = 3;
	Check(world.Submit(expensive, &error), "submit expensive buy", error);
	error.clear();
	Check(!world.Apply(&error), "expensive buy is rejected");
	Check(error.find("credits") != std::string::npos, "expensive buy error", error);
	const HeadlessEntity *after_reject = world.Get(buyer);
	Check(after_reject != nullptr && after_reject->credits == 50, "credits unchanged after reject");
	Check(
		after_reject != nullptr && after_reject->inventory.at("TEST_GUN") == 2,
		"inventory unchanged after reject"
	);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
