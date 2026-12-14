#include "script/game_data.h"
#include "script/script_engine.h"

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

	Check(
		engine.LoadString(
			"assert(type(vangers.content) == 'table') "
			"assert(type(vangers.content.data) == 'table') "
			"assert(type(vangers.content.text) == 'table', 'text module') "
			"assert(type(vangers.content.toml) == 'table', 'toml module') "
			"assert(type(vangers.content.packs) == 'table') "
			"assert(vangers.data == nil and vangers.text == nil and vangers.toml == nil) "
			"assert(vangers.require == nil)",
			"content module aliases",
			&error
		),
		"content namespace owns data/text/toml without old aliases",
		error
	);

	Check(
		engine.LoadString(
			"local item = vangers.content.data.item('TEST_GUN') "
			"assert(type(item) == 'table', 'base item table') "
			"assert(item.param2 == 50, 'base item lookup') "
			"local ok, err = vangers.content.data.define_item({ "
			"  name = 'MOD_CORN', type = 120, size = 1, count = 1, "
			"  steeler_full = 4, steeler_empty = 2, param1 = 7, param2 = 9 }) "
			"assert(ok, err) "
			"assert(vangers.content.data.item('MOD_CORN').param2 == 9, 'mod item table') "
			"assert(vangers.content.data.item(120).name == 'MOD_CORN', 'mod item by type') "
			"ok, err = vangers.content.data.define_item({ "
			"  name = 'MOD_CORN', type = 121, size = 1, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'duplicate name') "
			"ok, err = vangers.content.data.define_item({ "
			"  name = 'MOD_OTHER', type = 120, size = 1, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'duplicate type') "
			"ok, err = vangers.content.data.define_item({ "
			"  name = 'MOD_BAD', type = 122, size = 9, count = 1 }) "
			"assert(not ok and type(err) == 'string', 'bad size')",
			"mod data lua",
			&error
		),
		"content data validates Lua item definitions",
		error
	);

	const ItemDefinition *item = data.FindItem("MOD_CORN");
	Check(item != nullptr, "mod item exists");
	Check(item != nullptr && item->type == 120, "mod item type");
	Check(item != nullptr && item->param2 == 9, "mod item params");
	Check(data.ItemCount() == data.Items().size() + 1, "mod item count");
	Check(data.ModItems().size() == 1, "mod item listing");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
