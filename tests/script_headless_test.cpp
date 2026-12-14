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
	namespace core = vangers::core;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);

	HeadlessWorld world(data);
	Check(world.RegisterLua(engine, &error), "register simulation", error);

	double value = 0;
	Check(
		engine.EvaluateNumber("vangers.core == vangers.sim and 1 or 0", &value, &error),
		"core alias",
		error
	);
	Check(value == 1.0, "vangers.core aliases vangers.sim");
	Check(
		engine.EvaluateNumber(
			"vangers.world == vangers.sim and vangers.game == vangers.world and 1 or 0",
			&value,
			&error
		),
		"headless world aliases",
		error
	);
	Check(value == 1.0, "vangers.world, game and sim alias in headless");
	Check(
		engine.LoadString(
			"assert(type(vangers.sim.travel) == 'function', 'travel api')", "travel api", &error
		),
		"travel api exists",
		error
	);
	Check(
		engine.EvaluateNumber("vangers.sim.stock('TestTown', 'TEST_GUN')", &value, &error),
		"lua shop stock",
		error
	);
	Check(value == 3.0, "initial lua shop stock", std::to_string(value));

	const core::Shop *test_shop = world.FindShop("TestTown");
	Check(test_shop != nullptr, "test town shop");
	const core::ShopItem *trade_ammo =
		test_shop != nullptr ? test_shop->FindItem("TEST_AMMO") : nullptr;
	Check(
		trade_ammo != nullptr && trade_ammo->trade_price_word >= 0,
		"trade price word from escaves.prm"
	);
	const core::Shop *other_shop = world.FindShop("OtherTown");
	const core::ShopItem *demand_ammo =
		other_shop != nullptr ? other_shop->FindItem("TEST_AMMO") : nullptr;
	Check(demand_ammo != nullptr && demand_ammo->demanded, "demand from spots.prm");

	Check(
		engine.LoadString("vangers.sim.set_stage('TestTown', 2)", "set bunch stage", &error),
		"lua set stage",
		error
	);
	Check(world.Apply(&error), "apply bunch stage", error);
	Check(
		test_shop != nullptr && test_shop->CycleStage() == 2,
		"bunch stage applied",
		std::to_string(test_shop != nullptr ? test_shop->CycleStage() : -1)
	);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("headless/scenario.lua", &error), "load scenario", error);

	const EntityHandle buyer = world.Spawn("Buyer", "buyer", 0, 0, 10, 250);
	const EntityHandle npc = world.Spawn("Npc", "npc", 0, 0, 100, 0);
	Check(world.Alive(buyer), "buyer spawned");
	Check(world.Alive(npc), "npc spawned");

	// A purchase outside a town must be rejected without changing the entity.
	HeadlessCommand outside;
	outside.type = HeadlessCommandType::Buy;
	outside.entity = buyer;
	outside.town = "TestTown";
	outside.item = "TEST_GUN";
	outside.count = 1;
	Check(world.Submit(outside, &error), "submit outside buy", error);
	error.clear();
	Check(!world.Apply(&error), "buy outside town is rejected");
	Check(error.find("town") != std::string::npos, "outside buy error", error);
	Check(world.Get(buyer) != nullptr && world.Get(buyer)->credits == 250, "outside buy is atomic");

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
	Check(
		buyer_state != nullptr && buyer_state->inventory.Count("TEST_GUN") == 2, "buyer inventory"
	);

	const auto *shop_gun = world.FindShop("TestTown") != nullptr
							   ? world.FindShop("TestTown")->FindItem("TEST_GUN")
							   : nullptr;
	Check(shop_gun != nullptr && shop_gun->stock == 1, "shop stock after purchase");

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
	Check(
		replay_engine.LoadString(
			"vangers.sim.set_stage('TestTown', 2)", "replay bunch stage", &error
		),
		"replay set stage",
		error
	);
	Check(replay_world.Apply(&error), "replay apply stage", error);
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
			restored_buyer->inventory.Count("TEST_GUN") == 2,
		"restored buyer state"
	);
	Check(
		restored_buyer != nullptr && restored_buyer->world == "TestWorld" &&
			restored_buyer->town == "TestTown",
		"restored buyer location"
	);
	const HeadlessEntity *restored_npc = restored.Get(npc);
	Check(restored_npc != nullptr && restored_npc->x == 2, "restored npc state");

	const auto *restored_shop_gun = restored.FindShop("TestTown") != nullptr
										? restored.FindShop("TestTown")->FindItem("TEST_GUN")
										: nullptr;
	Check(restored_shop_gun != nullptr && restored_shop_gun->stock == 1, "restored shop stock");
	const core::Shop *restored_test_shop = restored.FindShop("TestTown");
	Check(
		restored_test_shop != nullptr && restored_test_shop->CycleStage() == 2,
		"restored bunch stage"
	);
	const core::Shop *restored_other_shop = restored.FindShop("OtherTown");
	const core::ShopItem *restored_demand_ammo =
		restored_other_shop != nullptr ? restored_other_shop->FindItem("TEST_AMMO") : nullptr;
	Check(restored_demand_ammo != nullptr && restored_demand_ammo->demanded, "restored demand");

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
			restored_buyer_after->inventory.Count("TEST_GUN") == 2,
		"restored script state prevents a second purchase"
	);
	const HeadlessEntity *restored_npc_after = restored.Get(npc);
	Check(
		restored_npc_after != nullptr && restored_npc_after->x == 3,
		"restored script keeps moving the npc"
	);

	// Selling uses the extracted core shop and the restored town/stock state.
	HeadlessCommand sell;
	sell.type = HeadlessCommandType::Sell;
	sell.entity = buyer;
	sell.item = "TEST_GUN";
	sell.count = 1;
	Check(restored.Submit(sell, &error), "submit sell", error);
	Check(restored.Apply(&error), "sell in restored town", error);
	const HeadlessEntity *sold_buyer = restored.Get(buyer);
	Check(
		sold_buyer != nullptr && sold_buyer->credits == 100,
		"credits after sell",
		std::to_string(sold_buyer != nullptr ? sold_buyer->credits : -1)
	);
	Check(
		sold_buyer != nullptr && sold_buyer->inventory.Count("TEST_GUN") == 1,
		"inventory after sell"
	);
	const auto *sold_shop_gun = restored.FindShop("TestTown") != nullptr
									? restored.FindShop("TestTown")->FindItem("TEST_GUN")
									: nullptr;
	Check(sold_shop_gun != nullptr && sold_shop_gun->stock == 2, "stock after sell");

	// Mech trade uses the headless shop mech pool seeded from car.prm. The Lua
	// binding mutates the entity's current mech and the shop credits atomically.
	const EntityHandle pilot = restored.Spawn("Pilot", "pilot", 0, 0, 10, 5000);
	Check(restored.Alive(pilot), "pilot spawned");
	Check(restored.EnterTown(pilot, "TestTown", &error), "pilot enters town", error);
	const std::string pilot_id = std::to_string(pilot.index);
	const std::string pilot_generation = std::to_string(pilot.generation);
	const std::string buy_mech_lua = "assert(vangers.sim.buy_mech(" + pilot_id + ", " +
									 pilot_generation + ", 'TestTown', 'TestMech'))";
	Check(restored_engine.LoadString(buy_mech_lua, "lua buy mech", &error), "lua buy mech", error);
	Check(restored.Apply(&error), "apply lua buy mech", error);
	Check(
		restored_engine.EvaluateNumber(
			"vangers.sim.get(" + pilot_id + ", " + pilot_generation +
				").mech == 'TestMech' "
				"and 1 or 0",
			&value,
			&error
		),
		"lua pilot mech",
		error
	);
	Check(value == 1.0, "lua pilot mech is TestMech");
	Check(
		restored_engine.EvaluateNumber(
			"vangers.sim.get(" + pilot_id + ", " + pilot_generation + ").credits", &value, &error
		),
		"lua pilot credits",
		error
	);
	Check(value == 4000.0, "lua pilot credits after mech buy", std::to_string(value));
	const HeadlessEntity *pilot_state = restored.Get(pilot);
	Check(
		pilot_state != nullptr && pilot_state->mech == "TestMech" && pilot_state->credits == 4000,
		"pilot mech state"
	);
	Check(
		restored_engine.EvaluateNumber(
			"vangers.sim.mech_stock('TestTown', 'TestMech')", &value, &error
		),
		"lua mech stock",
		error
	);
	Check(value == -1.0, "unlimited mech stock", std::to_string(value));

	// Mech state and the mech assortment survive save/load.
	std::string mech_save;
	Check(restored.Save(&mech_save, &error), "save mech world", error);
	HeadlessWorld mech_restored(data);
	Check(mech_restored.Load(mech_save, &error), "load mech world", error);
	const HeadlessEntity *mech_pilot = mech_restored.Get(pilot);
	Check(
		mech_pilot != nullptr && mech_pilot->mech == "TestMech" && mech_pilot->credits == 4000,
		"restored mech state"
	);
	Check(
		mech_restored.FindShop("TestTown") != nullptr &&
			mech_restored.FindShop("TestTown")->FindMech("TestMech") != nullptr,
		"restored mech assortment"
	);

	// Selling a mech credits its sell price and clears the current mech.
	const std::string sell_mech_lua =
		"assert(vangers.sim.sell_mech(" + pilot_id + ", " + pilot_generation + ", 'TestMech'))";
	Check(
		restored_engine.LoadString(sell_mech_lua, "lua sell mech", &error), "lua sell mech", error
	);
	Check(restored.Apply(&error), "apply lua sell mech", error);
	Check(
		restored_engine.EvaluateNumber(
			"vangers.sim.get(" + pilot_id + ", " + pilot_generation + ").mech == '' and 1 or 0",
			&value,
			&error
		),
		"lua sold mech",
		error
	);
	Check(value == 1.0, "lua sold mech is empty");
	Check(
		restored_engine.EvaluateNumber(
			"vangers.sim.get(" + pilot_id + ", " + pilot_generation + ").credits", &value, &error
		),
		"lua sold credits",
		error
	);
	Check(value == 4500.0, "lua credits after mech sell", std::to_string(value));

	// Off-screen/universe orders advance one passage leg per tick.
	const EntityHandle courier = restored.Spawn("Courier", "courier", 0, 0, 10, 0);
	Check(restored.Alive(courier), "courier spawned");
	Check(restored.EnterTown(courier, "TestTown", &error), "courier enters town", error);
	const std::string courier_id = std::to_string(courier.index);
	const std::string courier_generation = std::to_string(courier.generation);
	Check(
		restored_engine.LoadString(
			"assert(vangers.sim.order_travel(" + courier_id + ", " + courier_generation +
				", 'Second'))",
			"lua order travel",
			&error
		),
		"lua order travel",
		error
	);
	Check(restored.Tick(restored_hooks, 4, &error), "tick 4 order travel", error);
	const HeadlessEntity *courier_travelled = restored.Get(courier);
	Check(
		courier_travelled != nullptr && courier_travelled->world == "Second" &&
			courier_travelled->town.empty(),
		"universe travel order advances"
	);
	Check(
		restored_engine.LoadString(
			"assert(vangers.sim.order_enter_town(" + courier_id + ", " + courier_generation +
				", 'TestTown'))",
			"lua order enter town",
			&error
		),
		"lua order enter town",
		error
	);
	Check(restored.Tick(restored_hooks, 5, &error), "tick 5 order enter town", error);
	const HeadlessEntity *courier_entered = restored.Get(courier);
	Check(
		courier_entered != nullptr && courier_entered->world == "TestWorld" &&
			courier_entered->town == "TestTown",
		"universe enter town order completes"
	);
	Check(
		restored_engine.LoadString(
			"assert(vangers.sim.order_move(" + courier_id + ", " + courier_generation +
				", 77, 88))",
			"lua order move",
			&error
		),
		"lua order move",
		error
	);
	Check(restored.Tick(restored_hooks, 6, &error), "tick 6 order move", error);
	const HeadlessEntity *courier_moved = restored.Get(courier);
	Check(
		courier_moved != nullptr && courier_moved->x == 77 && courier_moved->y == 88,
		"universe move order applies"
	);
	const HeadlessEntity *sold_pilot = restored.Get(pilot);
	Check(
		sold_pilot != nullptr && sold_pilot->mech.empty() && sold_pilot->credits == 4500,
		"pilot mech sold"
	);

	// Real world graph: travel follows passages and clears the current town.
	HeadlessCommand travel;
	travel.type = HeadlessCommandType::Travel;
	travel.entity = buyer;
	travel.world = "Second";
	Check(restored.Submit(travel, &error), "submit travel", error);
	Check(restored.Apply(&error), "travel to second world", error);
	const HeadlessEntity *traveler = restored.Get(buyer);
	Check(
		traveler != nullptr && traveler->world == "Second" && traveler->town.empty(),
		"travel updates world/town"
	);

	HeadlessCommand outside_after_travel;
	outside_after_travel.type = HeadlessCommandType::Buy;
	outside_after_travel.entity = buyer;
	outside_after_travel.town = "TestTown";
	outside_after_travel.item = "TEST_GUN";
	outside_after_travel.count = 1;
	Check(restored.Submit(outside_after_travel, &error), "submit post-travel buy", error);
	error.clear();
	Check(!restored.Apply(&error), "post-travel buy is rejected");
	Check(error.find("town") != std::string::npos, "post-travel buy error", error);

	travel.world = "TestWorld";
	Check(restored.Submit(travel, &error), "submit return travel", error);
	Check(restored.Apply(&error), "return travel", error);
	Check(restored.EnterTown(buyer, "TestTown", &error), "enter town after travel", error);
	Check(
		restored.Get(buyer) != nullptr && restored.Get(buyer)->world == "TestWorld" &&
			restored.Get(buyer)->town == "TestTown",
		"returned location"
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
		after_reject != nullptr && after_reject->inventory.Count("TEST_GUN") == 2,
		"inventory unchanged after reject"
	);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
