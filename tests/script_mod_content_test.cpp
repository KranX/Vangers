#include "script/game_data.h"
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
	Check(
		data.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error), "load data", error
	);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);

	ScriptHost host(engine, TEST_MODULE_DIR);
	Check(host.LoadMods("mods_data", &error), "load data mod", error);
	Check(host.Mods().size() == 1 && host.Mods()[0].name == "example", "data mod registered");

	Check(
		engine.LoadString(
			"assert(vangers.content.text == vangers.text, 'text alias') "
			"assert(vangers.content.toml == vangers.toml, 'toml alias') "
			"assert(vangers.content.text == vangers.data.text, 'data text alias') "
			"assert(vangers.content.toml == vangers.data.toml, 'data toml alias')",
			"content module aliases",
			&error
		),
		"content text and toml alias the module tables",
		error
	);

	const ItemDefinition *item = data.FindItem("MOD_CORN");
	Check(item != nullptr, "mod item exists");
	Check(item != nullptr && item->type == 120, "mod item type");
	Check(item != nullptr && item->param2 == 9, "mod item params");
	Check(data.ItemCount() == data.Items().size() + 1, "mod item count");

	double lua_item = 0;
	Check(
		engine.EvaluateNumber("vangers.data.item('MOD_CORN') and 1 or 0", &lua_item, &error),
		"lua mod item lookup",
		error
	);
	Check(lua_item == 1.0, "lua mod item exists");
	double lua_probe = 0;
	Check(
		engine.EvaluateNumber("vangers.mod_probe and 1 or 0", &lua_probe, &error),
		"lua mod probe lookup",
		error
	);
	Check(lua_probe == 1.0, "lua mod probe exists");

	Check(
		engine.LoadString(
			"local item = vangers.data.item('MOD_CORN') "
			"assert(type(item) == 'table', 'mod item table') "
			"assert(item.param1 == 7, 'mod item look') "
			"assert(vangers.data.item(120).name == 'MOD_CORN', 'mod item by type') "
			"assert(vangers.mod_probe.mod_data == true, 'mod ran') "
			"local ok, err = vangers.data.define_item({ "
			"  name = 'MOD_CORN', type = 121, size = 1, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'duplicate name') "
			"ok, err = vangers.data.define_item({ "
			"  name = 'MOD_OTHER', type = 120, size = 1, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'duplicate type') "
			"ok, err = vangers.data.define_item({ "
			"  name = 'MOD_BAD', type = 122, size = 9, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'bad size')",
			"mod data lua",
			&error
		),
		"mod item is visible and validated",
		error
	);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
