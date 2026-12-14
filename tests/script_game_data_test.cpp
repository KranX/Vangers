#include "script/game_data.h"
#include "script/script_engine.h"

#include <cmath>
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
	const std::string directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(directory, &error), "load synthetic game data", error);
	Check(data.IsLoaded(), "game data is loaded");
	Check(data.Items().size() == 2, "item count");
	Check(data.Mechs().size() == 3, "mech count");
	Check(data.Worlds().size() == 2, "world count");
	Check(data.Towns().size() == 2, "town count");
	Check(data.Passages().size() == 2, "passage count");

	const ItemDefinition *gun = data.FindItem("TEST_GUN");
	Check(gun != nullptr, "find item by name");
	Check(gun != nullptr && gun->type == 2, "item type");
	Check(gun != nullptr && gun->size == 2 && gun->count == 3, "item size/count");
	Check(gun != nullptr && gun->param2 == 50, "item params");

	const ItemDefinition *ammo = data.FindItem("4");
	Check(ammo != nullptr && ammo->name == "TEST_AMMO", "find item by type");
	Check(data.FindItem("MISSING") == nullptr, "missing item is null");

	const MechDefinition *mech = data.FindMech("TestMech");
	Check(mech != nullptr, "find mech by name");
	Check(mech != nullptr && mech->max_armor == 100, "mech armor");
	Check(mech != nullptr && mech->box[0] == 2, "mech box");
	Check(mech != nullptr && mech->category == 0, "main mech category");

	const MechDefinition *ruffa = data.FindMech("2");
	Check(ruffa != nullptr && ruffa->name == "Ruffa", "find mech by type");
	Check(ruffa != nullptr && ruffa->category == 1, "ruffa category");

	const WorldDefinition *world = data.FindWorld("TestWorld");
	Check(world != nullptr && world->x_power == 3 && world->y_power == 4, "world powers");
	Check(data.FindWorld("Missing") == nullptr, "missing world is null");

	const PriceDefinition *price = data.FindPrice("TestTown", "TEST_GUN");
	Check(price != nullptr && price->buy == 100 && price->sell == 50, "price lookup");
	Check(data.FindPrice("Missing", "TEST_GUN") == nullptr, "missing town price is null");

	const TownDefinition *test_town = data.FindTown("TestTown");
	Check(test_town != nullptr, "find escave");
	Check(test_town != nullptr && test_town->kind == TownKind::Escave, "escave kind");
	Check(
		test_town != nullptr && test_town->world == "TestWorld" && test_town->x == 0 &&
			test_town->y == 0,
		"escave position"
	);
	Check(
		test_town != nullptr && test_town->bios == "Eleepods" && test_town->cycle_count == 1,
		"escave bunch"
	);
	Check(
		test_town != nullptr && test_town->cycle_names.size() == 1 &&
			test_town->cycle_names[0] == "Test Cycle",
		"escave cycle name"
	);
	Check(
		test_town != nullptr && test_town->trades.size() == 1 &&
			test_town->trades[0].item == "TEST_AMMO" &&
			test_town->trades[0].target_town == "OtherTown",
		"escave trade list"
	);
	Check(test_town != nullptr && test_town->demands.empty(), "escave has no demands");

	const TownDefinition *other_town = data.FindTown("OtherTown");
	Check(other_town != nullptr && other_town->kind == TownKind::Spot, "spot kind");
	Check(
		other_town != nullptr && other_town->demands.size() == 1 &&
			other_town->demands[0] == "TEST_AMMO",
		"spot demand list"
	);
	Check(data.FindTown("Missing") == nullptr, "missing town is null");

	const PassageDefinition *passage = data.FindPassage("TestWorld", "Second");
	Check(passage != nullptr, "find passage");
	Check(
		passage != nullptr && passage->name == "T2S" && passage->x == 0 && passage->y == 0,
		"passage fields"
	);
	Check(data.FindPassage("Second", "TestWorld") != nullptr, "reverse passage");
	Check(data.FindPassage("Missing", "Second") == nullptr, "missing passage is null");

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register game data", error);

	Check(
		engine.LoadString(
			"assert(vangers.content.data.item_count() == 2, 'item_count'); "
			"assert(vangers.content.data.mech_count() == 3, 'mech_count'); "
			"assert(vangers.content.data.world_count() == 2, 'world_count'); "
			"assert(vangers.content.data.town_count() == 2, 'town_count'); "
			"assert(vangers.content.data.passage_count() == 2, 'passage_count'); "
			"assert(vangers.content.data.items.TEST_GUN.size == 2, 'items.TEST_GUN.size'); "
			"assert(vangers.content.data.items.TEST_GUN.param2 == 50, 'items.TEST_GUN.param2'); "
			"assert(vangers.content.data.mechs.TestMech.max_armor == 100, 'mechs.TestMech.max_armor'); "
			"assert(vangers.content.data.mechs.TestMech.box[1] == 2, 'mechs.TestMech.box[1]'); "
			"assert(vangers.content.data.worlds.TestWorld.x_size == 8, 'worlds.TestWorld.x_size'); "
			"assert(vangers.content.data.towns.TestTown.bios == 'Eleepods', 'town bios'); "
			"assert(vangers.content.data.towns.TestTown.cycle_count == 1, 'town cycles'); "
			"assert(vangers.content.data.towns.TestTown.cycle_names[1] == 'Test Cycle', 'cycle name'); "
			"assert(vangers.content.data.towns.TestTown.trades[1].item == 'TEST_AMMO', 'trade item'); "
			"assert(vangers.content.data.towns.TestTown.trades[1].target_town == 'OtherTown', "
			"'trade target'); "
			"assert(vangers.content.data.towns.OtherTown.demands[1] == 'TEST_AMMO', 'demand item'); "
			"assert(vangers.content.data.town('OtherTown').kind_name == 'spot', 'town kind'); "
			"assert(vangers.content.data.passages.T2S.to_world == 'Second', 'passage table'); "
			"assert(vangers.content.data.passage('Second', 'TestWorld').name == 'S2T', 'passage()'); "
			"assert(vangers.content.data.prices.TestTown.TEST_GUN.buy == 100, "
			"'prices.TestTown.TEST_GUN.buy'); "
			"assert(vangers.content.data.price('TestTown', 'TEST_GUN').sell == 50, 'price()'); "
			"assert(vangers.content.data.item('TEST_AMMO').count == 5, 'item()'); "
			"assert(vangers.content.data.mech('Ruffa').category == 1, 'mech()'); "
			"local ok = pcall(function() vangers.content.data.items.TEST_GUN.size = 99 end); "
			"assert(not ok, 'nested read-only'); "
			"local ok2 = pcall(function() vangers.content.data.custom = 1 end); "
			"assert(not ok2, 'data read-only'); "
			"assert(type(vangers.content) == 'table', 'content namespace'); "
			"assert(type(vangers.content.text) == 'table', 'text namespace'); "
			"assert(type(vangers.content.toml) == 'table', 'toml namespace'); "
			"vangers.content.probe = 1; "
			"assert(vangers.content.probe == 1, 'content namespace writable')",
			"game data lua",
			&error
		),
		"game data is visible in Lua",
		error
	);

	double value = 0;
	Check(
		engine.EvaluateNumber("vangers.content.data.price('OtherTown', 'TEST_GUN').buy", &value, &error),
		"lua price lookup",
		error
	);
	Check(std::fabs(value - 120.0) < 1e-9, "lua price value", std::to_string(value));

	GameData missing;
	error.clear();
	Check(!missing.LoadDirectory(directory + "/missing", &error), "missing data directory fails");
	Check(!error.empty(), "missing data directory reports an error", error);
	error.clear();
	Check(!missing.RegisterLua(engine, &error), "unloaded data cannot be registered");
	Check(!error.empty(), "unloaded data reports an error", error);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
