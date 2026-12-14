#include "core/tabutask_names.h"
#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/type_registry.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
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

	std::string error;

	TypeRegistry registry;
	Check(registry.AddBase(TypeCategory::Item, "TEST_GUN", 2, &error), "add base item", error);
	Check(registry.AddBase(TypeCategory::Mech, "TestMech", 1, &error), "add base mech", error);
	Check(registry.AddBase(TypeCategory::World, "TestWorld", 1, &error), "add base world", error);

	TypeRecord beacon;
	beacon.category = TypeCategory::Object;
	beacon.name = "example:object/beacon";
	beacon.source_mod = "example";
	Check(registry.Register(beacon, &error), "register scripted object", error);

	TypeRecord alpha;
	alpha.category = TypeCategory::Object;
	alpha.name = "example:object/alpha";
	alpha.source_mod = "example";
	Check(registry.Register(alpha, &error), "register second scripted object", error);

	Check(!registry.IsSealed(), "registry is open before seal");
	Check(registry.Seal(&error), "seal registry", error);
	Check(registry.IsSealed(), "registry is sealed");
	Check(registry.Seal(&error), "seal is idempotent", error);

	const TypeRecord *gun = registry.Find(TypeCategory::Item, "TEST_GUN");
	Check(gun != nullptr, "find base item by short name");
	Check(gun != nullptr && gun->name == "base:item/TEST_GUN", "base item canonical name");
	Check(gun != nullptr && gun->runtime_id == 2, "base item runtime id");
	Check(gun != nullptr && gun->legacy_id == 2, "base item legacy id");
	Check(
		registry.Find(TypeCategory::Item, "base:item/TEST_GUN") == gun,
		"find base item by canonical name"
	);
	Check(registry.Find(TypeCategory::Item, 2) == gun, "find base item by runtime id");
	Check(registry.Find(TypeCategory::Mech, "TEST_GUN") == nullptr, "category lookup is isolated");
	Check(registry.LegacyId(TypeCategory::Item, "TEST_GUN") == 2, "legacy id lookup");

	const TypeRecord *alpha_record = registry.Find(TypeCategory::Object, "example:alpha");
	Check(alpha_record != nullptr, "find scripted type by namespace alias");
	Check(
		alpha_record != nullptr && alpha_record->runtime_id == 0x10000, "first scripted runtime id"
	);
	const TypeRecord *beacon_record = registry.Find(TypeCategory::Object, "example:object/beacon");
	Check(beacon_record != nullptr, "find scripted type by canonical name");
	Check(
		beacon_record != nullptr && beacon_record->runtime_id == 0x10001,
		"scripted runtime ids are sorted by name"
	);
	Check(registry.Count(TypeCategory::Object) == 2, "object count");
	Check(registry.List(TypeCategory::Object).size() == 2, "object list");
	Check(registry.List(TypeCategory::Object)[0].name == "example:object/alpha", "list order");
	Check(registry.SimHash() != 0, "sim hash is set");
	Check(registry.ContentHash() != 0, "content hash is set");

	TypeRecord after_seal;
	after_seal.category = TypeCategory::Object;
	after_seal.name = "example:object/after";
	after_seal.source_mod = "example";
	error.clear();
	Check(!registry.Register(after_seal, &error), "sealed registry rejects registration");
	Check(!error.empty(), "sealed registration error", error);

	TypeRegistry duplicate_registry;
	Check(
		duplicate_registry.AddBase(TypeCategory::Item, "A", 1, &error),
		"add first duplicate base",
		error
	);
	error.clear();
	Check(
		!duplicate_registry.AddBase(TypeCategory::Item, "A", 2, &error),
		"duplicate base name rejected"
	);
	Check(!error.empty(), "duplicate base error", error);

	TypeRegistry name_registry;
	error.clear();
	TypeRecord bad_name;
	bad_name.category = TypeCategory::Object;
	bad_name.name = "example:object/../bad";
	bad_name.source_mod = "example";
	Check(!name_registry.Register(bad_name, &error), "path traversal type rejected");
	Check(!error.empty(), "path traversal error", error);

	error.clear();
	TypeRecord reserved;
	reserved.category = TypeCategory::Object;
	reserved.name = "vangers:object/test";
	reserved.source_mod = "vangers";
	Check(!name_registry.Register(reserved, &error), "reserved namespace rejected");
	Check(!error.empty(), "reserved namespace error", error);

	TypeRegistry hash_a;
	Check(hash_a.AddBase(TypeCategory::Item, "A", 1, &error), "hash base A", error);
	Check(hash_a.Seal(&error), "seal hash A", error);
	TypeRegistry hash_b;
	Check(hash_b.AddBase(TypeCategory::Item, "A", 1, &error), "hash base B", error);
	Check(hash_b.Seal(&error), "seal hash B", error);
	Check(hash_a.SimHash() == hash_b.SimHash(), "sim hash is deterministic");
	Check(hash_a.ContentHash() == hash_b.ContentHash(), "content hash is deterministic");

	TypeRegistry hash_extra;
	Check(hash_extra.AddBase(TypeCategory::Item, "A", 1, &error), "hash extra base", error);
	TypeRecord extra;
	extra.category = TypeCategory::Object;
	extra.name = "example:object/extra";
	extra.source_mod = "example";
	Check(hash_extra.Register(extra, &error), "hash extra registration", error);
	Check(hash_extra.Seal(&error), "seal hash extra", error);
	Check(hash_a.SimHash() != hash_extra.SimHash(), "sim hash changes with the catalog");

	GameData data;
	const std::string directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(directory, &error), "load synthetic game data", error);
	Check(
		data.TypeCatalogError().empty(), "base type catalog has no error", data.TypeCatalogError()
	);
	Check(data.SealTypes(&error), "seal game data base catalog", error);
	const TypeRegistry &types = data.Types();
	Check(types.IsSealed(), "game data base catalog is sealed");
	Check(types.Count(TypeCategory::Item) == 2, "base item count");
	Check(types.Count(TypeCategory::Mech) == 3, "base mech count");
	Check(types.Count(TypeCategory::World) == 2, "base world count");
	Check(types.Count(TypeCategory::Town) == 2, "base town count");
	Check(types.Count(TypeCategory::Passage) == 2, "base passage count");
	Check(types.Count(TypeCategory::Bunch) == 1, "base bunch count");
	Check(types.Count(TypeCategory::Music) == 10, "base music count");
	Check(types.Count(TypeCategory::Effect) == 9, "base effect count");
	Check(types.Count(TypeCategory::Sound) == 9, "base sound count");
	Check(types.Count(TypeCategory::Bullet) == 8, "base bullet count");
	Check(
		types.Find(TypeCategory::Bullet, "base:bullet/laser") != nullptr,
		"base bullet canonical lookup"
	);
	Check(types.Count(TypeCategory::Tabutask) == 20, "base tabutask work count");
	Check(
		types.Find(TypeCategory::Tabutask, "base:tabutask/deliver") != nullptr,
		"base tabutask canonical lookup"
	);
	Check(types.Count(TypeCategory::Model) == 4, "base model count");
	Check(
		types.Find(TypeCategory::Model, "base:model/Bug") != nullptr, "base model canonical lookup"
	);
	Check(
		data.FindModel("Ctor") != nullptr && data.FindModel("Ctor")->model_id == 2,
		"base model lookup by name"
	);
	Check(
		data.FindModel("3") != nullptr && data.FindModel("3")->name == "OxidizeMonk",
		"base model lookup by id"
	);
	Check(
		data.FindSound("explosion") != nullptr && data.FindSound("explosion")->legacy_id == 7 &&
			data.FindSound("explosion")->file.empty(),
		"base sound catalog"
	);
	Check(
		data.FindEffect("explosion") != nullptr && data.FindEffect("explosion")->effect_id == 7,
		"base effect catalog"
	);
	Check(
		types.Find(TypeCategory::Effect, "base:effect/explosion") != nullptr,
		"base effect canonical lookup"
	);
	Check(
		data.FindMusic("ST_INTRO") != nullptr &&
			data.FindMusic("ST_INTRO")->file == "resource/music/track02.ogg",
		"base music catalog"
	);
	Check(
		types.Find(TypeCategory::Item, "base:item/TEST_GUN") != nullptr, "base catalog item lookup"
	);

	data.SetExtTypesEnabled(true);
	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register game data with types", error);
	Check(
		engine.LoadString(
			"assert(type(vangers.content.types) == 'table', 'types table'); "
			"assert(vangers.content.types.sealed() == true, 'sealed'); "
			"assert(vangers.content.types.count('item') == 2, 'item count'); "
			"local gun = vangers.content.types.get('item', 'TEST_GUN'); "
			"assert(gun ~= nil, 'get short name'); "
			"assert(gun.name == 'base:item/TEST_GUN', 'canonical name'); "
			"assert(gun.category == 'item', 'category'); "
			"assert(gun.source == 'base', 'source'); "
			"assert(gun.legacy_id == 1, 'legacy id'); "
			"assert(gun.runtime_id == 1, 'runtime id'); "
			"assert(vangers.content.types.get('item', 'base:item/TEST_GUN').name == gun.name, "
			"'canonical get'); "
			"assert(vangers.content.types.get('item', 'base:TEST_GUN').name == gun.name, "
			"'base alias get'); "
			"assert(vangers.content.types.exists('item', 'TEST_GUN'), 'exists'); "
			"assert(vangers.content.types.legacy_id('item', 'TEST_GUN') == 1, 'legacy_id'); "
			"assert(vangers.content.types.count('world') == 2, 'world count'); "
			"assert(vangers.content.types.get('world', 'TestWorld').legacy_id == 1, 'world id'); "
			"assert(vangers.content.types.count('bunch') == 1, 'bunch count'); "
			"assert(vangers.content.types.get('bunch', 'Eleepods') ~= nil, 'bunch lookup'); "
			"assert(vangers.content.types.count('music') == 10, 'music count'); "
			"assert(vangers.content.types.get('music', 'ST_INTRO') ~= nil, 'music lookup'); "
			"local list = vangers.content.types.list('item'); "
			"assert(#list == 2, 'list length'); "
			"assert(list[1].name < list[2].name, 'list order'); "
			"assert(vangers.content.types.sim_hash() ~= 0, 'sim hash'); "
			"assert(vangers.content.types.content_hash() ~= 0, 'content hash'); "
			"assert(#vangers.content.types.categories() == 17, 'categories'); "
			"assert(vangers.content.types.count('model') == 4, 'model count'); "
			"assert(vangers.content.types.get('model', 'Ctor').legacy_id == 2, 'model id'); "
			"local ok = pcall(function() vangers.content.types.extra = 1 end); "
			"assert(not ok, 'types are read-only'); "
			"local ok2 = pcall(function() gun.name = 'x' end); "
			"assert(not ok2, 'records are read-only')",
			"types lua",
			&error
		),
		"types are visible in Lua",
		error
	);
	engine.Shutdown();

	GameData lua_pending;
	Check(lua_pending.LoadDirectory(directory, &error), "load Lua pending data", error);
	lua_pending.SetExtTypesEnabled(true);
	ScriptEngine lua_engine;
	Check(lua_engine.Initialize(&error), "initialize Lua pending engine", error);
	Check(lua_pending.RegisterLua(lua_engine, &error), "register Lua pending data", error);
	ScriptHost lua_host(lua_engine, TEST_SCRIPTS_DIR);
	Check(lua_host.Load("data/content.lua", &error), "load content module", error);
	Check(
		lua_engine.LoadString(
			"local ok, err = vangers.content.register({ objects = { "
			"{ name = 'lua:beacon', version = 3 } } }); "
			"assert(ok, err); "
			"assert(vangers.content.find('object', 'lua:beacon').version == 3, "
			"'lua content registry')",
			"lua content type",
			&error
		),
		"Lua content pack registers a type",
		error
	);
	Check(lua_pending.SealTypes(&error), "seal Lua pending types", error);
	const TypeRecord *lua_beacon = lua_pending.Types().Find(TypeCategory::Object, "lua:beacon");
	Check(lua_beacon != nullptr, "find Lua-registered type");
	Check(
		lua_beacon != nullptr && lua_beacon->name == "lua:object/beacon",
		"Lua-registered canonical name"
	);
	Check(lua_beacon != nullptr && lua_beacon->version == 3, "Lua-registered version");
	lua_engine.Shutdown();

	GameData off;
	Check(off.LoadDirectory(directory, &error), "load data for opt-out", error);
	ScriptEngine off_engine;
	Check(off_engine.Initialize(&error), "initialize opt-out engine", error);
	Check(off.RegisterLua(off_engine, &error), "register opt-out data", error);
	Check(
		off_engine.LoadString(
			"assert(vangers.content.types == nil, 'types are off by default')", "types opt-out", &error
		),
		"types are opt-in",
		error
	);
	off_engine.Shutdown();

	return failures == 0 ? 0 : 1;
}
