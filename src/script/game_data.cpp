#include "game_data.h"

#include "core/bullet_names.h"
#include "core/effect_names.h"
#include "core/tabutask_names.h"
#include "script_engine.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include <toml.hpp>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

const char *const PRM_SIGNATURE = "uniVang-ParametersFile_Ver_1";

// Startup type packs are authored content, not a general file import. Keep the
// scan bounded so a hostile or broken pack cannot exhaust memory or startup
// time before the registry is sealed.
constexpr std::size_t kMaxContentPackDirectories = 256;
constexpr std::uintmax_t kMaxManifestBytes = 256u * 1024u;
constexpr std::uintmax_t kMaxContentFileBytes = 16u * 1024u * 1024u;
constexpr std::size_t kMaxPackDefinitions = 4096;
constexpr std::size_t kMaxManifestListEntries = 64;
constexpr std::size_t kMaxManifestStringBytes = 64;

bool ReadFile(const std::string &path, std::string *data, std::string *error) {
	std::ifstream input(path, std::ios::binary);
	if (!input) {
		if (error != nullptr) {
			*error = "cannot open data file: " + path;
		}
		return false;
	}

	std::ostringstream buffer;
	buffer << input.rdbuf();
	if (input.bad()) {
		if (error != nullptr) {
			*error = "cannot read data file: " + path;
		}
		return false;
	}
	*data = buffer.str();

	if (data->size() >= 3 && static_cast<unsigned char>((*data)[0]) == 0xEF &&
		static_cast<unsigned char>((*data)[1]) == 0xBB &&
		static_cast<unsigned char>((*data)[2]) == 0xBF) {
		data->erase(0, 3);
	}
	return true;
}

bool FileExists(const std::string &path) {
	std::ifstream input(path, std::ios::binary);
	return static_cast<bool>(input);
}

bool Tokenize(const std::string &text, std::vector<std::string> *tokens, std::string *error) {
	tokens->clear();
	std::string current;
	bool block_comment = false;
	bool line_comment = false;
	bool quoted = false;

	auto flush = [&]() {
		if (!current.empty()) {
			tokens->push_back(current);
			current.clear();
		}
	};

	for (std::size_t i = 0; i < text.size(); ++i) {
		const char character = text[i];

		if (block_comment) {
			if (character == '*' && i + 1 < text.size() && text[i + 1] == '/') {
				block_comment = false;
				++i;
			}
			continue;
		}
		if (line_comment) {
			if (character == '\n') {
				line_comment = false;
			}
			continue;
		}
		if (quoted) {
			if (character == '"') {
				quoted = false;
				flush();
			} else {
				current.push_back(character);
			}
			continue;
		}

		if (character == '/' && i + 1 < text.size() && text[i + 1] == '*') {
			flush();
			block_comment = true;
			++i;
			continue;
		}
		if (character == '/' && i + 1 < text.size() && text[i + 1] == '/') {
			flush();
			line_comment = true;
			++i;
			continue;
		}
		if (character == '"') {
			flush();
			quoted = true;
			continue;
		}
		if (std::isspace(static_cast<unsigned char>(character)) || character == ',') {
			flush();
			continue;
		}
		current.push_back(character);
	}

	if (block_comment || quoted) {
		if (error != nullptr) {
			*error = "unterminated comment or quoted string in data file";
		}
		return false;
	}
	flush();
	return true;
}

bool ParseInt(std::string_view token, int *value, const std::string &path, std::string *error) {
	int parsed = 0;
	const char *begin = token.data();
	const char *end = begin + token.size();
	const auto result = std::from_chars(begin, end, parsed);
	if (result.ec != std::errc() || result.ptr != end) {
		if (error != nullptr) {
			*error = "invalid integer in " + path + ": '" + std::string(token) + "'";
		}
		return false;
	}
	*value = parsed;
	return true;
}

bool ReadTokens(const std::string &path, std::vector<std::string> *tokens, std::string *error) {
	std::string text;
	if (!ReadFile(path, &text, error)) {
		return false;
	}
	if (!Tokenize(text, tokens, error)) {
		return false;
	}
	if (tokens->empty() || (*tokens)[0] != PRM_SIGNATURE) {
		if (error != nullptr) {
			*error = "bad PRM signature in " + path;
		}
		return false;
	}
	return true;
}

std::string JoinPath(const std::string &directory, const char *file) {
	if (directory.empty()) {
		return file;
	}
	const char last = directory.back();
	if (last == '/' || last == '\\') {
		return directory + file;
	}
	return directory + "/" + file;
}

bool PackSectionCategory(std::string_view section, TypeCategory *category) {
	struct Section {
		std::string_view name;
		TypeCategory category;
	};
	static const Section sections[] = {
		{"objects", TypeCategory::Object},
		{"effects", TypeCategory::Effect},
		{"bullets", TypeCategory::Bullet},
		{"sensors", TypeCategory::Sensor},
		{"engines", TypeCategory::Engine},
		{"worlds", TypeCategory::World},
		{"towns", TypeCategory::Town},
		{"passages", TypeCategory::Passage},
		{"bunches", TypeCategory::Bunch},
		{"mechs", TypeCategory::Mech},
		{"items", TypeCategory::Item},
		{"devices", TypeCategory::Device},
		{"tabutasks", TypeCategory::Tabutask},
		{"music", TypeCategory::Music},
		{"sounds", TypeCategory::Sound},
		{"messages", TypeCategory::Message},
	};
	for (const Section &candidate : sections) {
		if (candidate.name == section) {
			*category = candidate.category;
			return true;
		}
	}
	return false;
}

bool SafeModelName(std::string_view name) {
	if (name.empty() || name.size() > 64) {
		return false;
	}
	if (name.find('\0') != std::string_view::npos || name.find("..") != std::string_view::npos ||
		name.find('/') != std::string_view::npos || name.find('\\') != std::string_view::npos ||
		name.find(':') != std::string_view::npos) {
		return false;
	}
	return true;
}

bool SafeRelativeContentPath(const std::string &text) {
	if (text.empty()) {
		return false;
	}
	if (text.find('\0') != std::string::npos || text.find('\\') != std::string::npos ||
		text.find(':') != std::string::npos) {
		return false;
	}
	const std::filesystem::path path(text);
	if (path.is_absolute() || path.has_root_name() || path.has_root_directory()) {
		return false;
	}
	for (const std::filesystem::path &part : path) {
		if (part == "..") {
			return false;
		}
	}
	return true;
}

// Reduces "mod:sound/name" and "mod:name" to the stable short key used by
// data-only sound and music catalogs.
std::string ShortModKey(std::string_view key) {
	const std::size_t colon = key.find(':');
	if (colon == std::string_view::npos) {
		return std::string(key);
	}
	std::string_view leaf = key.substr(colon + 1);
	const std::size_t slash = leaf.rfind('/');
	if (slash != std::string_view::npos) {
		leaf = leaf.substr(slash + 1);
	}
	std::string result(key.substr(0, colon + 1));
	result.append(leaf);
	return result;
}

bool ParseNumericKey(std::string_view key, int *value) {
	int parsed = 0;
	const char *begin = key.data();
	const char *end = begin + key.size();
	const auto result = std::from_chars(begin, end, parsed);
	if (result.ec != std::errc() || result.ptr != end) {
		return false;
	}
	*value = parsed;
	return true;
}

void SetIntField(lua_State *L, const char *name, int value) {
	lua_pushinteger(L, value);
	lua_setfield(L, -2, name);
}

void SetStringField(lua_State *L, const char *name, const std::string &value) {
	lua_pushlstring(L, value.data(), value.size());
	lua_setfield(L, -2, name);
}

int ReadOnlyError(lua_State *L) {
	return luaL_error(L, "table is read-only");
}

int ReadOnlyLen(lua_State *L) {
	lua_pushvalue(L, lua_upvalueindex(1));
	lua_pushinteger(L, static_cast<lua_Integer>(lua_rawlen(L, -1)));
	return 1;
}

// Replaces the table at `table_index` with a read-only proxy. The original
// table is kept as the proxy's __index target, so reads work but writes and
// new keys always fail. __len keeps `#records` and `ipairs` working through
// the proxy.
void WrapReadOnly(lua_State *L, int table_index) {
	lua_newtable(L); // proxy
	lua_newtable(L); // metatable
	lua_pushvalue(L, table_index);
	lua_setfield(L, -2, "__index");
	lua_pushvalue(L, table_index);
	lua_pushcclosure(L, ReadOnlyLen, 1);
	lua_setfield(L, -2, "__len");
	lua_pushcfunction(L, ReadOnlyError);
	lua_setfield(L, -2, "__newindex");
	lua_setmetatable(L, -2);
	lua_remove(L, table_index);
}

void PushItemTable(lua_State *L, const ItemDefinition &item) {
	lua_newtable(L);
	SetStringField(L, "name", item.name);
	SetIntField(L, "type", item.type);
	SetIntField(L, "status", item.status);
	SetIntField(L, "steeler_full", item.steeler_full);
	SetIntField(L, "steeler_empty", item.steeler_empty);
	SetIntField(L, "size", item.size);
	SetIntField(L, "count", item.count);
	SetIntField(L, "param1", item.param1);
	SetIntField(L, "param2", item.param2);
}

void PushMechTable(lua_State *L, const MechDefinition &mech) {
	lua_newtable(L);
	SetStringField(L, "name", mech.name);
	SetIntField(L, "type", mech.type);
	SetIntField(L, "price", mech.price);
	SetIntField(L, "sell_price", mech.sell_price);
	lua_newtable(L);
	for (int i = 0; i < 4; ++i) {
		lua_pushinteger(L, mech.box[i]);
		lua_seti(L, -2, i + 1);
	}
	lua_setfield(L, -2, "box");
	SetIntField(L, "max_speed", mech.max_speed);
	SetIntField(L, "max_armor", mech.max_armor);
	SetIntField(L, "max_energy", mech.max_energy);
	SetIntField(L, "delta_energy", mech.delta_energy);
	SetIntField(L, "drop_energy", mech.drop_energy);
	SetIntField(L, "drop_time", mech.drop_time);
	SetIntField(L, "max_fire", mech.max_fire);
	SetIntField(L, "max_water", mech.max_water);
	SetIntField(L, "max_oxigen", mech.max_oxigen);
	SetIntField(L, "max_fly", mech.max_fly);
	SetIntField(L, "max_damage", mech.max_damage);
	SetIntField(L, "max_teleport", mech.max_teleport);
	SetIntField(L, "category", mech.category);
}

void PushWorldTable(lua_State *L, const WorldDefinition &world) {
	lua_newtable(L);
	SetStringField(L, "name", world.name);
	SetIntField(L, "x_power", world.x_power);
	SetIntField(L, "y_power", world.y_power);
	SetIntField(L, "x_size", 1 << world.x_power);
	SetIntField(L, "y_size", 1 << world.y_power);
}

void PushPriceTable(lua_State *L, const PriceDefinition &price) {
	lua_newtable(L);
	SetIntField(L, "buy", price.buy);
	SetIntField(L, "sell", price.sell);
}

void PushTownTable(lua_State *L, const TownDefinition &town) {
	lua_newtable(L);
	SetStringField(L, "name", town.name);
	SetStringField(L, "world", town.world);
	SetIntField(L, "kind", static_cast<int>(town.kind));
	SetStringField(L, "kind_name", town.kind == TownKind::Escave ? "escave" : "spot");
	SetIntField(L, "x", town.x);
	SetIntField(L, "y", town.y);
	SetStringField(L, "treasure", town.treasure);
	SetStringField(L, "bios", town.bios);
	SetIntField(L, "cycle_count", town.cycle_count);

	lua_newtable(L);
	for (std::size_t i = 0; i < town.cycle_names.size(); ++i) {
		lua_pushlstring(L, town.cycle_names[i].data(), town.cycle_names[i].size());
		lua_seti(L, -2, static_cast<lua_Integer>(i + 1));
	}
	lua_setfield(L, -2, "cycle_names");

	lua_newtable(L);
	for (std::size_t i = 0; i < town.trades.size(); ++i) {
		lua_newtable(L);
		SetStringField(L, "item", town.trades[i].item);
		SetStringField(L, "target_town", town.trades[i].target_town);
		lua_seti(L, -2, static_cast<lua_Integer>(i + 1));
	}
	lua_setfield(L, -2, "trades");

	lua_newtable(L);
	for (std::size_t i = 0; i < town.demands.size(); ++i) {
		lua_pushlstring(L, town.demands[i].data(), town.demands[i].size());
		lua_seti(L, -2, static_cast<lua_Integer>(i + 1));
	}
	lua_setfield(L, -2, "demands");
}

void PushPassageTable(lua_State *L, const PassageDefinition &passage) {
	lua_newtable(L);
	SetStringField(L, "name", passage.name);
	SetStringField(L, "from_world", passage.from_world);
	SetStringField(L, "to_world", passage.to_world);
	SetIntField(L, "x", passage.x);
	SetIntField(L, "y", passage.y);
}

void PushTypeRecord(lua_State *L, const TypeRecord &record) {
	lua_newtable(L);
	SetStringField(L, "name", record.name);
	SetStringField(L, "category", TypeCategorySlug(record.category));
	SetStringField(L, "source", record.source_mod);
	SetIntField(L, "runtime_id", static_cast<int>(record.runtime_id));
	if (record.legacy_id >= 0) {
		SetIntField(L, "legacy_id", record.legacy_id);
	}
	SetIntField(L, "version", static_cast<int>(record.version));
	if (!record.model.empty()) {
		SetStringField(L, "model", record.model);
	}
	if (!record.template_name.empty()) {
		SetStringField(L, "template", record.template_name);
	}
	if (record.source_mod != "base") {
		SetIntField(L, "radius", record.radius);
		SetIntField(L, "height", record.height);
	}
	lua_pushinteger(L, static_cast<lua_Integer>(record.sim_hash));
	lua_setfield(L, -2, "sim_hash");
	lua_pushinteger(L, static_cast<lua_Integer>(record.content_hash));
	lua_setfield(L, -2, "content_hash");
	if (!record.state_schema.empty()) {
		lua_newtable(L);
		for (std::size_t i = 0; i < record.state_schema.size(); ++i) {
			const EntityStateFieldSchema &field = record.state_schema[i];
			lua_newtable(L);
			SetStringField(L, "name", field.name);
			SetStringField(L, "type", EntityStateFieldTypeName(field.type));
			lua_pushinteger(L, static_cast<lua_Integer>(field.min_value));
			lua_setfield(L, -2, "min");
			lua_pushinteger(L, static_cast<lua_Integer>(field.max_value));
			lua_setfield(L, -2, "max");
			SetIntField(L, "max_length", field.max_text_bytes);
			lua_pushboolean(L, field.required ? 1 : 0);
			lua_setfield(L, -2, "required");
			lua_pushboolean(L, field.opaque ? 1 : 0);
			lua_setfield(L, -2, "opaque");
			lua_seti(L, -2, static_cast<lua_Integer>(i + 1));
		}
		lua_setfield(L, -2, "state");
	}
}

GameData *DataFromUpvalue(lua_State *L) {
	return static_cast<GameData *>(lua_touserdata(L, lua_upvalueindex(1)));
}

const TypeRegistry *TypesFromUpvalue(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	return data != nullptr ? &data->Types() : nullptr;
}

TypeCategory CategoryFromLua(lua_State *L, int index) {
	const char *text = luaL_checkstring(L, index);
	TypeCategory category = TypeCategory::Object;
	if (!ParseTypeCategory(text, &category)) {
		luaL_error(L, "unknown type category: %s", text);
	}
	return category;
}

int LuaTypesGet(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	const TypeCategory category = CategoryFromLua(L, 1);
	const char *name = luaL_checkstring(L, 2);
	const TypeRecord *record = types->Find(category, name);
	if (record == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushTypeRecord(L, *record);
	WrapReadOnly(L, lua_gettop(L));
	return 1;
}

int LuaTypesRegister(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	if (lua_type(L, 1) != LUA_TTABLE) {
		return luaL_error(L, "type registration expects a table");
	}
	lua_getfield(L, 1, "category");
	if (!lua_isstring(L, -1)) {
		lua_pop(L, 1);
		return luaL_error(L, "type registration category must be a string");
	}
	TypeCategory category;
	const std::string category_text = lua_tostring(L, -1);
	const bool category_ok = ParseTypeCategory(category_text, &category);
	lua_pop(L, 1);
	if (!category_ok) {
		return luaL_error(L, "unknown type category: %s", category_text.c_str());
	}
	lua_getfield(L, 1, "name");
	if (!lua_isstring(L, -1)) {
		lua_pop(L, 1);
		return luaL_error(L, "type registration name must be a string");
	}
	const std::string name = lua_tostring(L, -1);
	lua_pop(L, 1);

	TypeRecord record;
	record.category = category;
	record.name = name;
	record.source_mod.clear();
	lua_getfield(L, 1, "version");
	if (!lua_isnil(L, -1)) {
		if (!lua_isinteger(L, -1)) {
			lua_pop(L, 1);
			return luaL_error(L, "type registration version must be an integer");
		}
		const lua_Integer version = lua_tointeger(L, -1);
		if (version < 1 || version > 0xffffffffll) {
			lua_pop(L, 1);
			return luaL_error(L, "type registration version is out of range");
		}
		record.version = static_cast<std::uint32_t>(version);
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "legacy_id");
	if (!lua_isnil(L, -1)) {
		lua_pop(L, 1);
		return luaL_error(L, "mod types cannot claim legacy_id");
	}
	lua_pop(L, 1);
	if (category == TypeCategory::Object) {
		lua_getfield(L, 1, "model");
		if (!lua_isnil(L, -1)) {
			if (!lua_isstring(L, -1)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration model must be a string");
			}
			const std::string model = lua_tostring(L, -1);
			if (!SafeModelName(model)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration model must be a safe game.lst name");
			}
			record.model = model;
		}
		lua_pop(L, 1);
	}
	if (category == TypeCategory::Bullet || category == TypeCategory::Device) {
		lua_getfield(L, 1, "template");
		if (!lua_isnil(L, -1)) {
			if (!lua_isstring(L, -1)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration template must be a string");
			}
			const std::string base_name = lua_tostring(L, -1);
			if (!SafeModelName(base_name)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration template must be a safe name");
			}
			if (category == TypeCategory::Bullet && data->FindBullet(base_name) == nullptr) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration bullet template is unknown");
			}
			record.template_name = base_name;
		}
		lua_pop(L, 1);
	}
	if (category == TypeCategory::Sensor || category == TypeCategory::Engine) {
		lua_getfield(L, 1, "radius");
		if (!lua_isnil(L, -1)) {
			if (!lua_isinteger(L, -1)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration radius must be an integer");
			}
			const lua_Integer radius = lua_tointeger(L, -1);
			if (radius < 1 || radius > 512) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration radius is out of range");
			}
			record.radius = static_cast<int>(radius);
		}
		lua_pop(L, 1);
		lua_getfield(L, 1, "height");
		if (!lua_isnil(L, -1)) {
			if (!lua_isinteger(L, -1)) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration height must be an integer");
			}
			const lua_Integer height = lua_tointeger(L, -1);
			if (height < 1 || height > 2048) {
				lua_pop(L, 1);
				return luaL_error(L, "type registration height is out of range");
			}
			record.height = static_cast<int>(height);
		}
		lua_pop(L, 1);
	}

	std::string error;
	if (!data->RegisterType(record, &error)) {
		return luaL_error(L, "type registration failed: %s", error.c_str());
	}
	lua_pushboolean(L, true);
	return 1;
}

int LuaTypesList(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	const TypeCategory category = CategoryFromLua(L, 1);
	const std::vector<TypeRecord> records = types->List(category);
	lua_newtable(L);
	for (std::size_t index = 0; index < records.size(); ++index) {
		PushTypeRecord(L, records[index]);
		WrapReadOnly(L, lua_gettop(L));
		lua_seti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	WrapReadOnly(L, lua_gettop(L));
	return 1;
}

int LuaTypesExists(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	const TypeCategory category = CategoryFromLua(L, 1);
	const char *name = luaL_checkstring(L, 2);
	lua_pushboolean(L, types->Find(category, name) != nullptr);
	return 1;
}

int LuaTypesCount(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(types->Count(CategoryFromLua(L, 1))));
	return 1;
}

int LuaTypesLegacyId(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	const TypeCategory category = CategoryFromLua(L, 1);
	const char *name = luaL_checkstring(L, 2);
	const std::int32_t legacy_id = types->LegacyId(category, name);
	if (legacy_id < 0) {
		lua_pushnil(L);
		return 1;
	}
	lua_pushinteger(L, static_cast<lua_Integer>(legacy_id));
	return 1;
}

int LuaTypesSimHash(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(types->SimHash()));
	return 1;
}

int LuaTypesContentHash(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(types->ContentHash()));
	return 1;
}

int LuaTypesSealed(lua_State *L) {
	const TypeRegistry *types = TypesFromUpvalue(L);
	if (types == nullptr) {
		return luaL_error(L, "vangers.types is unavailable");
	}
	lua_pushboolean(L, types->IsSealed());
	return 1;
}

int LuaTypesCategories(lua_State *L) {
	lua_newtable(L);
	static const TypeCategory categories[] = {
		TypeCategory::Object,
		TypeCategory::Effect,
		TypeCategory::Bullet,
		TypeCategory::Sensor,
		TypeCategory::Engine,
		TypeCategory::World,
		TypeCategory::Town,
		TypeCategory::Passage,
		TypeCategory::Bunch,
		TypeCategory::Mech,
		TypeCategory::Item,
		TypeCategory::Device,
		TypeCategory::Tabutask,
		TypeCategory::Music,
		TypeCategory::Sound,
		TypeCategory::Message,
		TypeCategory::Model,
	};
	for (std::size_t index = 0; index < sizeof(categories) / sizeof(categories[0]); ++index) {
		lua_pushstring(L, TypeCategoryName(categories[index]));
		lua_seti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	WrapReadOnly(L, lua_gettop(L));
	return 1;
}

const ItemDefinition *FindItemByLuaValue(lua_State *L, GameData *data) {
	if (lua_type(L, 1) == LUA_TNUMBER) {
		const int type = static_cast<int>(lua_tointeger(L, 1));
		return data->FindItem(std::to_string(type));
	}

	const char *key = luaL_checkstring(L, 1);
	return data->FindItem(key);
}

const MechDefinition *FindMechByLuaValue(lua_State *L, GameData *data) {
	if (lua_type(L, 1) == LUA_TNUMBER) {
		const int type = static_cast<int>(lua_tointeger(L, 1));
		for (const MechDefinition &mech : data->Mechs()) {
			if (mech.type == type) {
				return &mech;
			}
		}
		return nullptr;
	}

	const char *key = luaL_checkstring(L, 1);
	return data->FindMech(key);
}

int LuaDataItem(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const ItemDefinition *item = FindItemByLuaValue(L, data);
	if (item == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushItemTable(L, *item);
	return 1;
}

int LuaDataMech(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const MechDefinition *mech = FindMechByLuaValue(L, data);
	if (mech == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushMechTable(L, *mech);
	return 1;
}

int LuaDataWorld(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const char *key = luaL_checkstring(L, 1);
	const WorldDefinition *world = data->FindWorld(key);
	if (world == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushWorldTable(L, *world);
	return 1;
}

int LuaDataPrice(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const char *town = luaL_checkstring(L, 1);
	const char *item = luaL_checkstring(L, 2);
	const PriceDefinition *price = data->FindPrice(town, item);
	if (price == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushPriceTable(L, *price);
	return 1;
}

int LuaDataTown(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const char *key = luaL_checkstring(L, 1);
	const TownDefinition *town = data->FindTown(key);
	if (town == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushTownTable(L, *town);
	return 1;
}

int LuaDataPassage(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const char *from = luaL_checkstring(L, 1);
	const char *to = luaL_checkstring(L, 2);
	const PassageDefinition *passage = data->FindPassage(from, to);
	if (passage == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushPassageTable(L, *passage);
	return 1;
}

int LuaDataItemCount(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(data->ItemCount()));
	return 1;
}

int LuaDataDefineItem(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	luaL_checktype(L, 1, LUA_TTABLE);

	lua_getfield(L, 1, "name");
	std::size_t name_length = 0;
	const char *name = luaL_checklstring(L, -1, &name_length);
	ItemDefinition item;
	item.name.assign(name, name_length);
	lua_pop(L, 1);

	auto read_int = [&](const char *key, int default_value) {
		lua_getfield(L, 1, key);
		int value = default_value;
		if (!lua_isnil(L, -1)) {
			value = static_cast<int>(luaL_checkinteger(L, -1));
		}
		lua_pop(L, 1);
		return value;
	};
	item.type = read_int("type", -1);
	item.status = read_int("status", -1);
	item.steeler_full = read_int("steeler_full", 0);
	item.steeler_empty = read_int("steeler_empty", 0);
	item.size = read_int("size", -1);
	item.count = read_int("count", 1);
	item.param1 = read_int("param1", 0);
	item.param2 = read_int("param2", 0);

	std::string error;
	if (!data->DefineItem(item, &error)) {
		lua_pushnil(L);
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LuaDataMechCount(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(data->Mechs().size()));
	return 1;
}

int LuaDataWorldCount(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(data->Worlds().size()));
	return 1;
}

int LuaDataTownCount(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(data->Towns().size()));
	return 1;
}

int LuaDataPassageCount(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(data->Passages().size()));
	return 1;
}

int LuaDataModMessages(lua_State *L) {
	GameData *data = DataFromUpvalue(L);
	if (data == nullptr) {
		return luaL_error(L, "vangers.data is unavailable");
	}
	const std::vector<MessageDefinition> messages = data->ModMessages();
	lua_newtable(L);
	lua_Integer index = 1;
	for (const MessageDefinition &message : messages) {
		lua_newtable(L);
		SetStringField(L, "name", message.name);
		SetIntField(L, "type", message.type);
		lua_newtable(L);
		lua_Integer line_index = 1;
		for (const MessageLineDefinition &line : message.lines) {
			lua_newtable(L);
			SetIntField(L, "time", line.time);
			SetIntField(L, "color", line.color);
			SetStringField(L, "en", line.en);
			if (!line.ru.empty()) {
				SetStringField(L, "ru", line.ru);
			}
			WrapReadOnly(L, -1);
			lua_rawseti(L, -2, line_index++);
		}
		lua_setfield(L, -2, "lines");
		WrapReadOnly(L, -1);
		lua_rawseti(L, -2, index++);
	}
	WrapReadOnly(L, -1);
	return 1;
}

} // namespace

bool GameData::LoadDirectory(const std::string &directory, std::string *error) {
	Clear();

	if (!LoadItems(JoinPath(directory, "item.prm"), error)) {
		return false;
	}
	if (!LoadBaseMusic()) {
		return false;
	}
	if (!LoadBaseEffects()) {
		return false;
	}
	if (!LoadBaseSounds()) {
		return false;
	}
	if (!LoadBaseBullets()) {
		return false;
	}
	if (!LoadBaseTabutasks()) {
		return false;
	}
	const std::string models_path = JoinPath(directory, "game.lst");
	if (FileExists(models_path) && !LoadBaseModels(models_path, error)) {
		return false;
	}
	if (!LoadMechs(JoinPath(directory, "car.prm"), error)) {
		return false;
	}
	if (!LoadWorlds(JoinPath(directory, "worlds.prm"), error)) {
		return false;
	}
	const std::string escaves_path = JoinPath(directory, "escaves.prm");
	if (FileExists(escaves_path) && !LoadTownFile(escaves_path, TownKind::Escave, error)) {
		return false;
	}
	const std::string spots_path = JoinPath(directory, "spots.prm");
	if (FileExists(spots_path) && !LoadTownFile(spots_path, TownKind::Spot, error)) {
		return false;
	}
	if (!LinkTownTrades(error)) {
		return false;
	}
	const std::string bunches_path = JoinPath(directory, "bunches.prm");
	if (FileExists(bunches_path) && !LoadBunches(bunches_path, error)) {
		return false;
	}
	const std::string passages_path = JoinPath(directory, "passages.prm");
	if (FileExists(passages_path) && !LoadPassages(passages_path, error)) {
		return false;
	}
	if (!LoadPrices(JoinPath(directory, "price.prm"), error)) {
		return false;
	}

	loaded_ = true;
	type_catalog_error_.clear();
	if (!BuildBaseTypeCatalog(*this, types_, &type_catalog_error_)) {
		// The registry is opt-in. A bad catalog must not stop the legacy game
		// from loading; RegisterLua reports it when --ext-types=on requests the
		// API.
		types_.Reset();
	}
	return true;
}

namespace {

struct ContentPackManifest {
	std::string name;
	std::filesystem::path directory;
	std::vector<std::string> dependencies;
	std::vector<std::string> capabilities;
	std::vector<std::string> content_paths;
	int schema = 1;
	bool enabled = true;
	bool valid = true;
};

bool KnownContentCapability(std::string_view capability) {
	return capability == "content" || capability == "rules" || capability == "events" ||
		   capability == "timers" || capability == "object.spawn" || capability == "effect.spawn" ||
		   capability == "audio";
}

bool SupportedContentCapability(std::string_view capability) {
	return capability == "content" || capability == "rules" || capability == "events" ||
		   capability == "timers" || capability == "audio" || capability == "object.spawn" ||
		   capability == "effect.spawn";
}

bool ReadContentStringList(
	const toml::table &table,
	const char *field,
	std::vector<std::string> *values,
	std::string *error
) {
	const auto entry = table.find(field);
	if (entry == table.end()) {
		return true;
	}
	if (!entry->second.is_array()) {
		*error = std::string(field) + " must be an array";
		return false;
	}
	if (entry->second.as_array().size() > kMaxManifestListEntries) {
		*error = std::string(field) + " has too many entries";
		return false;
	}
	for (const toml::value &value : entry->second.as_array()) {
		if (!value.is_string() || value.as_string().empty()) {
			*error = std::string(field) + " entries must be non-empty strings";
			return false;
		}
		if (value.as_string().size() > kMaxManifestStringBytes) {
			*error = std::string(field) + " entries are too long";
			return false;
		}
		if (std::find(values->begin(), values->end(), value.as_string()) != values->end()) {
			*error = "duplicate " + std::string(field) + " entry " + value.as_string();
			return false;
		}
		values->push_back(value.as_string());
	}
	return true;
}

bool ReadPackString(
	const toml::table &fields,
	const char *field,
	std::string *value,
	std::string *error
) {
	const auto entry = fields.find(field);
	if (entry == fields.end() || !entry->second.is_string() || entry->second.as_string().empty()) {
		*error = std::string(field) + " must be a non-empty string";
		return false;
	}
	*value = entry->second.as_string();
	if (value->size() > 96 || value->find('\0') != std::string::npos) {
		*error = std::string(field) + " is too long or contains NUL";
		return false;
	}
	return true;
}

// Base work names keep their legacy short form. A pack may define its own work
// under `<pack>:tabutask_work/<name>`; the id is assigned deterministically
// after the base range when the catalog is sealed.
bool NormalizeTabutaskWorkName(
	std::string_view mod_name,
	std::string_view work,
	std::string *canonical,
	std::string *error
) {
	constexpr std::string_view kBasePrefix = "base:tabutask/";
	constexpr std::string_view kWorkPrefix = "tabutask_work/";
	std::string_view short_name = work;
	if (short_name.compare(0, kBasePrefix.size(), kBasePrefix) == 0) {
		short_name.remove_prefix(kBasePrefix.size());
	}
	if (vangers::core::TabutaskWorkId(short_name) >= 0) {
		canonical->assign(short_name);
		return true;
	}
	const std::string prefix = std::string(mod_name) + ":";
	if (work.size() <= prefix.size() || work.compare(0, prefix.size(), prefix) != 0) {
		*error = "work must be a base work name or " + prefix + "tabutask_work/<name>";
		return false;
	}
	std::string_view rest = work.substr(prefix.size());
	if (rest.compare(0, kWorkPrefix.size(), kWorkPrefix) == 0) {
		rest.remove_prefix(kWorkPrefix.size());
	}
	if (rest.empty() || rest.size() > 64 || rest.find('/') != std::string_view::npos ||
		rest.find('\0') != std::string_view::npos) {
		*error = "pack work name must be 1..64 bytes without '/'";
		return false;
	}
	*canonical = std::string(mod_name) + ":tabutask_work/" + std::string(rest);
	return true;
}

bool ReadPackStringArray(
	const toml::table &fields,
	const char *field,
	std::vector<std::string> *values,
	std::string *error
) {
	const auto entry = fields.find(field);
	if (entry == fields.end()) {
		return true;
	}
	if (!entry->second.is_array() || entry->second.as_array().size() > 16) {
		*error = std::string(field) + " must be an array of at most 16 strings";
		return false;
	}
	for (const toml::value &value : entry->second.as_array()) {
		if (!value.is_string() || value.as_string().empty() || value.as_string().size() > 96 ||
			value.as_string().find('\0') != std::string::npos) {
			*error = std::string(field) + " entries must be 1..96 byte strings";
			return false;
		}
		values->push_back(value.as_string());
	}
	return true;
}

bool ReadPackIntArray(
	const toml::table &fields,
	const char *field,
	std::int64_t minimum,
	std::int64_t maximum,
	std::vector<int> *values,
	std::string *error
) {
	const auto entry = fields.find(field);
	if (entry == fields.end()) {
		return true;
	}
	if (!entry->second.is_array() || entry->second.as_array().size() > 16) {
		*error = std::string(field) + " must be an array of at most 16 integers";
		return false;
	}
	for (const toml::value &value : entry->second.as_array()) {
		if (!value.is_integer() || value.as_integer() < minimum || value.as_integer() > maximum) {
			*error = std::string(field) + " entries are out of range";
			return false;
		}
		values->push_back(static_cast<int>(value.as_integer()));
	}
	return true;
}

bool ReadPackInteger(
	const toml::table &fields,
	const char *field,
	std::int64_t minimum,
	std::int64_t maximum,
	std::int64_t *value,
	std::string *error
) {
	const auto entry = fields.find(field);
	if (entry == fields.end()) {
		*error = std::string(field) + " is required";
		return false;
	}
	if (!entry->second.is_integer()) {
		*error = std::string(field) + " must be an integer";
		return false;
	}
	const std::int64_t parsed = entry->second.as_integer();
	if (parsed < minimum || parsed > maximum) {
		*error = std::string(field) + " is out of range";
		return false;
	}
	*value = parsed;
	return true;
}

// Parses the optional declarative state schema of one entity type. The schema
// is content: it lets the relay validate entity state without understanding the
// mode. `TypeRegistry::Register` repeats the semantic checks for Lua-defined
// types.
bool ParseEntityStateSchema(
	const toml::table &fields,
	TypeCategory category,
	std::vector<EntityStateFieldSchema> *schema,
	std::string *error
) {
	const auto state_entry = fields.find("state");
	if (state_entry == fields.end()) {
		return true;
	}
	if (!IsScriptedTypeCategory(category)) {
		*error = "state schema is only valid for entity type categories";
		return false;
	}
	if (!state_entry->second.is_array()) {
		*error = "state must be an array of tables";
		return false;
	}
	const toml::array &entries = state_entry->second.as_array();
	if (entries.size() > kMaxEntityStateSchemaFields) {
		*error = "state has too many fields";
		return false;
	}
	std::set<std::string> names;
	for (const toml::value &entry : entries) {
		if (!entry.is_table()) {
			*error = "state entries must be tables";
			return false;
		}
		const toml::table &table = entry.as_table();
		EntityStateFieldSchema field;
		const auto name_entry = table.find("name");
		if (name_entry == table.end() || !name_entry->second.is_string() ||
			name_entry->second.as_string().empty() ||
			name_entry->second.as_string().size() > kMaxEntityStateFieldNameBytes ||
			name_entry->second.as_string().find('\0') != std::string::npos) {
			*error = "state field name must be a 1..96 byte string";
			return false;
		}
		field.name = name_entry->second.as_string();
		if (!names.insert(field.name).second) {
			*error = "duplicate state field: " + field.name;
			return false;
		}
		const auto type_entry = table.find("type");
		if (type_entry != table.end()) {
			if (!type_entry->second.is_string() ||
				!ParseEntityStateFieldType(type_entry->second.as_string(), &field.type)) {
				*error = "state field type must be \"int\", \"bool\" or \"text\"";
				return false;
			}
		}
		field.min_value = std::numeric_limits<std::int64_t>::min();
		field.max_value = std::numeric_limits<std::int64_t>::max();
		const auto min_entry = table.find("min");
		if (min_entry != table.end()) {
			if (!min_entry->second.is_integer()) {
				*error = "state field min must be an integer";
				return false;
			}
			field.min_value = min_entry->second.as_integer();
		}
		const auto max_entry = table.find("max");
		if (max_entry != table.end()) {
			if (!max_entry->second.is_integer()) {
				*error = "state field max must be an integer";
				return false;
			}
			field.max_value = max_entry->second.as_integer();
		}
		if (field.min_value > field.max_value) {
			*error = "state field min is greater than max";
			return false;
		}
		const auto max_length_entry = table.find("max_length");
		if (max_length_entry != table.end()) {
			if (!max_length_entry->second.is_integer() ||
				max_length_entry->second.as_integer() < 1 ||
				max_length_entry->second.as_integer() >
					static_cast<std::int64_t>(kMaxEntityStateTextBytes)) {
				*error = "state field max_length must be an integer 1..256";
				return false;
			}
			field.max_text_bytes = static_cast<int>(max_length_entry->second.as_integer());
		}
		const auto required_entry = table.find("required");
		if (required_entry != table.end()) {
			if (!required_entry->second.is_boolean()) {
				*error = "state field required must be a boolean";
				return false;
			}
			field.required = required_entry->second.as_boolean();
		}
		const auto opaque_entry = table.find("opaque");
		if (opaque_entry != table.end()) {
			if (!opaque_entry->second.is_boolean()) {
				*error = "state field opaque must be a boolean";
				return false;
			}
			field.opaque = opaque_entry->second.as_boolean();
		}
		schema->push_back(std::move(field));
	}
	return true;
}

// Parses one [[game_modes]] entry. The schema is content, so the parser only
// enforces structural limits and a safe namespace; gameplay semantics stay in
// the mode's Lua/client logic.
bool ParseGameModeDefinition(
	const toml::table &fields,
	std::string_view mod_name,
	std::string *error,
	GameModeDefinition *mode
) {
	const auto name_entry = fields.find("name");
	if (name_entry == fields.end() || !name_entry->second.is_string()) {
		*error = "game mode name must be a string";
		return false;
	}
	mode->name = name_entry->second.as_string();
	const std::string prefix = std::string(mod_name) + ":";
	if (mode->name.size() <= prefix.size() || mode->name.compare(0, prefix.size(), prefix) != 0) {
		*error = "game mode name must start with " + prefix;
		return false;
	}

	const auto version_entry = fields.find("version");
	if (version_entry != fields.end()) {
		if (!version_entry->second.is_integer() || version_entry->second.as_integer() < 1 ||
			version_entry->second.as_integer() > 0xffff) {
			*error = "game mode version must be an integer 1..65535";
			return false;
		}
		mode->version = static_cast<std::uint16_t>(version_entry->second.as_integer());
	}

	auto read_optional_string = [&](const char *field, std::string *target) {
		const auto entry = fields.find(field);
		if (entry == fields.end()) {
			return true;
		}
		if (!entry->second.is_string()) {
			*error = std::string(field) + " must be a string";
			return false;
		}
		*target = entry->second.as_string();
		if (target->size() > 256 || target->find('\0') != std::string::npos) {
			*error = std::string(field) + " is too long or contains NUL";
			return false;
		}
		return true;
	};
	if (!read_optional_string("base", &mode->compatibility.legacy_base) ||
		!read_optional_string("title", &mode->title) ||
		!read_optional_string("kind", &mode->kind) ||
		!read_optional_string("checkpoint_role", &mode->checkpoint_role) ||
		!read_optional_string("progress_role", &mode->progress_role) ||
		!read_optional_string("progress_field", &mode->progress_field) ||
		!read_optional_string("role_field", &mode->role_field) ||
		!read_optional_string("win_condition", &mode->win_condition) ||
		!read_optional_string("checkpoint_model", &mode->presentation.checkpoint_model) ||
		!read_optional_string("checkpoint_type", &mode->checkpoint_type) ||
		!read_optional_string("start_stage", &mode->start_stage) ||
		!read_optional_string("timer_type", &mode->timer_type) ||
		!read_optional_string("timer_role", &mode->timer_role) ||
		!read_optional_string("timer_field", &mode->timer_field)) {
		return false;
	}
	const auto authority_entry = fields.find("authority");
	if (authority_entry != fields.end()) {
		if (!authority_entry->second.is_string() ||
			!ParseGameModeAuthority(authority_entry->second.as_string(), &mode->authority)) {
			*error = "game mode authority must be self, host or shared";
			return false;
		}
	}
	const auto prefix_entry = fields.find("label_prefix");
	if (prefix_entry != fields.end()) {
		if (!prefix_entry->second.is_string()) {
			*error = "label_prefix must be a string";
			return false;
		}
		mode->presentation.label_prefix = prefix_entry->second.as_string();
	}
	std::int64_t integer = 0;
	if (fields.find("pass_radius") != fields.end()) {
		if (!ReadPackInteger(fields, "pass_radius", 1, 512, &integer, error)) {
			return false;
		}
		mode->pass_radius = static_cast<int>(integer);
	}
	if (fields.find("checkpoint_scale_percent") != fields.end()) {
		if (!ReadPackInteger(fields, "checkpoint_scale_percent", 10, 1000, &integer, error)) {
			return false;
		}
		mode->presentation.checkpoint_scale_percent = static_cast<int>(integer);
	}
	if (fields.find("time_limit_seconds") != fields.end()) {
		if (!ReadPackInteger(fields, "time_limit_seconds", 0, 86400, &integer, error)) {
			return false;
		}
		mode->time_limit_seconds = static_cast<int>(integer);
	}

	// Nested presentation overrides the deprecated top-level aliases.
	const auto presentation_entry = fields.find("presentation");
	if (presentation_entry != fields.end()) {
		if (!presentation_entry->second.is_table()) {
			*error = "game mode presentation must be a table";
			return false;
		}
		const toml::table &presentation = presentation_entry->second.as_table();
		auto read_presentation_string = [&](const char *key, std::string *target) {
			const auto entry = presentation.find(key);
			if (entry == presentation.end()) {
				return true;
			}
			if (!entry->second.is_string()) {
				*error = std::string("presentation.") + key + " must be a string";
				return false;
			}
			*target = entry->second.as_string();
			if (target->size() > 256 || target->find('\0') != std::string::npos) {
				*error = std::string("presentation.") + key + " is too long or contains NUL";
				return false;
			}
			return true;
		};
		if (!read_presentation_string(
				"checkpoint_model", &mode->presentation.checkpoint_model
			) ||
			!read_presentation_string("label_prefix", &mode->presentation.label_prefix) ||
			!read_presentation_string("start_message", &mode->presentation.start_message)) {
			return false;
		}
		if (presentation.find("checkpoint_scale_percent") != presentation.end()) {
			if (!ReadPackInteger(
					presentation, "checkpoint_scale_percent", 10, 1000, &integer, error
				)) {
				return false;
			}
			mode->presentation.checkpoint_scale_percent = static_cast<int>(integer);
		}

		auto read_presentation_table_string = [&](const toml::table &table,
												  const char *table_name,
												  const char *key,
												  std::size_t max_length,
												  std::string *target) {
			const auto entry = table.find(key);
			if (entry == table.end()) {
				return true;
			}
			if (!entry->second.is_string()) {
				*error = std::string(table_name) + "." + key + " must be a string";
				return false;
			}
			*target = entry->second.as_string();
			if (target->size() > max_length || target->find('\0') != std::string::npos) {
				*error = std::string(table_name) + "." + key + " is too long or contains NUL";
				return false;
			}
			return true;
		};

		const auto pass_effect_entry = presentation.find("pass_effect");
		if (pass_effect_entry != presentation.end()) {
			if (!pass_effect_entry->second.is_table()) {
				*error = "presentation.pass_effect must be a table";
				return false;
			}
			const toml::table &effect = pass_effect_entry->second.as_table();
			if (!read_presentation_table_string(
					effect, "presentation.pass_effect", "sound", 16,
					&mode->presentation.pass_effect.sound
				)) {
				return false;
			}
			if (effect.find("light_radius") != effect.end()) {
				if (!ReadPackInteger(effect, "light_radius", 0, 2048, &integer, error)) {
					return false;
				}
				mode->presentation.pass_effect.light_radius = static_cast<int>(integer);
			}
			if (effect.find("light_intensity") != effect.end()) {
				if (!ReadPackInteger(effect, "light_intensity", 0, 255, &integer, error)) {
					return false;
				}
				mode->presentation.pass_effect.light_intensity = static_cast<int>(integer);
			}
			if (effect.find("deform_count") != effect.end()) {
				if (!ReadPackInteger(effect, "deform_count", 0, 64, &integer, error)) {
					return false;
				}
				mode->presentation.pass_effect.deform_count = static_cast<int>(integer);
			}
			if (effect.find("deform_radius") != effect.end()) {
				if (!ReadPackInteger(effect, "deform_radius", 0, 2048, &integer, error)) {
					return false;
				}
				mode->presentation.pass_effect.deform_radius = static_cast<int>(integer);
			}
		}

		const auto finish_entry = presentation.find("finish");
		if (finish_entry != presentation.end()) {
			if (!finish_entry->second.is_table()) {
				*error = "presentation.finish must be a table";
				return false;
			}
			const toml::table &finish = finish_entry->second.as_table();
			if (!read_presentation_table_string(
					finish, "presentation.finish", "message", 256,
					&mode->presentation.finish.message
				) ||
				!read_presentation_table_string(
					finish, "presentation.finish", "action", 16,
					&mode->presentation.finish.action
				)) {
				return false;
			}
		}
	}

	// Explicit legacy adapter. `base` above is the compatibility alias.
	const auto compat_entry = fields.find("compat");
	if (compat_entry != fields.end()) {
		if (!compat_entry->second.is_table()) {
			*error = "game mode compat must be a table";
			return false;
		}
		const toml::table &compat = compat_entry->second.as_table();
		const auto legacy_base_entry = compat.find("legacy_base");
		if (legacy_base_entry != compat.end()) {
			if (!legacy_base_entry->second.is_string()) {
				*error = "compat.legacy_base must be a string";
				return false;
			}
			mode->compatibility.legacy_base = legacy_base_entry->second.as_string();
			if (mode->compatibility.legacy_base.size() > 256 ||
				mode->compatibility.legacy_base.find('\0') != std::string::npos) {
				*error = "compat.legacy_base is too long or contains NUL";
				return false;
			}
		}
	}
	if (fields.find("spawn_radius") != fields.end()) {
		if (!ReadPackInteger(fields, "spawn_radius", 0, 1000000, &integer, error)) {
			return false;
		}
		mode->spawn_radius = static_cast<int>(integer);
	}
	if (fields.find("spawn_ring_slots") != fields.end()) {
		if (!ReadPackInteger(fields, "spawn_ring_slots", 1, 64, &integer, error)) {
			return false;
		}
		mode->spawn_ring_slots = static_cast<int>(integer);
	}

	const auto authority_rules_entry = fields.find("authority_rules");
	if (authority_rules_entry != fields.end()) {
		if (!authority_rules_entry->second.is_array()) {
			*error = "game mode authority_rules must be an array";
			return false;
		}
		if (authority_rules_entry->second.as_array().size() > 16) {
			*error = "game mode declares too many authority rules";
			return false;
		}
		for (const toml::value &rule_value : authority_rules_entry->second.as_array()) {
			if (!rule_value.is_table()) {
				*error = "game mode authority rule entries must be tables";
				return false;
			}
			const toml::table &rule_table = rule_value.as_table();
			GameModeAuthorityRule rule;
			rule.create = mode->authority;
			rule.update = mode->authority;
			rule.remove = mode->authority;
			const auto role_entry = rule_table.find("role");
			if (role_entry == rule_table.end() || !role_entry->second.is_string() ||
				role_entry->second.as_string().empty()) {
				*error = "game mode authority rule role must be a non-empty string";
				return false;
			}
			rule.role = role_entry->second.as_string();
			auto read_authority = [&](const char *key, GameModeAuthority *target) {
				const auto entry = rule_table.find(key);
				if (entry == rule_table.end()) {
					return true;
				}
				if (!entry->second.is_string() ||
					!ParseGameModeAuthority(entry->second.as_string(), target)) {
					*error = "game mode authority rule " + rule.role + "." + key +
							 " must be self, host or shared";
					return false;
				}
				return true;
			};
			if (!read_authority("create", &rule.create) ||
				!read_authority("update", &rule.update) ||
				!read_authority("delete", &rule.remove)) {
				return false;
			}
			mode->authority_rules.push_back(std::move(rule));
		}
	}

	const auto fields_entry = fields.find("fields");
	if (fields_entry != fields.end()) {
		if (!fields_entry->second.is_array()) {
			*error = "game mode fields must be an array";
			return false;
		}
		if (fields_entry->second.as_array().size() > 64) {
			*error = "game mode declares too many fields";
			return false;
		}
		for (const toml::value &field_value : fields_entry->second.as_array()) {
			if (!field_value.is_table()) {
				*error = "game mode field entries must be tables";
				return false;
			}
			const toml::table &field_table = field_value.as_table();
			GameModeField field;
			const auto field_name = field_table.find("name");
			if (field_name == field_table.end() || !field_name->second.is_string() ||
				field_name->second.as_string().empty()) {
				*error = "game mode field name must be a non-empty string";
				return false;
			}
			field.name = field_name->second.as_string();
			const auto type_entry = field_table.find("type");
			if (type_entry == field_table.end() || !type_entry->second.is_string() ||
				!ParseGameModeFieldType(type_entry->second.as_string(), &field.type)) {
				*error = "game mode field " + field.name +
						 ": type must be int, bool or text";
				return false;
			}
			const auto default_entry = field_table.find("default");
			if (default_entry != field_table.end()) {
				switch (field.type) {
				case GameModeFieldType::Int:
					if (!default_entry->second.is_integer()) {
						*error = "game mode field " + field.name + ": default must be an integer";
						return false;
					}
					field.int_value = default_entry->second.as_integer();
					break;
				case GameModeFieldType::Bool:
					if (default_entry->second.is_boolean()) {
						field.int_value = default_entry->second.as_boolean() ? 1 : 0;
					} else if (default_entry->second.is_integer() &&
							   (default_entry->second.as_integer() == 0 ||
								default_entry->second.as_integer() == 1)) {
						field.int_value = default_entry->second.as_integer();
					} else {
						*error = "game mode field " + field.name + ": default must be a boolean";
						return false;
					}
					break;
				case GameModeFieldType::Text:
					if (!default_entry->second.is_string()) {
						*error = "game mode field " + field.name + ": default must be a string";
						return false;
					}
					field.text_value = default_entry->second.as_string();
					break;
				}
			}
			mode->fields.push_back(std::move(field));
		}
	}

	auto parse_checkpoints = [&](const toml::table &table,
								 const char *section,
								 std::vector<GameModeCheckpoint> *out) {
		const auto checkpoints_entry = table.find("checkpoints");
		if (checkpoints_entry == table.end()) {
			return true;
		}
		if (!checkpoints_entry->second.is_array()) {
			*error = std::string(section) + " checkpoints must be an array";
			return false;
		}
		if (checkpoints_entry->second.as_array().size() > 256) {
			*error = std::string(section) + " declares too many checkpoints";
			return false;
		}
		for (const toml::value &checkpoint_value : checkpoints_entry->second.as_array()) {
			if (!checkpoint_value.is_table()) {
				*error = std::string(section) + " checkpoint entries must be tables";
				return false;
			}
			const toml::table &checkpoint_table = checkpoint_value.as_table();
			GameModeCheckpoint checkpoint;
			auto read_checkpoint_int = [&](const char *field, std::int64_t minimum,
										   std::int64_t maximum, int *target) {
				if (!ReadPackInteger(checkpoint_table, field, minimum, maximum, &integer, error)) {
					return false;
				}
				*target = static_cast<int>(integer);
				return true;
			};
			if (!read_checkpoint_int("index", 0, 255, &checkpoint.index) ||
				!read_checkpoint_int("x", -1000000, 1000000, &checkpoint.x) ||
				!read_checkpoint_int("y", -1000000, 1000000, &checkpoint.y)) {
				return false;
			}
			if (checkpoint_table.find("next") != checkpoint_table.end() &&
				!read_checkpoint_int("next", -1, 255, &checkpoint.next)) {
				return false;
			}
			out->push_back(checkpoint);
		}
		return true;
	};
	auto parse_transitions = [&](const toml::table &table,
								 const char *section,
								 std::vector<GameModeTransition> *out) {
		const auto transitions_entry = table.find("transitions");
		if (transitions_entry == table.end()) {
			return true;
		}
		if (!transitions_entry->second.is_array()) {
			*error = std::string(section) + " transitions must be an array";
			return false;
		}
		if (transitions_entry->second.as_array().size() > 256) {
			*error = std::string(section) + " declares too many transitions";
			return false;
		}
		for (const toml::value &transition_value : transitions_entry->second.as_array()) {
			if (!transition_value.is_table()) {
				*error = std::string(section) + " transition entries must be tables";
				return false;
			}
			const toml::table &transition_table = transition_value.as_table();
			GameModeTransition transition;
			std::int64_t from = 0;
			std::int64_t to = -1;
			if (!ReadPackInteger(transition_table, "from", 0, 255, &from, error) ||
				!ReadPackInteger(transition_table, "to", -1, 255, &to, error)) {
				return false;
			}
			transition.from = static_cast<int>(from);
			transition.to = static_cast<int>(to);
			out->push_back(transition);
		}
		return true;
	};
	if (!parse_checkpoints(fields, "game mode", &mode->checkpoints) ||
		!parse_transitions(fields, "game mode", &mode->transitions)) {
		return false;
	}

	const auto stages_entry = fields.find("stages");
	if (stages_entry != fields.end()) {
		if (!stages_entry->second.is_array()) {
			*error = "game mode stages must be an array";
			return false;
		}
		if (stages_entry->second.as_array().size() > 64) {
			*error = "game mode declares too many stages";
			return false;
		}
		for (const toml::value &stage_value : stages_entry->second.as_array()) {
			if (!stage_value.is_table()) {
				*error = "game mode stage entries must be tables";
				return false;
			}
			const toml::table &stage_table = stage_value.as_table();
			GameModeStage stage;
			if (!ReadPackString(stage_table, "name", &stage.name, error)) {
				return false;
			}
			if (stage_table.find("world") != stage_table.end()) {
				if (!ReadPackInteger(stage_table, "world", -1, 65535, &integer, error)) {
					return false;
				}
				stage.world = static_cast<int>(integer);
			}
			if (!parse_checkpoints(stage_table, "game mode stage", &stage.checkpoints) ||
				!parse_transitions(stage_table, "game mode stage", &stage.transitions)) {
				return false;
			}
			mode->stages.push_back(std::move(stage));
		}
	}

	const auto stage_transitions_entry = fields.find("stage_transitions");
	if (stage_transitions_entry != fields.end()) {
		if (!stage_transitions_entry->second.is_array()) {
			*error = "game mode stage_transitions must be an array";
			return false;
		}
		if (stage_transitions_entry->second.as_array().size() > 64) {
			*error = "game mode declares too many stage transitions";
			return false;
		}
		for (const toml::value &transition_value :
			 stage_transitions_entry->second.as_array()) {
			if (!transition_value.is_table()) {
				*error = "game mode stage transition entries must be tables";
				return false;
			}
			const toml::table &transition_table = transition_value.as_table();
			GameModeStageTransition transition;
			if (!ReadPackString(transition_table, "from", &transition.from, error) ||
				!ReadPackString(transition_table, "to", &transition.to, error)) {
				return false;
			}
			const auto on_entry = transition_table.find("on");
			if (on_entry != transition_table.end()) {
				if (!on_entry->second.is_string()) {
					*error = "game mode stage transition on must be a string";
					return false;
				}
				transition.on = on_entry->second.as_string();
			}
			mode->stage_transitions.push_back(std::move(transition));
		}
	}

	std::string validation_error;
	if (!ValidateGameMode(*mode, &validation_error)) {
		*error = validation_error;
		return false;
	}
	mode->schema_hash = ComputeGameModeSchemaHash(*mode);
	return true;
}

} // namespace

bool GameData::LoadContentPacks(
	const std::string &mods_directory,
	std::vector<std::string> *warnings,
	std::string *error
) {
	content_pack_warnings_.clear();
	loaded_content_packs_.clear();
	mod_capabilities_.clear();
	mod_sounds_.clear();
	mod_effects_.clear();
	mod_messages_.clear();
	mod_worlds_.clear();
	mod_passages_.clear();
	mod_towns_.clear();
	game_modes_.Clear();
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (!loaded_) {
		if (error != nullptr) {
			*error = "game data is not loaded";
		}
		return false;
	}
	if (types_.IsSealed()) {
		if (error != nullptr) {
			*error = "type registry is already sealed";
		}
		return false;
	}
	if (!type_catalog_error_.empty()) {
		if (error != nullptr) {
			*error = type_catalog_error_;
		}
		return false;
	}

	auto add_warning = [&](std::string warning) {
		content_pack_warnings_.push_back(warning);
		if (warnings != nullptr) {
			warnings->push_back(std::move(warning));
		}
	};

	std::error_code ec;
	const std::filesystem::path root(mods_directory);
	if (!std::filesystem::is_directory(root, ec)) {
		if (ec) {
			if (error != nullptr) {
				*error = "cannot inspect mod directory " + mods_directory + ": " + ec.message();
			}
			return false;
		}
		return true;
	}

	std::vector<std::filesystem::path> directories;
	for (const auto &entry : std::filesystem::directory_iterator(root, ec)) {
		if (entry.is_directory()) {
			directories.push_back(entry.path());
		}
	}
	if (ec) {
		if (error != nullptr) {
			*error = "cannot read mod directory " + mods_directory + ": " + ec.message();
		}
		return false;
	}
	std::sort(
		directories.begin(),
		directories.end(),
		[](const std::filesystem::path &left, const std::filesystem::path &right) {
			return left.filename().generic_string() < right.filename().generic_string();
		}
	);
	if (directories.size() > kMaxContentPackDirectories) {
		add_warning(
			"too many type pack directories; only the first " +
			std::to_string(kMaxContentPackDirectories) + " are scanned"
		);
		directories.resize(kMaxContentPackDirectories);
	}

	// First pass: parse and validate every manifest. Failed manifests stay in
	// the list so dependents can report that their dependency failed instead of
	// silently ignoring it.
	std::vector<ContentPackManifest> manifests;
	for (const std::filesystem::path &directory : directories) {
		const std::filesystem::path manifest_path = directory / "mod.toml";
		if (!std::filesystem::is_regular_file(manifest_path, ec)) {
			continue;
		}
		const std::string directory_name = directory.filename().generic_string();

		std::error_code size_ec;
		const std::uintmax_t manifest_size = std::filesystem::file_size(manifest_path, size_ec);
		if (size_ec || manifest_size > kMaxManifestBytes) {
			add_warning("type pack " + manifest_path.generic_string() + ": manifest is too large");
			continue;
		}

		toml::value document;
		try {
			document = toml::parse(manifest_path.string());
		} catch (const std::exception &exception) {
			add_warning("type pack " + manifest_path.generic_string() + ": " + exception.what());
			continue;
		}
		if (!document.is_table()) {
			add_warning("type pack " + manifest_path.generic_string() + ": expected a table");
			continue;
		}
		const toml::table &table = document.as_table();

		ContentPackManifest manifest;
		manifest.name = directory_name;
		manifest.directory = directory;

		const auto name_entry = table.find("name");
		if (name_entry == table.end() || !name_entry->second.is_string() ||
			name_entry->second.as_string() != directory_name) {
			add_warning(
				"type pack " + manifest_path.generic_string() + ": name must match " +
				directory_name
			);
			continue;
		}

		bool manifest_ok = true;
		const auto schema_entry = table.find("schema");
		if (schema_entry != table.end()) {
			if (!schema_entry->second.is_integer() ||
				schema_entry->second.as_integer() < 1 ||
				schema_entry->second.as_integer() > 2) {
				add_warning(
					"type pack " + manifest.name + ": schema must be 1 or 2"
				);
				manifest_ok = false;
			} else {
				manifest.schema = static_cast<int>(schema_entry->second.as_integer());
			}
		}
		const auto enabled_entry = table.find("enabled");
		if (enabled_entry != table.end()) {
			if (!enabled_entry->second.is_boolean()) {
				add_warning("type pack " + manifest.name + ": enabled must be a boolean");
				manifest_ok = false;
			} else {
				manifest.enabled = enabled_entry->second.as_boolean();
			}
		}

		std::string field_error;
		if (!ReadContentStringList(table, "depends", &manifest.dependencies, &field_error)) {
			add_warning("type pack " + manifest.name + ": " + field_error);
			manifest_ok = false;
		}
		if (!ReadContentStringList(table, "capabilities", &manifest.capabilities, &field_error)) {
			add_warning("type pack " + manifest.name + ": " + field_error);
			manifest_ok = false;
		}

		const auto api_entry = table.find("api");
		if (api_entry != table.end()) {
			if (!api_entry->second.is_integer()) {
				add_warning("type pack " + manifest.name + ": api must be an integer");
				manifest_ok = false;
			} else {
				const std::int64_t api_value = api_entry->second.as_integer();
				if (api_value < 1 || api_value > ScriptEngine::kApiVersion) {
					add_warning(
						"type pack " + manifest.name + " requires API " +
						std::to_string(api_value) + ", host has " +
						std::to_string(ScriptEngine::kApiVersion)
					);
					manifest_ok = false;
				}
			}
		}

		const auto content_entry = table.find("content");
		if (content_entry != table.end()) {
			if (!content_entry->second.is_array()) {
				add_warning("type pack " + manifest.name + ": content must be an array");
				manifest_ok = false;
			} else {
				for (const toml::value &value : content_entry->second.as_array()) {
					if (!value.is_string() || value.as_string().empty()) {
						add_warning(
							"type pack " + manifest.name + ": content paths must be strings"
						);
						manifest_ok = false;
						break;
					}
					if (manifest.content_paths.size() >= kMaxManifestListEntries) {
						add_warning("type pack " + manifest.name + ": content list is too long");
						manifest_ok = false;
						break;
					}
					if (value.as_string().size() > kMaxManifestStringBytes) {
						add_warning("type pack " + manifest.name + ": content path is too long");
						manifest_ok = false;
						break;
					}
					if (!SafeRelativeContentPath(value.as_string())) {
						add_warning(
							"type pack " + manifest.name + ": unsafe content path " +
							value.as_string()
						);
						manifest_ok = false;
						break;
					}
					if (std::find(
							manifest.content_paths.begin(),
							manifest.content_paths.end(),
							value.as_string()
						) != manifest.content_paths.end()) {
						add_warning(
							"type pack " + manifest.name + ": duplicate content path " +
							value.as_string()
						);
						manifest_ok = false;
						break;
					}
					manifest.content_paths.push_back(value.as_string());
				}
			}
		}

		if (manifest_ok && manifest.enabled) {
			bool has_content_capability = false;
			for (const std::string &capability : manifest.capabilities) {
				if (capability == "content") {
					has_content_capability = true;
				}
				if (!KnownContentCapability(capability)) {
					add_warning(
						"type pack " + manifest.name + ": unknown capability " + capability
					);
					manifest_ok = false;
					break;
				}
				if (!SupportedContentCapability(capability)) {
					add_warning(
						"type pack " + manifest.name + ": capability " + capability +
						" is not available in this host"
					);
					manifest_ok = false;
					break;
				}
			}
			if (manifest_ok && !manifest.content_paths.empty() && !has_content_capability) {
				add_warning(
					"type pack " + manifest.name + ": content packs require the content capability"
				);
				manifest_ok = false;
			}
		}

		manifest.valid = manifest_ok;
		manifests.push_back(std::move(manifest));
	}

	// Loads all content files of one manifest through a candidate registry so a
	// failed pack never leaves partial types behind.
	auto load_pack = [&](const ContentPackManifest &manifest) {
		TypeRegistry candidate = types_;
		GameModeRegistry candidate_modes = game_modes_;
		std::vector<ItemDefinition> pack_items;
		std::vector<MechDefinition> pack_mechs;
		std::vector<TabutaskOfferDefinition> pack_tabutask_offers;
		std::vector<MusicDefinition> pack_music;
		std::vector<SoundDefinition> pack_sounds;
		std::vector<EffectDefinition> pack_effects;
		std::vector<MessageDefinition> pack_messages;
		std::vector<PassageDefinition> pack_passages;
		std::vector<WorldDefinition> pack_worlds;
		auto find_pack_world = [&pack_worlds](const std::string &name) -> const WorldDefinition * {
			for (const WorldDefinition &world : pack_worlds) {
				if (world.add && world.name == name) {
					return &world;
				}
			}
			return nullptr;
		};
		std::vector<TownDefinition> pack_towns;
		std::size_t definition_count = 0;
		for (const std::string &relative : manifest.content_paths) {
			const std::filesystem::path pack_path = manifest.directory / relative;
			if (!std::filesystem::is_regular_file(pack_path, ec)) {
				add_warning(
					"type pack " + manifest.name + ": missing content file " +
					pack_path.generic_string()
				);
				return false;
			}
			std::error_code size_ec;
			const std::uintmax_t pack_size = std::filesystem::file_size(pack_path, size_ec);
			if (size_ec || pack_size > kMaxContentFileBytes) {
				add_warning(
					"type pack " + manifest.name +
					": content file is too large: " + pack_path.generic_string()
				);
				return false;
			}
			toml::value pack_document;
			try {
				pack_document = toml::parse(pack_path.string());
			} catch (const std::exception &exception) {
				add_warning("type pack " + pack_path.generic_string() + ": " + exception.what());
				return false;
			}
			if (!pack_document.is_table()) {
				add_warning("type pack " + pack_path.generic_string() + ": expected a table");
				return false;
			}
			const toml::table &pack_sections = pack_document.as_table();
			std::vector<std::string> section_order;
			section_order.reserve(pack_sections.size());
			for (const auto &section : pack_sections) {
				section_order.push_back(section.first);
			}
			// toml::table is unordered. Process worlds before passages and the
			// sections that resolve pack worlds, so a valid pack does not
			// depend on the hash order of its top-level keys.
			auto section_rank = [](std::string_view name) {
				if (name == "api_version") {
					return 0;
				}
				if (name == "items") {
					return 10;
				}
				if (name == "mechs") {
					return 11;
				}
				if (name == "worlds") {
					return 20;
				}
				if (name == "towns") {
					return 30;
				}
				if (name == "passages") {
					return 40;
				}
				if (name == "tabutasks") {
					return 50;
				}
				if (name == "bunches") {
					return 60;
				}
				return 70;
			};
			std::stable_sort(
				section_order.begin(),
				section_order.end(),
				[&](const std::string &left, const std::string &right) {
					return section_rank(left) < section_rank(right);
				}
			);
			for (const std::string &section_name : section_order) {
				const toml::value &section_value = pack_sections.at(section_name);
				if (section_name == "api_version") {
					if (!section_value.is_integer() || section_value.as_integer() < 1 ||
						section_value.as_integer() > ScriptEngine::kApiVersion) {
						add_warning(
							"type pack " + pack_path.generic_string() + ": unsupported api_version"
						);
						return false;
					}
					continue;
				}
				if (manifest.schema == 2 &&
					(section_name == "objects" || section_name == "game_modes")) {
					add_warning(
						"type pack " + pack_path.generic_string() +
						": manifest_legacy_mod_schema_section: " + section_name
					);
					return false;
				}
				if (section_name == "game_modes") {
					if (!section_value.is_array() ||
						section_value.as_array().size() > 64) {
						add_warning(
							"type pack " + pack_path.generic_string() +
							": section game_modes must be an array"
						);
						return false;
					}
					for (const toml::value &entry : section_value.as_array()) {
						if (!entry.is_table()) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": game mode entries must be tables"
							);
							return false;
						}
						GameModeDefinition mode;
						std::string mode_error;
						if (!ParseGameModeDefinition(
								entry.as_table(), manifest.name, &mode_error, &mode
							)) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": game mode " + mode.name + ": " + mode_error
							);
							return false;
						}
						if (!candidate_modes.Add(mode, &mode_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": " + mode_error
							);
							return false;
						}
					}
					continue;
				}
				TypeCategory category;
				if (!PackSectionCategory(section_name, &category)) {
					add_warning(
						"type pack " + pack_path.generic_string() + ": unknown section " +
						section_name
					);
					return false;
				}
				if (!section_value.is_array()) {
					add_warning(
						"type pack " + pack_path.generic_string() + ": section " + section_name +
						" must be an array"
					);
					return false;
				}
				for (const toml::value &entry : section_value.as_array()) {
					if (++definition_count > kMaxPackDefinitions) {
						add_warning("type pack " + manifest.name + ": too many definitions");
						return false;
					}
					if (!entry.is_table()) {
						add_warning(
							"type pack " + pack_path.generic_string() +
							": type entries must be tables"
						);
						return false;
					}
					const toml::table &fields = entry.as_table();
					const auto type_name = fields.find("name");
					if (type_name == fields.end() || !type_name->second.is_string() ||
						type_name->second.as_string().empty()) {
						add_warning(
							"type pack " + pack_path.generic_string() +
							": type name must be a non-empty string"
						);
						return false;
					}
					TypeRecord record;
					record.category = category;
					record.name = type_name->second.as_string();
					record.source_mod = manifest.name;
					const auto version_entry = fields.find("version");
					if (version_entry != fields.end()) {
						if (!version_entry->second.is_integer()) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": version must be an integer"
							);
							return false;
						}
						const std::int64_t version = version_entry->second.as_integer();
						if (version < 1 || version > 0xffffffffll) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": version is out of range"
							);
							return false;
						}
						record.version = static_cast<std::uint32_t>(version);
					}
					if (fields.find("legacy_id") != fields.end()) {
						add_warning(
							"type pack " + pack_path.generic_string() +
							": mods cannot claim legacy_id"
						);
						return false;
					}
					std::string schema_error;
					if (!ParseEntityStateSchema(
							fields, category, &record.state_schema, &schema_error
						)) {
						add_warning(
							"type pack " + pack_path.generic_string() + ": " +
							std::string(TypeCategorySlug(category)) + " " + record.name + ": " +
							schema_error
						);
						return false;
					}
					if (IsScriptedTypeCategory(category)) {
						const auto behavior_entry = fields.find("behavior");
						if (behavior_entry != fields.end()) {
							const std::string behavior = behavior_entry->second.is_string()
															 ? behavior_entry->second.as_string()
															 : std::string();
							if (behavior.empty() || behavior.size() > 96 ||
								behavior.find("..") != std::string::npos ||
								behavior.front() == '/' ||
								behavior.find('\\') != std::string::npos ||
								behavior.find(':') != std::string::npos) {
								add_warning(
									"type pack " + pack_path.generic_string() +
									": object behavior must be a safe 1..96 byte module name"
								);
								return false;
							}
							record.behavior = behavior_entry->second.as_string();
						}
					}
					if (category == TypeCategory::Object || category == TypeCategory::Engine ||
						category == TypeCategory::Device) {
						const auto model_entry = fields.find("model");
						if (model_entry != fields.end()) {
							const std::string model = model_entry->second.is_string()
														  ? model_entry->second.as_string()
														  : std::string();
							if (!SafeModelName(model)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": " +
									std::string(TypeCategorySlug(category)) + " " + record.name +
									": model must be a safe 1..64 byte name"
								);
								return false;
							}
							record.model = model;
						}
					}
					if (category == TypeCategory::Bullet || category == TypeCategory::Device) {
						const auto template_entry = fields.find("template");
						if (template_entry != fields.end()) {
							const std::string base_name = template_entry->second.is_string()
															  ? template_entry->second.as_string()
															  : std::string();
							if (!SafeModelName(base_name)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": " +
									std::string(TypeCategorySlug(category)) + " " + record.name +
									": template must be a safe 1..64 byte name"
								);
								return false;
							}
							if (category == TypeCategory::Bullet &&
								FindBullet(base_name) == nullptr) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": bullet " +
									record.name + ": unknown base bullet template " + base_name
								);
								return false;
							}
							record.template_name = base_name;
						}
					}
					if (category == TypeCategory::Device) {
						const auto item_entry = fields.find("item");
						if (item_entry != fields.end()) {
							const std::string item_name = item_entry->second.is_string()
															  ? item_entry->second.as_string()
															  : std::string();
							if (item_name.empty() || item_name.size() > 96 ||
								item_name.find('\0') != std::string::npos ||
								item_name.find("..") != std::string::npos ||
								item_name.find('\\') != std::string::npos) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": device " +
									record.name + ": item must be a safe 1..96 byte item name"
								);
								return false;
							}
							record.item_name = item_name;
						}
						std::int64_t value = 0;
						std::string field_error;
						auto optional = [&](const char *field, int maximum, int *target) {
							if (fields.find(field) == fields.end()) {
								return true;
							}
							if (!ReadPackInteger(fields, field, 0, maximum, &value, &field_error)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": device " +
									record.name + ": " + field_error
								);
								return false;
							}
							*target = static_cast<int>(value);
							return true;
						};
						if (!optional("energy", 1000, &record.device_energy) ||
							!optional("cooldown", 60, &record.device_cooldown) ||
							!optional("ammo", 1000000, &record.device_ammo)) {
							return false;
						}
					}
					if (category == TypeCategory::Sensor || category == TypeCategory::Engine) {
						std::int64_t value = 0;
						std::string field_error;
						if (fields.find("radius") != fields.end()) {
							if (!ReadPackInteger(fields, "radius", 1, 512, &value, &field_error)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": " +
									std::string(TypeCategorySlug(category)) + " " + record.name +
									": " + field_error
								);
								return false;
							}
							record.radius = static_cast<int>(value);
						}
						if (fields.find("height") != fields.end()) {
							if (!ReadPackInteger(fields, "height", 1, 2048, &value, &field_error)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": " +
									std::string(TypeCategorySlug(category)) + " " + record.name +
									": " + field_error
								);
								return false;
							}
							record.height = static_cast<int>(value);
						}
						if (category == TypeCategory::Engine) {
							const auto mode_entry = fields.find("mode");
							if (mode_entry != fields.end()) {
								const std::string mode = mode_entry->second.is_string()
															 ? mode_entry->second.as_string()
															 : std::string();
								if (mode == "door") {
									record.engine_mode = 0;
								} else if (mode == "cyclic") {
									record.engine_mode = 1;
								} else if (mode == "elevator") {
									record.engine_mode = 2;
								} else {
									add_warning(
										"type pack " + pack_path.generic_string() + ": engine " +
										record.name +
										": mode must be \"door\", \"cyclic\" or \"elevator\""
									);
									return false;
								}
							}
							auto optional =
								[&](const char *field, int minimum, int maximum, int *target) {
									if (fields.find(field) == fields.end()) {
										return true;
									}
									if (!ReadPackInteger(
											fields, field, minimum, maximum, &value, &field_error
										)) {
										add_warning(
											"type pack " + pack_path.generic_string() +
											": engine " + record.name + ": " + field_error
										);
										return false;
									}
									*target = static_cast<int>(value);
									return true;
								};
							if (!optional("open_time", 0, 60, &record.open_time) ||
								!optional("close_time", 0, 60, &record.close_time) ||
								!optional("active_phase", 0, 3, &record.active_phase) ||
								!optional("deactive_phase", 0, 3, &record.deactive_phase) ||
								!optional("sound", 0, 7, &record.sound_id) ||
								!optional("lock", 0, 3, &record.lock_flag)) {
								return false;
							}
							const auto town_entry = fields.find("town");
							if (town_entry != fields.end()) {
								const std::string town = town_entry->second.is_string()
															 ? town_entry->second.as_string()
															 : std::string();
								if (town.empty() || town.size() > 96 ||
									town.find('\0') != std::string::npos ||
									town.find("..") != std::string::npos ||
									town.find('/') != std::string::npos ||
									town.find('\\') != std::string::npos) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": engine " +
										record.name + ": town must be a safe 1..96 byte name"
									);
									return false;
								}
								record.town = town;
							}
							if (record.engine_mode == 2 && record.town.empty()) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": engine " +
									record.name + ": elevator mode requires a town"
								);
								return false;
							}
						}
					}
					if (category == TypeCategory::Item) {
						ItemDefinition item;
						item.name = record.name;
						std::int64_t value = 0;
						std::string item_error;
						if (!ReadPackInteger(fields, "type", 0, 1000000, &value, &item_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": item " + item.name +
								": " + item_error
							);
							return false;
						}
						item.type = static_cast<int>(value);
						if (!ReadPackInteger(fields, "status", 1, 8, &value, &item_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": item " + item.name +
								": " + item_error
							);
							return false;
						}
						item.status = static_cast<int>(value);
						auto optional = [&](const char *field, std::int64_t minimum, int *target) {
							if (fields.find(field) == fields.end()) {
								return true;
							}
							std::int64_t parsed = 0;
							if (!ReadPackInteger(
									fields, field, minimum, 1000000, &parsed, &item_error
								)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": item " +
									item.name + ": " + item_error
								);
								return false;
							}
							*target = static_cast<int>(parsed);
							return true;
						};
						if (!optional("size", 0, &item.size) ||
							!optional("count", 0, &item.count) ||
							!optional("steeler_full", 0, &item.steeler_full) ||
							!optional("steeler_empty", 0, &item.steeler_empty) ||
							!optional("param1", -1000000, &item.param1) ||
							!optional("param2", -1000000, &item.param2) ||
							!optional("price", 0, &item.price) ||
							!optional("sell_price", 0, &item.sell_price)) {
							return false;
						}
						const auto shop_entry = fields.find("shop");
						if (shop_entry != fields.end()) {
							const std::string shop = shop_entry->second.is_string()
														 ? shop_entry->second.as_string()
														 : std::string();
							if (shop.empty() || shop.size() > 96 ||
								shop.find('\0') != std::string::npos ||
								shop.find("..") != std::string::npos ||
								shop.find('/') != std::string::npos ||
								shop.find('\\') != std::string::npos) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": item " +
									item.name + ": shop must be a safe 1..96 byte town name"
								);
								return false;
							}
							item.shop = shop;
						}
						if (item.size > 3) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": item " + item.name +
								": size must be 0..3"
							);
							return false;
						}
						pack_items.push_back(item);
					}
					if (category == TypeCategory::Music) {
						MusicDefinition music;
						music.name = record.name;
						const auto file_entry = fields.find("file");
						if (file_entry != fields.end()) {
							if (!file_entry->second.is_string() ||
								file_entry->second.as_string().empty()) {
								add_warning(
									"type pack " + pack_path.generic_string() +
									": music file must be a non-empty string"
								);
								return false;
							}
							const std::string file = file_entry->second.as_string();
							if (!SafeRelativeContentPath(file)) {
								add_warning(
									"type pack " + pack_path.generic_string() +
									": unsafe music file " + file
								);
								return false;
							}
							std::string extension =
								std::filesystem::path(file).extension().generic_string();
							std::transform(
								extension.begin(),
								extension.end(),
								extension.begin(),
								[](unsigned char character) {
									return static_cast<char>(std::tolower(character));
								}
							);
							if (extension != ".ogg") {
								add_warning(
									"type pack " + pack_path.generic_string() +
									": music file must be an .ogg: " + file
								);
								return false;
							}
							music.file = file;
						}
						pack_music.push_back(std::move(music));
					}
					if (category == TypeCategory::Sound) {
						SoundDefinition sound;
						sound.name = ShortModKey(record.name);
						const auto file_entry = fields.find("file");
						if (file_entry == fields.end() || !file_entry->second.is_string() ||
							file_entry->second.as_string().empty()) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": sound file must be a non-empty string"
							);
							return false;
						}
						const std::string file = file_entry->second.as_string();
						if (!SafeRelativeContentPath(file)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": unsafe sound file " +
								file
							);
							return false;
						}
						std::string extension =
							std::filesystem::path(file).extension().generic_string();
						std::transform(
							extension.begin(),
							extension.end(),
							extension.begin(),
							[](unsigned char character) {
								return static_cast<char>(std::tolower(character));
							}
						);
						if (extension != ".wav") {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": sound file must be a .wav: " + file
							);
							return false;
						}
						sound.file = file;
						pack_sounds.push_back(std::move(sound));
					}
					if (category == TypeCategory::Effect) {
						EffectDefinition effect;
						effect.name = ShortModKey(record.name);
						if (fields.find("effect_id") != fields.end()) {
							std::int64_t effect_id = 0;
							std::string effect_error;
							if (!ReadPackInteger(
									fields, "effect_id", 0, 255, &effect_id, &effect_error
								)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": effect " +
									effect.name + ": " + effect_error
								);
								return false;
							}
							effect.effect_id = static_cast<int>(effect_id);
						}
						pack_effects.push_back(std::move(effect));
					}
					if (category == TypeCategory::Message) {
						MessageDefinition message;
						message.name = ShortModKey(record.name);
						std::int64_t value = 0;
						std::string message_error;
						if (!ReadPackInteger(fields, "type", 0, 1000, &value, &message_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": message " +
								message.name + ": " + message_error
							);
							return false;
						}
						message.type = static_cast<int>(value);
						const auto lines_entry = fields.find("lines");
						if (lines_entry == fields.end() || !lines_entry->second.is_array() ||
							lines_entry->second.as_array().empty() ||
							lines_entry->second.as_array().size() > 8) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": message " +
								message.name + ": lines must be an array of 1..8 tables"
							);
							return false;
						}
						for (const toml::value &line_value : lines_entry->second.as_array()) {
							if (!line_value.is_table()) {
								add_warning(
									"type pack " + pack_path.generic_string() +
									": message lines must be tables"
								);
								return false;
							}
							const toml::table &line_fields = line_value.as_table();
							MessageLineDefinition line;
							if (!ReadPackInteger(
									line_fields, "time", 0, 100000, &value, &message_error
								)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": message " +
									message.name + ": " + message_error
								);
								return false;
							}
							line.time = static_cast<int>(value);
							if (!ReadPackInteger(
									line_fields, "color", 0, 255, &value, &message_error
								)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": message " +
									message.name + ": " + message_error
								);
								return false;
							}
							line.color = static_cast<int>(value);
							auto read_text =
								[&](const char *field, bool required, std::string *target) {
									const auto entry = line_fields.find(field);
									if (entry == line_fields.end()) {
										if (!required) {
											return true;
										}
										message_error = std::string(field) + " is required";
										return false;
									}
									if (!entry->second.is_string() ||
										entry->second.as_string().empty() ||
										entry->second.as_string().size() > 512) {
										message_error =
											std::string(field) + " must be a 1..512 byte string";
										return false;
									}
									*target = entry->second.as_string();
									return true;
								};
							if (!read_text("en", true, &line.en) ||
								!read_text("ru", false, &line.ru)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": message " +
									message.name + ": " + message_error
								);
								return false;
							}
							message.lines.push_back(std::move(line));
						}
						pack_messages.push_back(std::move(message));
					}
					if (category == TypeCategory::Passage) {
						if (fields.find("replace") != fields.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() +
								": passages cannot replace an existing passage"
							);
							return false;
						}
						PassageDefinition passage;
						passage.name = ShortModKey(record.name);
						auto read_world = [&](const char *field, std::string *target) {
							const auto entry = fields.find(field);
							if (entry == fields.end() || !entry->second.is_string() ||
								entry->second.as_string().empty() ||
								entry->second.as_string().size() > 64) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": passage " +
									passage.name + ": " + field + " must be a 1..64 byte world name"
								);
								return false;
							}
							*target = entry->second.as_string();
							if (FindWorld(*target) == nullptr &&
								find_pack_world(*target) == nullptr) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": passage " +
									passage.name + ": unknown world " + *target
								);
								return false;
							}
							return true;
						};
						if (!read_world("from", &passage.from_world) ||
							!read_world("to", &passage.to_world)) {
							return false;
						}
						std::int64_t value = 0;
						std::string passage_error;
						if (!ReadPackInteger(fields, "x", 0, 1000000, &value, &passage_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": passage " +
								passage.name + ": " + passage_error
							);
							return false;
						}
						passage.x = static_cast<int>(value);
						if (!ReadPackInteger(fields, "y", 0, 1000000, &value, &passage_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": passage " +
								passage.name + ": " + passage_error
							);
							return false;
						}
						passage.y = static_cast<int>(value);
						const WorldDefinition *from = FindWorld(passage.from_world);
						if (from == nullptr) {
							from = find_pack_world(passage.from_world);
						}
						const WorldDefinition *to = FindWorld(passage.to_world);
						if (to == nullptr) {
							to = find_pack_world(passage.to_world);
						}
						if (from == nullptr || to == nullptr || passage.x >= (1 << from->x_power) ||
							passage.y >= (1 << from->y_power)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": passage " +
								passage.name + ": position is outside the from world"
							);
							return false;
						}
						for (const PassageDefinition &existing : passages_) {
							if (existing.name == passage.name) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": passage " +
									passage.name + ": name already exists"
								);
								return false;
							}
						}
						if (mod_passages_.find(passage.name) != mod_passages_.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": passage " +
								passage.name + ": name already exists"
							);
							return false;
						}
						for (const PassageDefinition &existing : pack_passages) {
							if (existing.name == passage.name) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": passage " +
									passage.name + ": duplicate passage"
								);
								return false;
							}
						}
						if (FindPassage(passage.from_world, passage.to_world) != nullptr) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": passage " +
								passage.name + ": route already exists"
							);
							return false;
						}
						pack_passages.push_back(std::move(passage));
					}
					if (category == TypeCategory::World) {
						WorldDefinition world;
						const auto add_entry = fields.find("add");
						const bool add = add_entry != fields.end() &&
										 add_entry->second.is_boolean() &&
										 add_entry->second.as_boolean();
						const auto replace_entry = fields.find("replace");
						const auto template_entry = fields.find("template");
						if (add && replace_entry != fields.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": add and replace are mutually exclusive"
							);
							return false;
						}
						if (add) {
							world.add = true;
							world.name = record.name;
							const std::size_t colon = world.name.find(':');
							if (colon != std::string::npos &&
								world.name.find('/') == std::string::npos) {
								world.name = world.name.substr(0, colon + 1) + "world/" +
											 world.name.substr(colon + 1);
							}
							const std::string prefix = manifest.name + ":";
							if (world.name.rfind(prefix, 0) != 0 ||
								world.name.size() <= prefix.size() || world.name.size() > 64 ||
								world.name.find('\0') != std::string::npos) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": world " +
									record.name + ": invalid pack world name"
								);
								return false;
							}
							if (pack_worlds.size() >= 16) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": world " +
									record.name + ": too many pack worlds"
								);
								return false;
							}
							const WorldDefinition *template_world = nullptr;
							if (template_entry != fields.end()) {
								if (!template_entry->second.is_string() ||
									template_entry->second.as_string().empty() ||
									template_entry->second.as_string().size() > 64) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": world " +
										record.name + ": template must name a world"
									);
									return false;
								}
								world.template_name = template_entry->second.as_string();
								template_world = FindWorld(world.template_name);
								if (template_world == nullptr) {
									template_world = find_pack_world(world.template_name);
								}
								if (template_world == nullptr) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": world " +
										record.name + ": unknown template world " +
										world.template_name
									);
									return false;
								}
							}
							std::int64_t value = 0;
							std::string world_error;
							if (fields.find("x_power") != fields.end()) {
								if (!ReadPackInteger(
										fields, "x_power", 1, 16, &value, &world_error
									)) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": world " +
										record.name + ": " + world_error
									);
									return false;
								}
								world.x_power = static_cast<int>(value);
							} else if (template_world != nullptr) {
								world.x_power = template_world->x_power;
							} else {
								add_warning(
									"type pack " + pack_path.generic_string() + ": world " +
									record.name + ": x_power is required without a template"
								);
								return false;
							}
							if (fields.find("y_power") != fields.end()) {
								if (!ReadPackInteger(
										fields, "y_power", 1, 16, &value, &world_error
									)) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": world " +
										record.name + ": " + world_error
									);
									return false;
								}
								world.y_power = static_cast<int>(value);
							} else if (template_world != nullptr) {
								world.y_power = template_world->y_power;
							} else {
								add_warning(
									"type pack " + pack_path.generic_string() + ": world " +
									record.name + ": y_power is required without a template"
								);
								return false;
							}
							if (fields.find("light") != fields.end()) {
								std::vector<int> light;
								if (!ReadPackIntArray(
										fields, "light", 0, 256, &light, &world_error
									) ||
									light.size() != 3) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": world " +
										record.name + ": light must be three 0..256 values"
									);
									return false;
								}
								world.light[0] = light[0];
								world.light[1] = light[1];
								world.light[2] = light[2];
							}
							std::string register_error;
							if (!candidate.Register(record, &register_error)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": " +
									register_error
								);
								return false;
							}
							pack_worlds.push_back(world);
							continue;
						}
						if (replace_entry == fields.end() || !replace_entry->second.is_string() ||
							replace_entry->second.as_string().empty() ||
							replace_entry->second.as_string().size() > 64) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": replace must name an existing 1..64 byte world"
							);
							return false;
						}
						world.name = replace_entry->second.as_string();
						if (world_names_.find(world.name) == world_names_.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": unknown replacement world " + world.name
							);
							return false;
						}
						if (mod_worlds_.find(world.name) != mod_worlds_.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": world is already replaced: " + world.name
							);
							return false;
						}
						for (const WorldDefinition &existing : pack_worlds) {
							if (existing.name == world.name) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": world " +
									record.name + ": duplicate replacement world " + world.name
								);
								return false;
							}
						}
						std::int64_t value = 0;
						std::string world_error;
						if (!ReadPackInteger(fields, "x_power", 1, 16, &value, &world_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": " + world_error
							);
							return false;
						}
						world.x_power = static_cast<int>(value);
						if (!ReadPackInteger(fields, "y_power", 1, 16, &value, &world_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": world " +
								record.name + ": " + world_error
							);
							return false;
						}
						world.y_power = static_cast<int>(value);
						pack_worlds.push_back(world);
					}
					if (category == TypeCategory::Town) {
						TownDefinition town;
						const auto replace_entry = fields.find("replace");
						const auto template_entry = fields.find("template");
						if (replace_entry != fields.end() && template_entry != fields.end()) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": town " +
								record.name + ": replace and template are mutually exclusive"
							);
							return false;
						}
						if (replace_entry != fields.end()) {
							if (!replace_entry->second.is_string() ||
								replace_entry->second.as_string().empty() ||
								replace_entry->second.as_string().size() > 64) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": replace must name an existing 1..64 byte town"
								);
								return false;
							}
							town.name = replace_entry->second.as_string();
							const auto base = town_names_.find(town.name);
							if (base == town_names_.end()) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": unknown replacement town " + town.name
								);
								return false;
							}
							if (mod_towns_.find(town.name) != mod_towns_.end()) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": town is already replaced: " + town.name
								);
								return false;
							}
							town.world = towns_[base->second].world;
							town.kind = towns_[base->second].kind;
						} else if (template_entry != fields.end()) {
							if (!template_entry->second.is_string() ||
								template_entry->second.as_string().empty() ||
								template_entry->second.as_string().size() > 64) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": template must name an existing 1..64 byte town"
								);
								return false;
							}
							town.name = record.name;
							const std::size_t colon = town.name.find(':');
							if (colon != std::string::npos &&
								town.name.find('/') == std::string::npos) {
								town.name = town.name.substr(0, colon + 1) + "town/" +
											town.name.substr(colon + 1);
							}
							town.template_name = template_entry->second.as_string();
							const auto base = town_names_.find(town.template_name);
							if (base == town_names_.end()) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": unknown template town " + town.template_name
								);
								return false;
							}
							town.world = towns_[base->second].world;
							town.kind = towns_[base->second].kind;
							town.add = true;
							if (fields.find("world") != fields.end()) {
								std::string world;
								std::string town_field_error;
								if (!ReadPackString(fields, "world", &world, &town_field_error) ||
									FindWorld(world) == nullptr) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": town " +
										record.name + ": world must name an existing world"
									);
									return false;
								}
								town.world = world;
							}
							if (town_names_.find(town.name) != town_names_.end() ||
								mod_towns_.find(town.name) != mod_towns_.end()) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": town already exists: " + town.name
								);
								return false;
							}
						} else {
							add_warning(
								"type pack " + pack_path.generic_string() + ": town " +
								record.name + ": replace or template is required"
							);
							return false;
						}
						for (const TownDefinition &existing : pack_towns) {
							if (existing.name == town.name) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": town " +
									record.name + ": duplicate town " + town.name
								);
								return false;
							}
						}
						std::int64_t value = 0;
						std::string town_error;
						if (!ReadPackInteger(fields, "x", 0, 1000000, &value, &town_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": town " +
								record.name + ": " + town_error
							);
							return false;
						}
						town.x = static_cast<int>(value);
						if (!ReadPackInteger(fields, "y", 0, 1000000, &value, &town_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": town " +
								record.name + ": " + town_error
							);
							return false;
						}
						town.y = static_cast<int>(value);
						const WorldDefinition *world = FindWorld(town.world);
						if (world == nullptr || town.x >= (1 << world->x_power) ||
							town.y >= (1 << world->y_power)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": town " +
								record.name + ": position is outside world " + town.world
							);
							return false;
						}
						pack_towns.push_back(town);
					}
					if (category == TypeCategory::Mech) {
						MechDefinition mech;
						mech.name = record.name;
						const auto model_entry = fields.find("model");
						if (model_entry == fields.end() || !model_entry->second.is_string() ||
							model_entry->second.as_string().empty() ||
							model_entry->second.as_string().size() > 64) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": mech " + mech.name +
								": model must be a 1..64 byte string"
							);
							return false;
						}
						mech.model = model_entry->second.as_string();
						if (!SafeModelName(mech.model)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": mech " + mech.name +
								": model must be a safe name"
							);
							return false;
						}
						std::int64_t value = 0;
						std::string mech_error;
						if (!ReadPackInteger(fields, "type", 0, 5, &value, &mech_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": mech " + mech.name +
								": " + mech_error
							);
							return false;
						}
						mech.type = static_cast<int>(value);
						if (fields.find("category") != fields.end()) {
							if (!ReadPackInteger(fields, "category", 0, 2, &value, &mech_error)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": mech " +
									mech.name + ": " + mech_error
								);
								return false;
							}
							mech.category = static_cast<int>(value);
						}
						auto optional = [&](const char *field, std::int64_t minimum, int *target) {
							if (fields.find(field) == fields.end()) {
								return true;
							}
							std::int64_t parsed = 0;
							if (!ReadPackInteger(
									fields, field, minimum, 1000000, &parsed, &mech_error
								)) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": mech " +
									mech.name + ": " + mech_error
								);
								return false;
							}
							*target = static_cast<int>(parsed);
							return true;
						};
						if (!optional("price", 0, &mech.price) ||
							!optional("sell_price", 0, &mech.sell_price) ||
							!optional("max_speed", -1000000, &mech.max_speed) ||
							!optional("max_armor", -1000000, &mech.max_armor) ||
							!optional("max_energy", -1000000, &mech.max_energy) ||
							!optional("delta_energy", -1000000, &mech.delta_energy) ||
							!optional("drop_energy", -1000000, &mech.drop_energy) ||
							!optional("drop_time", -1000000, &mech.drop_time) ||
							!optional("max_fire", -1000000, &mech.max_fire) ||
							!optional("max_water", -1000000, &mech.max_water) ||
							!optional("max_oxigen", -1000000, &mech.max_oxigen) ||
							!optional("max_fly", -1000000, &mech.max_fly) ||
							!optional("max_damage", -1000000, &mech.max_damage) ||
							!optional("max_teleport", -1000000, &mech.max_teleport)) {
							return false;
						}
						const auto box_entry = fields.find("box");
						if (box_entry != fields.end()) {
							if (!box_entry->second.is_array() ||
								box_entry->second.as_array().size() != 4) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": mech " +
									mech.name + ": box must be an array of four integers"
								);
								return false;
							}
							for (std::size_t index = 0; index < 4; ++index) {
								const toml::value &box_value = box_entry->second.as_array()[index];
								if (!box_value.is_integer() || box_value.as_integer() < 0 ||
									box_value.as_integer() > 1000000) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": mech " +
										mech.name + ": box values must be 0..1000000"
									);
									return false;
								}
								mech.box[index] = static_cast<int>(box_value.as_integer());
							}
						}
						pack_mechs.push_back(mech);
					}
					if (category == TypeCategory::Tabutask) {
						TabutaskOfferDefinition offer;
						offer.name = record.name;
						const std::size_t colon = offer.name.find(':');
						if (colon != std::string::npos &&
							offer.name.find('/') == std::string::npos) {
							offer.name = offer.name.substr(0, colon + 1) + "tabutask/" +
										 offer.name.substr(colon + 1);
						}
						std::string offer_error;
						if (!ReadPackString(fields, "town", &offer.town, &offer_error) ||
							!ReadPackString(fields, "target", &offer.target, &offer_error) ||
							!ReadPackString(fields, "work", &offer.work, &offer_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": " + offer_error
							);
							return false;
						}
						const auto target_id = vangers::core::TabutaskTargetId(offer.target);
						std::string canonical_work;
						if (!NormalizeTabutaskWorkName(
								manifest.name, offer.work, &canonical_work, &offer_error
							)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": " + offer_error
							);
							return false;
						}
						offer.work = std::move(canonical_work);
						if (target_id < 0) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": unknown target or work"
							);
							return false;
						}
						const TownDefinition *town = FindTown(offer.town);
						if (town == nullptr) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": unknown town " + offer.town
							);
							return false;
						}
						offer.world = town->world;
						if (fields.find("world") != fields.end() &&
							!ReadPackString(fields, "world", &offer.world, &offer_error)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": " + offer_error
							);
							return false;
						}
						if (FindWorld(offer.world) == nullptr) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": unknown world " + offer.world
							);
							return false;
						}
						if (target_id == 1 || target_id == 2) {
							if (!ReadPackString(
									fields, "target_town", &offer.target_town, &offer_error
								) ||
								FindTown(offer.target_town) == nullptr) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": tabutask " +
									offer.name + ": target_town must name an existing town"
								);
								return false;
							}
						}
						if (fields.find("race_mech") != fields.end()) {
							if (!ReadPackString(
									fields, "race_mech", &offer.race_mech, &offer_error
								) ||
								FindMech(offer.race_mech) == nullptr) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": tabutask " +
									offer.name + ": race_mech must name an existing mech"
								);
								return false;
							}
						}
						auto optional_int =
							[&](const char *field, int minimum, int maximum, int *out) {
								if (fields.find(field) == fields.end()) {
									return true;
								}
								std::int64_t value = 0;
								if (!ReadPackInteger(
										fields, field, minimum, maximum, &value, &offer_error
									)) {
									add_warning(
										"type pack " + pack_path.generic_string() + ": tabutask " +
										offer.name + ": " + offer_error
									);
									return false;
								}
								*out = static_cast<int>(value);
								return true;
							};
						if (!optional_int("cash", 0, 1000000, &offer.cash) ||
							!optional_int("luck", -1000, 1000, &offer.luck) ||
							!optional_int("cycle", 0, 1000000, &offer.cycle) ||
							!optional_int("priority", 0, 100, &offer.priority) ||
							!optional_int("param", -1, 1000000, &offer.param) ||
							!optional_int("race_start", 0, 1000000, &offer.race_start)) {
							return false;
						}
						if (!ReadPackStringArray(fields, "items", &offer.items, &offer_error) ||
							!ReadPackIntArray(
								fields, "counts", 0, 1000000, &offer.counts, &offer_error
							) ||
							!ReadPackIntArray(
								fields, "flags", 0, 0x7fffffff, &offer.flags, &offer_error
							)) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name + ": " + offer_error
							);
							return false;
						}
						const bool vangers_target = target_id == 13;
						const std::size_t item_count =
							vangers_target ? offer.flags.size() : offer.items.size();
						if (offer.counts.size() != item_count ||
							(!vangers_target && !offer.flags.empty()) ||
							(vangers_target && !offer.items.empty()) || item_count > 16) {
							add_warning(
								"type pack " + pack_path.generic_string() + ": tabutask " +
								offer.name +
								": items/counts or flags/counts must have the same length"
							);
							return false;
						}
						for (const std::string &item : offer.items) {
							if (FindItem(item) == nullptr) {
								add_warning(
									"type pack " + pack_path.generic_string() + ": tabutask " +
									offer.name + ": unknown item " + item
								);
								return false;
							}
						}
						pack_tabutask_offers.push_back(std::move(offer));
					}
					std::string register_error;
					if (!candidate.Register(record, &register_error)) {
						add_warning(
							"type pack " + pack_path.generic_string() + ": " + register_error
						);
						return false;
					}
				}
			}
		}
		const auto saved_mod_items = mod_items_;
		const auto saved_mod_mechs = mod_mechs_;
		const auto saved_mod_music = mod_music_;
		const auto saved_mod_sounds = mod_sounds_;
		const auto saved_mod_effects = mod_effects_;
		const auto saved_mod_messages = mod_messages_;
		const auto saved_worlds = worlds_;
		const auto saved_mod_worlds = mod_worlds_;
		const auto saved_towns = towns_;
		const auto saved_mod_towns = mod_towns_;
		const auto saved_mod_passages = mod_passages_;
		const auto saved_mod_tabutask_offers = mod_tabutask_offers_;
		auto rollback = [&]() {
			mod_items_ = saved_mod_items;
			mod_mechs_ = saved_mod_mechs;
			mod_music_ = saved_mod_music;
			mod_sounds_ = saved_mod_sounds;
			mod_effects_ = saved_mod_effects;
			mod_messages_ = saved_mod_messages;
			worlds_ = saved_worlds;
			mod_worlds_ = saved_mod_worlds;
			towns_ = saved_towns;
			mod_towns_ = saved_mod_towns;
			mod_passages_ = saved_mod_passages;
			mod_tabutask_offers_ = saved_mod_tabutask_offers;
		};
		for (const ItemDefinition &item : pack_items) {
			std::string item_error;
			if (!DefineItem(item, &item_error)) {
				add_warning("type pack " + manifest.name + ": " + item_error);
				mod_items_ = saved_mod_items;
				return false;
			}
		}
		for (const MechDefinition &mech : pack_mechs) {
			std::string mech_error;
			if (!DefineMech(mech, &mech_error)) {
				add_warning("type pack " + manifest.name + ": " + mech_error);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				return false;
			}
		}
		for (const MusicDefinition &music : pack_music) {
			if (FindMusic(music.name) != nullptr) {
				add_warning("type pack " + manifest.name + ": music already exists: " + music.name);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				return false;
			}
			mod_music_[music.name] = music;
		}
		for (const SoundDefinition &sound : pack_sounds) {
			if (FindSound(sound.name) != nullptr) {
				add_warning("type pack " + manifest.name + ": sound already exists: " + sound.name);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				mod_sounds_ = saved_mod_sounds;
				mod_effects_ = saved_mod_effects;
				mod_messages_ = saved_mod_messages;
				worlds_ = saved_worlds;
				mod_worlds_ = saved_mod_worlds;
				towns_ = saved_towns;
				mod_towns_ = saved_mod_towns;
				mod_passages_ = saved_mod_passages;
				return false;
			}
			mod_sounds_[sound.name] = sound;
		}
		for (const EffectDefinition &effect : pack_effects) {
			if (FindEffect(effect.name) != nullptr) {
				add_warning(
					"type pack " + manifest.name + ": effect already exists: " + effect.name
				);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				mod_sounds_ = saved_mod_sounds;
				mod_effects_ = saved_mod_effects;
				mod_messages_ = saved_mod_messages;
				worlds_ = saved_worlds;
				mod_worlds_ = saved_mod_worlds;
				towns_ = saved_towns;
				mod_towns_ = saved_mod_towns;
				mod_passages_ = saved_mod_passages;
				return false;
			}
			mod_effects_[effect.name] = effect;
		}
		for (const MessageDefinition &message : pack_messages) {
			if (FindMessage(message.name) != nullptr) {
				add_warning(
					"type pack " + manifest.name + ": message already exists: " + message.name
				);
				rollback();
				return false;
			}
			mod_messages_[message.name] = message;
		}
		for (const WorldDefinition &world : pack_worlds) {
			if (world.add) {
				if (mod_worlds_.find(world.name) != mod_worlds_.end()) {
					add_warning(
						"type pack " + manifest.name + ": world already exists: " + world.name
					);
					rollback();
					return false;
				}
				mod_worlds_[world.name] = world;
				continue;
			}
			const auto index = world_names_.find(world.name);
			if (index == world_names_.end()) {
				add_warning("type pack " + manifest.name + ": unknown world: " + world.name);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				mod_sounds_ = saved_mod_sounds;
				mod_effects_ = saved_mod_effects;
				mod_messages_ = saved_mod_messages;
				worlds_ = saved_worlds;
				mod_worlds_ = saved_mod_worlds;
				towns_ = saved_towns;
				mod_towns_ = saved_mod_towns;
				mod_passages_ = saved_mod_passages;
				return false;
			}
			const int x_size = 1 << world.x_power;
			const int y_size = 1 << world.y_power;
			for (const TownDefinition &town : towns_) {
				if (town.world != world.name) {
					continue;
				}
				int x = town.x;
				int y = town.y;
				for (const TownDefinition &replacement : pack_towns) {
					if (replacement.name == town.name) {
						x = replacement.x;
						y = replacement.y;
						break;
					}
				}
				if (x < 0 || x >= x_size || y < 0 || y >= y_size) {
					add_warning(
						"type pack " + manifest.name + ": world " + world.name +
						" is too small for town " + town.name
					);
					mod_items_ = saved_mod_items;
					mod_mechs_ = saved_mod_mechs;
					mod_music_ = saved_mod_music;
					mod_sounds_ = saved_mod_sounds;
					mod_effects_ = saved_mod_effects;
					mod_messages_ = saved_mod_messages;
					worlds_ = saved_worlds;
					mod_worlds_ = saved_mod_worlds;
					towns_ = saved_towns;
					mod_towns_ = saved_mod_towns;
					mod_passages_ = saved_mod_passages;
					return false;
				}
			}
			worlds_[index->second].x_power = world.x_power;
			worlds_[index->second].y_power = world.y_power;
			mod_worlds_[world.name] = world;
		}
		for (const TownDefinition &town : pack_towns) {
			if (town.add) {
				mod_towns_[town.name] = town;
				continue;
			}
			const auto index = town_names_.find(town.name);
			if (index == town_names_.end()) {
				add_warning("type pack " + manifest.name + ": unknown town: " + town.name);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				mod_sounds_ = saved_mod_sounds;
				mod_effects_ = saved_mod_effects;
				mod_messages_ = saved_mod_messages;
				worlds_ = saved_worlds;
				mod_worlds_ = saved_mod_worlds;
				towns_ = saved_towns;
				mod_towns_ = saved_mod_towns;
				mod_passages_ = saved_mod_passages;
				return false;
			}
			TownDefinition &target = towns_[index->second];
			const WorldDefinition *world = FindWorld(target.world);
			if (world == nullptr || town.x < 0 || town.x >= (1 << world->x_power) || town.y < 0 ||
				town.y >= (1 << world->y_power)) {
				add_warning(
					"type pack " + manifest.name + ": town " + town.name + " is outside world " +
					target.world
				);
				mod_items_ = saved_mod_items;
				mod_mechs_ = saved_mod_mechs;
				mod_music_ = saved_mod_music;
				mod_sounds_ = saved_mod_sounds;
				mod_effects_ = saved_mod_effects;
				mod_messages_ = saved_mod_messages;
				worlds_ = saved_worlds;
				mod_worlds_ = saved_mod_worlds;
				towns_ = saved_towns;
				mod_towns_ = saved_mod_towns;
				mod_passages_ = saved_mod_passages;
				return false;
			}
			target.x = town.x;
			target.y = town.y;
			mod_towns_[town.name] = town;
		}
		for (const PassageDefinition &passage : pack_passages) {
			if (FindPassage(passage.from_world, passage.to_world) != nullptr ||
				mod_passages_.find(passage.name) != mod_passages_.end()) {
				add_warning(
					"type pack " + manifest.name + ": passage already exists: " + passage.name
				);
				rollback();
				return false;
			}
			mod_passages_[passage.name] = passage;
		}
		for (const TabutaskOfferDefinition &offer : pack_tabutask_offers) {
			if (mod_tabutask_offers_.find(offer.name) != mod_tabutask_offers_.end()) {
				add_warning(
					"type pack " + manifest.name + ": tabutask already exists: " + offer.name
				);
				rollback();
				return false;
			}
			mod_tabutask_offers_[offer.name] = offer;
		}
		types_ = std::move(candidate);
		game_modes_ = std::move(candidate_modes);
		mod_capabilities_[manifest.name] = manifest.capabilities;
		if (!manifest.content_paths.empty()) {
			loaded_content_packs_.push_back(manifest.name);
		}
		return true;
	};

	std::unordered_map<std::string, std::size_t> index_by_name;
	for (std::size_t i = 0; i < manifests.size(); ++i) {
		const auto inserted = index_by_name.emplace(manifests[i].name, i);
		if (!inserted.second) {
			add_warning("type pack " + manifests[i].name + ": duplicate mod name");
			manifests[i].valid = false;
		}
	}

	// Second pass: deterministic dependency order. Dependencies load before
	// dependents; missing, disabled or failed dependencies disable the
	// dependent pack while unrelated packs keep loading. Cycles are reported
	// once per cycle and fail every member.
	std::vector<int> visit_state(manifests.size(), 0);
	std::vector<bool> pack_ok(manifests.size(), false);
	std::vector<std::size_t> stack;
	std::vector<std::string> reported_cycles;
	auto visit = [&](auto &&self, std::size_t index) -> void {
		if (visit_state[index] == 2) {
			return;
		}
		if (visit_state[index] == 1) {
			const auto start = std::find(stack.begin(), stack.end(), index);
			std::vector<std::string> members;
			for (auto it = start; it != stack.end(); ++it) {
				members.push_back(manifests[*it].name);
			}
			std::sort(members.begin(), members.end());
			std::string cycle_key;
			for (const std::string &member : members) {
				cycle_key += member;
				cycle_key += '\n';
			}
			if (std::find(reported_cycles.begin(), reported_cycles.end(), cycle_key) ==
				reported_cycles.end()) {
				reported_cycles.push_back(cycle_key);
				std::string message = "type pack " + manifests[index].name + ": dependency cycle: ";
				for (auto it = start; it != stack.end(); ++it) {
					message += manifests[*it].name;
					message += " -> ";
				}
				message += manifests[index].name;
				add_warning(std::move(message));
			}
			pack_ok[index] = false;
			return;
		}

		const ContentPackManifest &manifest = manifests[index];
		if (!manifest.enabled || !manifest.valid) {
			visit_state[index] = 2;
			return;
		}
		visit_state[index] = 1;
		stack.push_back(index);
		bool dependencies_ok = true;
		for (const std::string &dependency : manifest.dependencies) {
			const auto found = index_by_name.find(dependency);
			if (found == index_by_name.end()) {
				add_warning("type pack " + manifest.name + ": unknown dependency " + dependency);
				dependencies_ok = false;
				continue;
			}
			const std::size_t dependency_index = found->second;
			if (!manifests[dependency_index].enabled) {
				add_warning(
					"type pack " + manifest.name + ": dependency " + dependency + " is disabled"
				);
				dependencies_ok = false;
				continue;
			}
			self(self, dependency_index);
			if (!pack_ok[dependency_index]) {
				add_warning(
					"type pack " + manifest.name + ": dependency " + dependency + " failed"
				);
				dependencies_ok = false;
			}
		}
		stack.pop_back();
		visit_state[index] = 2;
		if (!dependencies_ok) {
			return;
		}
		pack_ok[index] = load_pack(manifest);
	};
	for (std::size_t i = 0; i < manifests.size(); ++i) {
		if (manifests[i].enabled) {
			visit(visit, i);
		}
	}
	return true;
}

bool GameData::SealTypes(std::string *error) {
	if (!loaded_) {
		if (error != nullptr) {
			*error = "game data is not loaded";
		}
		return false;
	}
	// Assign pack work ids after the base range in canonical name order so the
	// ids are stable across pack directory order and process runs.
	std::vector<std::string> work_names;
	for (const auto &entry : mod_tabutask_offers_) {
		if (vangers::core::TabutaskWorkId(entry.second.work) < 0) {
			work_names.push_back(entry.second.work);
		}
	}
	std::sort(work_names.begin(), work_names.end());
	work_names.erase(std::unique(work_names.begin(), work_names.end()), work_names.end());
	mod_tabutask_work_names_ = work_names;
	mod_tabutask_work_ids_.clear();
	for (std::size_t index = 0; index < work_names.size(); ++index) {
		mod_tabutask_work_ids_[work_names[index]] =
			static_cast<int>(vangers::core::kNamedTabutaskCount + index);
	}
	if (type_catalog_error_.empty() && !types_.IsSealed()) {
		return types_.Seal(error);
	}
	return type_catalog_error_.empty();
}

int GameData::FindTabutaskWorkId(std::string_view name) const {
	const int base = vangers::core::TabutaskWorkId(name);
	if (base >= 0) {
		return base;
	}
	const auto found = mod_tabutask_work_ids_.find(std::string(name));
	return found != mod_tabutask_work_ids_.end() ? found->second : -1;
}

const char *GameData::FindTabutaskWorkName(int id) const {
	if (id < 0) {
		return nullptr;
	}
	const char *base = vangers::core::TabutaskWorkName(id);
	if (base != nullptr) {
		return base;
	}
	const std::size_t index = static_cast<std::size_t>(id) - vangers::core::kNamedTabutaskCount;
	if (index >= mod_tabutask_work_names_.size()) {
		return nullptr;
	}
	return mod_tabutask_work_names_[index].c_str();
}

bool GameData::ModHasCapability(std::string_view mod, std::string_view capability) const {
	const auto found = mod_capabilities_.find(std::string(mod));
	if (found == mod_capabilities_.end()) {
		return false;
	}
	return std::find(found->second.begin(), found->second.end(), capability) != found->second.end();
}

bool GameData::RegisterType(const TypeRecord &record, std::string *error) {
	if (!loaded_) {
		if (error != nullptr) {
			*error = "game data is not loaded";
		}
		return false;
	}
	if (!type_catalog_error_.empty()) {
		if (error != nullptr) {
			*error = type_catalog_error_;
		}
		return false;
	}
	return types_.Register(record, error);
}

bool GameData::LoadBaseMusic() {
	struct Entry {
		const char *name;
		const char *file;
		int legacy_id;
	};
	// Mirrors sound/music.cpp getTrackPathName(). The script catalog keeps the
	// legacy ST_* names as aliases and stable track ids.
	static const Entry entries[] = {
		{"ST_INTRO", "resource/music/track02.ogg", 2},
		{"ST_FOSTRAL", "resource/music/track03.ogg", 3},
		{"ST_GLORX", "resource/music/track04.ogg", 4},
		{"ST_NECROSS", "resource/music/track05.ogg", 5},
		{"ST_XPLO", "resource/music/track06.ogg", 6},
		{"ST_SECRETS", "resource/music/track07.ogg", 7},
		{"ST_GAMEOVER", "resource/music/track08.ogg", 8},
		{"ST_THEEND", "resource/music/track09.ogg", 9},
		{"ST_THEEND_DOUBLE", "resource/music/track10.ogg", 10},
		{"ST_DOUBLE", "resource/music/track01.ogg", 11},
	};
	music_.clear();
	music_names_.clear();
	music_.reserve(sizeof(entries) / sizeof(entries[0]));
	for (const Entry &entry : entries) {
		MusicDefinition music;
		music.name = entry.name;
		music.file = entry.file;
		music.legacy_id = entry.legacy_id;
		music_names_[music.name] = music_.size();
		music_.push_back(std::move(music));
	}
	return true;
}

bool GameData::LoadBaseEffects() {
	base_effects_.clear();
	base_effects_.reserve(vangers::core::kNamedEffectCount);
	for (const vangers::core::NamedEffect &effect : vangers::core::kNamedEffects) {
		EffectDefinition definition;
		definition.name = effect.name;
		definition.effect_id = effect.legacy_id;
		base_effects_.push_back(std::move(definition));
	}
	return true;
}

bool GameData::LoadBaseSounds() {
	base_sounds_.clear();
	base_sounds_.reserve(vangers::core::kNamedEffectCount);
	for (const vangers::core::NamedEffect &effect : vangers::core::kNamedEffects) {
		SoundDefinition definition;
		definition.name = effect.name;
		definition.legacy_id = effect.legacy_id;
		base_sounds_.push_back(std::move(definition));
	}
	return true;
}

bool GameData::LoadBaseBullets() {
	base_bullets_.clear();
	base_bullets_.reserve(vangers::core::kNamedBulletCount);
	for (const vangers::core::NamedBullet &bullet : vangers::core::kNamedBullets) {
		BulletDefinition definition;
		definition.name = bullet.name;
		definition.bullet_id = bullet.legacy_id;
		base_bullets_.push_back(std::move(definition));
	}
	return true;
}

bool GameData::LoadBaseTabutasks() {
	base_tabutasks_.clear();
	base_tabutasks_.reserve(vangers::core::kNamedTabutaskCount);
	for (const vangers::core::NamedTabutask &task : vangers::core::kNamedTabutasks) {
		TabutaskDefinition definition;
		definition.name = task.name;
		definition.work_id = task.legacy_id;
		base_tabutasks_.push_back(std::move(definition));
	}
	return true;
}

bool GameData::LoadBaseModels(const std::string &path, std::string *error) {
	base_models_.clear();
	model_names_.clear();
	std::string text;
	if (!ReadFile(path, &text, error)) {
		return false;
	}
	constexpr int kMaxModels = 1024;
	std::istringstream input(text);
	std::string line;
	int expected = -1;
	int pending_id = -1;
	int loaded = 0;
	std::unordered_map<int, bool> ids;
	while (std::getline(input, line)) {
		const std::size_t comment = line.find("//");
		if (comment != std::string::npos) {
			line.resize(comment);
		}
		const std::size_t first = line.find_first_not_of(" \t\r");
		if (first == std::string::npos) {
			continue;
		}
		const std::size_t last = line.find_last_not_of(" \t\r");
		line = line.substr(first, last - first + 1);
		std::istringstream words(line);
		std::string key;
		words >> key;
		if (key == "NumModel") {
			std::string value;
			int count = 0;
			if (!(words >> value) || !ParseInt(value, &count, path, error) || count < 0 ||
				count > kMaxModels) {
				if (error != nullptr && error->empty()) {
					*error = "invalid model count in " + path;
				}
				return false;
			}
			expected = count;
			continue;
		}
		if (key == "ModelNum") {
			std::string value;
			int id = 0;
			if (pending_id >= 0 || !(words >> value) || !ParseInt(value, &id, path, error) ||
				id < 0 || id > kMaxModels) {
				if (error != nullptr && error->empty()) {
					*error = "invalid model id in " + path;
				}
				return false;
			}
			if (ids.find(id) != ids.end()) {
				if (error != nullptr) {
					*error = "duplicate model id in " + path;
				}
				return false;
			}
			ids[id] = true;
			pending_id = id;
			continue;
		}
		if (key != "NameID") {
			continue;
		}
		std::string name;
		words >> name;
		if (pending_id < 0 || name.empty() || name.size() > 64 ||
			name.find('\0') != std::string::npos) {
			if (error != nullptr) {
				*error = "invalid model name in " + path;
			}
			return false;
		}
		if (model_names_.find(name) != model_names_.end()) {
			if (error != nullptr) {
				*error = "duplicate model name in " + path + ": " + name;
			}
			return false;
		}
		ModelDefinition definition;
		definition.name = name;
		definition.model_id = pending_id;
		model_names_[name] = base_models_.size();
		base_models_.push_back(std::move(definition));
		pending_id = -1;
		++loaded;
	}
	if (expected >= 0 && loaded != expected) {
		if (error != nullptr) {
			*error = "model count mismatch in " + path;
		}
		return false;
	}
	return true;
}

const ModelDefinition *GameData::FindModel(std::string_view key) const {
	int model_id = 0;
	if (ParseNumericKey(key, &model_id)) {
		for (const ModelDefinition &model : base_models_) {
			if (model.model_id == model_id) {
				return &model;
			}
		}
		return nullptr;
	}
	const auto found = model_names_.find(std::string(key));
	if (found == model_names_.end()) {
		return nullptr;
	}
	return &base_models_[found->second];
}

const BulletDefinition *GameData::FindBullet(std::string_view key) const {
	int bullet_id = 0;
	if (ParseNumericKey(key, &bullet_id)) {
		for (const BulletDefinition &bullet : base_bullets_) {
			if (bullet.bullet_id == bullet_id) {
				return &bullet;
			}
		}
		return nullptr;
	}
	std::string name(key);
	constexpr std::string_view kPrefix = "base:bullet/";
	if (name.rfind(kPrefix, 0) == 0) {
		name.erase(0, kPrefix.size());
	}
	for (const BulletDefinition &bullet : base_bullets_) {
		if (bullet.name == name) {
			return &bullet;
		}
	}
	return nullptr;
}

bool GameData::LoadItems(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}
	if (tokens.size() < 2) {
		if (error != nullptr) {
			*error = "missing item count in " + path;
		}
		return false;
	}

	int count = 0;
	if (!ParseInt(tokens[1], &count, path, error) || count < 0) {
		return false;
	}

	std::size_t position = 2;
	for (int i = 0; i < count; ++i) {
		if (position + 8 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated item record in " + path;
			}
			return false;
		}

		ItemDefinition item;
		item.name = tokens[position++];
		int *fields[] = {
			&item.type,
			&item.steeler_full,
			&item.steeler_empty,
			&item.size,
			&item.count,
			&item.param1,
			&item.param2,
		};
		for (int *field : fields) {
			if (!ParseInt(tokens[position++], field, path, error)) {
				return false;
			}
		}

		items_.push_back(item);
		item_names_[item.name] = items_.size() - 1;
	}
	return true;
}

bool GameData::LoadMechs(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}
	if (tokens.size() < 4) {
		if (error != nullptr) {
			*error = "missing mech counts in " + path;
		}
		return false;
	}

	int main_count = 0;
	int ruffa_count = 0;
	int constructor_count = 0;
	if (!ParseInt(tokens[1], &main_count, path, error) ||
		!ParseInt(tokens[2], &ruffa_count, path, error) ||
		!ParseInt(tokens[3], &constructor_count, path, error)) {
		return false;
	}
	const int total = main_count + ruffa_count + constructor_count;
	if (total < 0) {
		if (error != nullptr) {
			*error = "invalid mech count in " + path;
		}
		return false;
	}

	std::size_t position = 4;
	for (int i = 0; i < total; ++i) {
		if (position + 20 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated mech record in " + path;
			}
			return false;
		}

		MechDefinition mech;
		mech.name = tokens[position++];
		int *fields[] = {
			&mech.type,
			&mech.price,
			&mech.sell_price,
			&mech.box[0],
			&mech.box[1],
			&mech.box[2],
			&mech.box[3],
			&mech.max_speed,
			&mech.max_armor,
			&mech.max_energy,
			&mech.delta_energy,
			&mech.drop_energy,
			&mech.drop_time,
			&mech.max_fire,
			&mech.max_water,
			&mech.max_oxigen,
			&mech.max_fly,
			&mech.max_damage,
			&mech.max_teleport,
		};
		for (int *field : fields) {
			if (!ParseInt(tokens[position++], field, path, error)) {
				return false;
			}
		}

		if (i < main_count) {
			mech.category = 0;
		} else if (i < main_count + ruffa_count) {
			mech.category = 1;
		} else {
			mech.category = 2;
		}

		mechs_.push_back(mech);
		mech_names_[mech.name] = mechs_.size() - 1;
	}
	return true;
}

bool GameData::LoadWorlds(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}

	std::size_t position = 1;
	while (position < tokens.size()) {
		if (position + 3 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated world record in " + path;
			}
			return false;
		}

		WorldDefinition world;
		world.name = tokens[position++];
		if (!ParseInt(tokens[position++], &world.x_power, path, error) ||
			!ParseInt(tokens[position++], &world.y_power, path, error)) {
			return false;
		}

		worlds_.push_back(world);
		world_names_[world.name] = worlds_.size() - 1;
	}
	return true;
}

bool GameData::LoadTownFile(const std::string &path, TownKind kind, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}

	std::size_t position = 1;
	while (position < tokens.size()) {
		if (position + 5 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated town record in " + path;
			}
			return false;
		}

		TownDefinition town;
		town.name = tokens[position++];
		town.world = tokens[position++];
		if (!ParseInt(tokens[position++], &town.x, path, error) ||
			!ParseInt(tokens[position++], &town.y, path, error)) {
			return false;
		}
		town.treasure = tokens[position++];
		town.kind = kind;

		if (FindWorld(town.world) == nullptr) {
			if (error != nullptr) {
				*error = "unknown world in " + path + ": " + town.world;
			}
			return false;
		}
		if (town.treasure != "none" && FindItem(town.treasure) == nullptr) {
			if (error != nullptr) {
				*error = "unknown treasure in " + path + ": " + town.treasure;
			}
			return false;
		}

		bool terminated = false;
		while (position < tokens.size()) {
			if (tokens[position] == "none") {
				++position;
				terminated = true;
				break;
			}
			if (position + 2 > tokens.size()) {
				if (error != nullptr) {
					*error = "truncated trade record in " + path + ": " + town.name;
				}
				return false;
			}

			TradeDefinition trade;
			trade.item = tokens[position++];
			trade.target_town = tokens[position++];
			if (FindItem(trade.item) == nullptr) {
				if (error != nullptr) {
					*error = "unknown trade item in " + path + ": " + trade.item;
				}
				return false;
			}
			town.trades.push_back(std::move(trade));
		}
		if (!terminated) {
			if (error != nullptr) {
				*error = "missing trade terminator in " + path + ": " + town.name;
			}
			return false;
		}

		if (town_names_.find(town.name) != town_names_.end()) {
			if (error != nullptr) {
				*error = "duplicate town in " + path + ": " + town.name;
			}
			return false;
		}
		towns_.push_back(std::move(town));
		town_names_[towns_.back().name] = towns_.size() - 1;
	}
	return true;
}

bool GameData::LoadBunches(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}

	std::size_t position = 1;
	while (position < tokens.size()) {
		if (position + 3 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated bunch record in " + path;
			}
			return false;
		}

		const std::string town_name = tokens[position++];
		const std::string bios = tokens[position++];
		int cycle_count = 0;
		if (!ParseInt(tokens[position++], &cycle_count, path, error) || cycle_count <= 0) {
			return false;
		}

		TownDefinition *town = FindTownMutable(town_name);
		if (town == nullptr || town->kind != TownKind::Escave) {
			if (error != nullptr) {
				*error = "bunch for unknown escave in " + path + ": " + town_name;
			}
			return false;
		}
		if (!town->bios.empty()) {
			if (error != nullptr) {
				*error = "duplicate bunch in " + path + ": " + town_name;
			}
			return false;
		}

		town->bios = bios;
		town->cycle_count = cycle_count;
		town->cycle_names.clear();
		for (int i = 0; i < cycle_count; ++i) {
			if (position + 5 > tokens.size()) {
				if (error != nullptr) {
					*error = "truncated bunch cycle in " + path + ": " + town_name;
				}
				return false;
			}
			town->cycle_names.push_back(tokens[position++]);

			int ignored = 0;
			if (!ParseInt(tokens[position++], &ignored, path, error) ||
				!ParseInt(tokens[position++], &ignored, path, error) ||
				!ParseInt(tokens[position++], &ignored, path, error)) {
				return false;
			}
			++position; // palette file

			if (position >= tokens.size()) {
				if (error != nullptr) {
					*error = "missing bunch game in " + path + ": " + town_name;
				}
				return false;
			}
			const std::string &game = tokens[position++];
			if (game == "none") {
				continue;
			}
			if (game == "RACE") {
				if (position + 7 > tokens.size()) {
					if (error != nullptr) {
						*error = "truncated RACE game in " + path + ": " + town_name;
					}
					return false;
				}
				position += 7;
				continue;
			}
			if (game == "HARVEST") {
				if (position + 4 > tokens.size()) {
					if (error != nullptr) {
						*error = "truncated HARVEST game in " + path + ": " + town_name;
					}
					return false;
				}
				position += 4;
				continue;
			}
			if (error != nullptr) {
				*error = "unknown bunch game in " + path + ": " + game;
			}
			return false;
		}
	}
	return true;
}

bool GameData::LinkTownTrades(std::string *error) {
	for (TownDefinition &town : towns_) {
		town.demands.clear();
	}
	for (const TownDefinition &town : towns_) {
		for (const TradeDefinition &trade : town.trades) {
			TownDefinition *target = FindTownMutable(trade.target_town);
			if (target == nullptr) {
				if (error != nullptr) {
					*error = "unknown trade target: " + trade.target_town + " from " + town.name;
				}
				return false;
			}
			bool found = false;
			for (const std::string &demand : target->demands) {
				if (demand == trade.item) {
					found = true;
					break;
				}
			}
			if (!found) {
				target->demands.push_back(trade.item);
			}
		}
	}
	return true;
}

bool GameData::LoadPassages(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}

	std::size_t position = 1;
	while (position < tokens.size()) {
		if (position + 5 > tokens.size()) {
			if (error != nullptr) {
				*error = "truncated passage record in " + path;
			}
			return false;
		}

		PassageDefinition passage;
		passage.name = tokens[position++];
		passage.from_world = tokens[position++];
		passage.to_world = tokens[position++];
		if (!ParseInt(tokens[position++], &passage.x, path, error) ||
			!ParseInt(tokens[position++], &passage.y, path, error)) {
			return false;
		}

		if (FindWorld(passage.from_world) == nullptr || FindWorld(passage.to_world) == nullptr) {
			if (error != nullptr) {
				*error = "passage references an unknown world in " + path + ": " + passage.name;
			}
			return false;
		}
		passages_.push_back(std::move(passage));
	}
	return true;
}

bool GameData::LoadPrices(const std::string &path, std::string *error) {
	std::vector<std::string> tokens;
	if (!ReadTokens(path, &tokens, error)) {
		return false;
	}

	std::string town;
	std::size_t position = 1;
	while (position < tokens.size()) {
		const std::string &token = tokens[position];
		if (item_names_.find(token) != item_names_.end()) {
			if (town.empty()) {
				if (error != nullptr) {
					*error = "item price before town name in " + path + ": " + token;
				}
				return false;
			}
			if (position + 2 >= tokens.size()) {
				if (error != nullptr) {
					*error = "truncated price record in " + path + ": " + token;
				}
				return false;
			}

			PriceDefinition price;
			if (!ParseInt(tokens[position + 1], &price.buy, path, error) ||
				!ParseInt(tokens[position + 2], &price.sell, path, error)) {
				return false;
			}
			prices_[town][token] = price;
			position += 3;
			continue;
		}

		// A town name is a non-item token. If the next two tokens are numbers
		// it is more likely an unknown item name: report it instead of silently
		// turning the numbers into towns.
		if (position + 2 < tokens.size()) {
			int ignored = 0;
			if (ParseNumericKey(tokens[position + 1], &ignored) &&
				ParseNumericKey(tokens[position + 2], &ignored)) {
				if (error != nullptr) {
					*error = "unknown item in " + path + ": " + token;
				}
				return false;
			}
		}

		town = token;
		++position;
	}
	return true;
}

const ItemDefinition *GameData::FindItem(std::string_view key) const {
	int type = 0;
	if (ParseNumericKey(key, &type)) {
		for (const ItemDefinition &item : items_) {
			if (item.type == type) {
				return &item;
			}
		}
		for (const auto &entry : mod_items_) {
			if (entry.second.type == type) {
				return &entry.second;
			}
		}
		return nullptr;
	}

	const auto found = item_names_.find(std::string(key));
	if (found != item_names_.end()) {
		return &items_[found->second];
	}
	const auto mod = mod_items_.find(std::string(key));
	if (mod != mod_items_.end()) {
		return &mod->second;
	}
	return nullptr;
}

bool GameData::DefineItem(const ItemDefinition &item, std::string *error) {
	if (item.name.empty() || item.name.size() > 64) {
		if (error != nullptr) {
			*error = "item name must be 1..64 bytes";
		}
		return false;
	}
	if (item.name.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "item name must not contain NUL";
		}
		return false;
	}
	if (item.type < 0 || item.size < 0 || item.size > 3 || item.count < 0 ||
		item.steeler_full < 0 || item.steeler_empty < 0 ||
		(item.status >= 0 && (item.status < 1 || item.status > 8))) {
		if (error != nullptr) {
			*error = "item fields are out of range";
		}
		return false;
	}
	if (FindItem(item.name) != nullptr) {
		if (error != nullptr) {
			*error = "item already exists: " + item.name;
		}
		return false;
	}
	if (FindItem(std::to_string(item.type)) != nullptr) {
		if (error != nullptr) {
			*error = "item type already exists: " + std::to_string(item.type);
		}
		return false;
	}
	mod_items_[item.name] = item;
	return true;
}

std::vector<ItemDefinition> GameData::ModItems() const {
	std::vector<ItemDefinition> result;
	result.reserve(mod_items_.size());
	for (const auto &entry : mod_items_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(), result.end(), [](const ItemDefinition &left, const ItemDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

bool GameData::DefineMech(const MechDefinition &mech, std::string *error) {
	if (mech.name.empty() || mech.name.size() > 64) {
		if (error != nullptr) {
			*error = "mech name must be 1..64 bytes";
		}
		return false;
	}
	if (mech.name.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "mech name must not contain NUL";
		}
		return false;
	}
	if (mech.model.empty() || mech.model.size() > 64 ||
		mech.model.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "mech model must be 1..64 bytes without NUL";
		}
		return false;
	}
	if (mech.type < 0 || mech.type > 5) {
		if (error != nullptr) {
			*error = "mech type must be 0..5";
		}
		return false;
	}
	if (mech.category < 0 || mech.category > 2) {
		if (error != nullptr) {
			*error = "mech category must be 0..2";
		}
		return false;
	}
	bool box_ok = true;
	for (int value : mech.box) {
		if (value < 0) {
			box_ok = false;
			break;
		}
	}
	if (mech.price < 0 || mech.sell_price < 0 || !box_ok) {
		if (error != nullptr) {
			*error = "mech price/sell/box values must be non-negative";
		}
		return false;
	}
	if (FindMech(mech.name) != nullptr) {
		if (error != nullptr) {
			*error = "mech already exists: " + mech.name;
		}
		return false;
	}
	mod_mechs_[mech.name] = mech;
	return true;
}

std::vector<MechDefinition> GameData::ModMechs() const {
	std::vector<MechDefinition> result;
	result.reserve(mod_mechs_.size());
	for (const auto &entry : mod_mechs_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(), result.end(), [](const MechDefinition &left, const MechDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<WorldDefinition> GameData::ModWorlds() const {
	std::vector<WorldDefinition> result;
	result.reserve(mod_worlds_.size());
	for (const auto &entry : mod_worlds_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const WorldDefinition &left, const WorldDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<EffectDefinition> GameData::ModEffects() const {
	std::vector<EffectDefinition> result;
	result.reserve(mod_effects_.size());
	for (const auto &entry : mod_effects_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const EffectDefinition &left, const EffectDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<MessageDefinition> GameData::ModMessages() const {
	std::vector<MessageDefinition> result;
	result.reserve(mod_messages_.size());
	for (const auto &entry : mod_messages_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const MessageDefinition &left, const MessageDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<PassageDefinition> GameData::ModPassages() const {
	std::vector<PassageDefinition> result;
	result.reserve(mod_passages_.size());
	for (const auto &entry : mod_passages_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const PassageDefinition &left, const PassageDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<TabutaskOfferDefinition> GameData::ModTabutaskOffers() const {
	std::vector<TabutaskOfferDefinition> result;
	result.reserve(mod_tabutask_offers_.size());
	for (const auto &entry : mod_tabutask_offers_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const TabutaskOfferDefinition &left, const TabutaskOfferDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<SoundDefinition> GameData::ModSounds() const {
	std::vector<SoundDefinition> result;
	result.reserve(mod_sounds_.size());
	for (const auto &entry : mod_sounds_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(),
		result.end(),
		[](const SoundDefinition &left, const SoundDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

std::vector<TownDefinition> GameData::ModTowns() const {
	std::vector<TownDefinition> result;
	result.reserve(mod_towns_.size());
	for (const auto &entry : mod_towns_) {
		result.push_back(entry.second);
	}
	std::sort(
		result.begin(), result.end(), [](const TownDefinition &left, const TownDefinition &right) {
			return left.name < right.name;
		}
	);
	return result;
}

const MusicDefinition *GameData::FindMusic(std::string_view key) const {
	int track = 0;
	if (ParseNumericKey(key, &track)) {
		for (const MusicDefinition &music : music_) {
			if (music.legacy_id == track) {
				return &music;
			}
		}
	}
	const auto found = music_names_.find(std::string(key));
	if (found != music_names_.end()) {
		return &music_[found->second];
	}
	const auto mod = mod_music_.find(std::string(key));
	if (mod != mod_music_.end()) {
		return &mod->second;
	}
	// Accept canonical type names as well: base:music/ST_INTRO and
	// example:music/theme resolve to the legacy short names.
	const std::size_t colon = key.find(':');
	if (colon != std::string_view::npos) {
		std::string leaf(key.substr(colon + 1));
		const std::size_t slash = leaf.rfind('/');
		if (slash != std::string::npos) {
			leaf = leaf.substr(slash + 1);
		}
		if (key.substr(0, colon) == "base") {
			const auto base = music_names_.find(leaf);
			if (base != music_names_.end()) {
				return &music_[base->second];
			}
		}
		const std::string short_name = std::string(key.substr(0, colon + 1)) + leaf;
		const auto short_mod = mod_music_.find(short_name);
		if (short_mod != mod_music_.end()) {
			return &short_mod->second;
		}
	}
	return nullptr;
}

const SoundDefinition *GameData::FindSound(std::string_view key) const {
	const std::size_t colon = key.find(':');
	if (colon != std::string_view::npos && key.substr(0, colon) == "base") {
		std::string leaf(key.substr(colon + 1));
		const std::size_t slash = leaf.rfind('/');
		if (slash != std::string::npos) {
			leaf = leaf.substr(slash + 1);
		}
		for (const SoundDefinition &sound : base_sounds_) {
			if (sound.name == leaf) {
				return &sound;
			}
		}
		return nullptr;
	}
	if (colon == std::string_view::npos) {
		for (const SoundDefinition &sound : base_sounds_) {
			if (sound.name == key) {
				return &sound;
			}
		}
	}
	const std::string short_key = ShortModKey(key);
	const auto found = mod_sounds_.find(short_key);
	if (found != mod_sounds_.end()) {
		return &found->second;
	}
	return nullptr;
}

const EffectDefinition *GameData::FindEffect(std::string_view key) const {
	const std::size_t colon = key.find(':');
	if (colon != std::string_view::npos && key.substr(0, colon) == "base") {
		std::string leaf(key.substr(colon + 1));
		const std::size_t slash = leaf.rfind('/');
		if (slash != std::string::npos) {
			leaf = leaf.substr(slash + 1);
		}
		for (const EffectDefinition &effect : base_effects_) {
			if (effect.name == leaf) {
				return &effect;
			}
		}
		return nullptr;
	}
	if (colon == std::string_view::npos) {
		for (const EffectDefinition &effect : base_effects_) {
			if (effect.name == key) {
				return &effect;
			}
		}
	}
	return FindModEffect(key);
}

const EffectDefinition *GameData::FindModEffect(std::string_view key) const {
	const std::string short_key = ShortModKey(key);
	const auto found = mod_effects_.find(short_key);
	if (found != mod_effects_.end()) {
		return &found->second;
	}
	return nullptr;
}

const MessageDefinition *GameData::FindMessage(std::string_view key) const {
	const std::string short_key = ShortModKey(key);
	const auto found = mod_messages_.find(short_key);
	if (found != mod_messages_.end()) {
		return &found->second;
	}
	return nullptr;
}

const MechDefinition *GameData::FindMech(std::string_view key) const {
	int type = 0;
	if (ParseNumericKey(key, &type)) {
		for (const MechDefinition &mech : mechs_) {
			if (mech.type == type) {
				return &mech;
			}
		}
		return nullptr;
	}

	const auto found = mech_names_.find(std::string(key));
	if (found == mech_names_.end()) {
		const auto mod = mod_mechs_.find(std::string(key));
		if (mod != mod_mechs_.end()) {
			return &mod->second;
		}
		return nullptr;
	}
	return &mechs_[found->second];
}

const WorldDefinition *GameData::FindWorld(std::string_view key) const {
	const auto found = world_names_.find(std::string(key));
	if (found != world_names_.end()) {
		return &worlds_[found->second];
	}
	const auto mod = mod_worlds_.find(std::string(key));
	if (mod != mod_worlds_.end()) {
		return &mod->second;
	}
	return nullptr;
}

const TownDefinition *GameData::FindTown(std::string_view name) const {
	const auto found = town_names_.find(std::string(name));
	if (found != town_names_.end()) {
		return &towns_[found->second];
	}
	const auto mod = mod_towns_.find(std::string(name));
	if (mod != mod_towns_.end()) {
		return &mod->second;
	}
	return nullptr;
}

TownDefinition *GameData::FindTownMutable(std::string_view name) {
	const auto found = town_names_.find(std::string(name));
	if (found == town_names_.end()) {
		return nullptr;
	}
	return &towns_[found->second];
}

const PassageDefinition *GameData::FindPassage(std::string_view from, std::string_view to) const {
	for (const PassageDefinition &passage : passages_) {
		if (passage.from_world == from && passage.to_world == to) {
			return &passage;
		}
	}
	for (const auto &entry : mod_passages_) {
		const PassageDefinition &passage = entry.second;
		if (passage.from_world == from && passage.to_world == to) {
			return &passage;
		}
	}
	return nullptr;
}

std::vector<std::string>
GameData::FindWorldRoute(std::string_view from, std::string_view to) const {
	std::vector<std::string> route;
	if (FindWorld(from) == nullptr || FindWorld(to) == nullptr) {
		return route;
	}
	const std::string start(from);
	const std::string goal(to);
	if (start == goal) {
		route.push_back(start);
		return route;
	}
	std::unordered_map<std::string, std::vector<std::string>> graph;
	auto add_edge = [&graph](const std::string &left, const std::string &right) {
		graph[left].push_back(right);
	};
	for (const PassageDefinition &passage : passages_) {
		add_edge(passage.from_world, passage.to_world);
		add_edge(passage.to_world, passage.from_world);
	}
	for (const auto &entry : mod_passages_) {
		add_edge(entry.second.from_world, entry.second.to_world);
		add_edge(entry.second.to_world, entry.second.from_world);
	}
	for (auto &entry : graph) {
		std::sort(entry.second.begin(), entry.second.end());
		entry.second.erase(
			std::unique(entry.second.begin(), entry.second.end()), entry.second.end()
		);
	}
	std::deque<std::string> queue;
	std::unordered_map<std::string, std::string> parent;
	queue.push_back(start);
	parent[start] = std::string();
	while (!queue.empty()) {
		const std::string current = std::move(queue.front());
		queue.pop_front();
		if (current == goal) {
			for (std::string step = goal;;) {
				route.push_back(step);
				const auto found = parent.find(step);
				if (found == parent.end() || found->second.empty()) {
					break;
				}
				step = found->second;
			}
			std::reverse(route.begin(), route.end());
			return route;
		}
		const auto neighbors = graph.find(current);
		if (neighbors == graph.end()) {
			continue;
		}
		for (const std::string &next : neighbors->second) {
			if (parent.find(next) != parent.end()) {
				continue;
			}
			parent[next] = current;
			queue.push_back(next);
		}
	}
	return route;
}

const TownDefinition *GameData::FindMainTown(std::string_view world) const {
	for (const TownDefinition &town : towns_) {
		if (town.world == world && town.kind == TownKind::Escave) {
			return &town;
		}
	}
	for (const auto &entry : mod_towns_) {
		if (entry.second.world == world && entry.second.kind == TownKind::Escave) {
			return &entry.second;
		}
	}
	return nullptr;
}

const PriceDefinition *GameData::FindPrice(std::string_view town, std::string_view item) const {
	const auto town_found = prices_.find(std::string(town));
	if (town_found == prices_.end()) {
		return nullptr;
	}
	const auto item_found = town_found->second.find(std::string(item));
	if (item_found == town_found->second.end()) {
		return nullptr;
	}
	return &item_found->second;
}

void GameData::Clear() {
	items_.clear();
	music_.clear();
	base_effects_.clear();
	base_sounds_.clear();
	base_bullets_.clear();
	base_tabutasks_.clear();
	base_models_.clear();
	model_names_.clear();
	mod_tabutask_offers_.clear();
	mod_tabutask_work_names_.clear();
	mod_tabutask_work_ids_.clear();
	mechs_.clear();
	worlds_.clear();
	towns_.clear();
	passages_.clear();
	item_names_.clear();
	music_names_.clear();
	mech_names_.clear();
	world_names_.clear();
	town_names_.clear();
	prices_.clear();
	mod_items_.clear();
	mod_mechs_.clear();
	mod_music_.clear();
	mod_sounds_.clear();
	mod_effects_.clear();
	mod_messages_.clear();
	mod_worlds_.clear();
	mod_passages_.clear();
	mod_towns_.clear();
	mod_capabilities_.clear();
	types_.Reset();
	game_modes_.Clear();
	type_catalog_error_.clear();
	content_pack_warnings_.clear();
	loaded_ = false;
}

bool GameData::RegisterLua(ScriptEngine &engine, std::string *error) {
	lua_State *L = engine.LuaState();
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (!loaded_) {
		if (error != nullptr) {
			*error = "game data is not loaded";
		}
		return false;
	}

	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "vangers host table is missing";
		}
		return false;
	}
	const int vangers_index = lua_gettop(L);

	lua_newtable(L);
	const int data_index = lua_gettop(L);

	lua_newtable(L);
	const int items_index = lua_gettop(L);
	for (const ItemDefinition &item : items_) {
		PushItemTable(L, item);
		const int item_index = lua_gettop(L);
		WrapReadOnly(L, item_index);

		lua_pushvalue(L, item_index);
		lua_setfield(L, items_index, item.name.c_str());
		lua_pop(L, 1);
	}
	WrapReadOnly(L, items_index);
	lua_setfield(L, data_index, "items");

	lua_newtable(L);
	const int mechs_index = lua_gettop(L);
	for (const MechDefinition &mech : mechs_) {
		PushMechTable(L, mech);
		const int mech_index = lua_gettop(L);
		WrapReadOnly(L, mech_index);

		lua_pushvalue(L, mech_index);
		lua_setfield(L, mechs_index, mech.name.c_str());
		lua_pop(L, 1);
	}
	WrapReadOnly(L, mechs_index);
	lua_setfield(L, data_index, "mechs");

	lua_newtable(L);
	const int worlds_index = lua_gettop(L);
	for (std::size_t i = 0; i < worlds_.size(); ++i) {
		const WorldDefinition &world = worlds_[i];
		PushWorldTable(L, world);
		const int world_index = lua_gettop(L);
		WrapReadOnly(L, world_index);

		lua_pushvalue(L, world_index);
		lua_setfield(L, worlds_index, world.name.c_str());

		lua_pushinteger(L, static_cast<lua_Integer>(i + 1));
		lua_pushvalue(L, world_index);
		lua_settable(L, worlds_index);
		lua_pop(L, 1);
	}
	WrapReadOnly(L, worlds_index);
	lua_setfield(L, data_index, "worlds");

	lua_newtable(L);
	const int towns_index = lua_gettop(L);
	for (std::size_t i = 0; i < towns_.size(); ++i) {
		const TownDefinition &town = towns_[i];
		PushTownTable(L, town);
		const int town_index = lua_gettop(L);
		WrapReadOnly(L, town_index);

		lua_pushvalue(L, town_index);
		lua_setfield(L, towns_index, town.name.c_str());

		lua_pushinteger(L, static_cast<lua_Integer>(i + 1));
		lua_pushvalue(L, town_index);
		lua_settable(L, towns_index);
		lua_pop(L, 1);
	}
	WrapReadOnly(L, towns_index);
	lua_setfield(L, data_index, "towns");

	lua_newtable(L);
	const int passages_index = lua_gettop(L);
	for (std::size_t i = 0; i < passages_.size(); ++i) {
		const PassageDefinition &passage = passages_[i];
		PushPassageTable(L, passage);
		const int passage_index = lua_gettop(L);
		WrapReadOnly(L, passage_index);

		lua_pushvalue(L, passage_index);
		lua_setfield(L, passages_index, passage.name.c_str());

		lua_pushinteger(L, static_cast<lua_Integer>(i + 1));
		lua_pushvalue(L, passage_index);
		lua_settable(L, passages_index);
		lua_pop(L, 1);
	}
	WrapReadOnly(L, passages_index);
	lua_setfield(L, data_index, "passages");

	lua_newtable(L);
	const int prices_index = lua_gettop(L);
	for (const auto &town_entry : prices_) {
		lua_newtable(L);
		const int town_index = lua_gettop(L);
		for (const auto &item_entry : town_entry.second) {
			PushPriceTable(L, item_entry.second);
			const int price_index = lua_gettop(L);
			WrapReadOnly(L, price_index);
			lua_setfield(L, town_index, item_entry.first.c_str());
		}
		WrapReadOnly(L, town_index);
		lua_setfield(L, prices_index, town_entry.first.c_str());
	}
	WrapReadOnly(L, prices_index);
	lua_setfield(L, data_index, "prices");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataItem, 1);
	lua_setfield(L, data_index, "item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataMech, 1);
	lua_setfield(L, data_index, "mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataWorld, 1);
	lua_setfield(L, data_index, "world");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataPrice, 1);
	lua_setfield(L, data_index, "price");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataTown, 1);
	lua_setfield(L, data_index, "town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataPassage, 1);
	lua_setfield(L, data_index, "passage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataItemCount, 1);
	lua_setfield(L, data_index, "item_count");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataDefineItem, 1);
	lua_setfield(L, data_index, "define_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataMechCount, 1);
	lua_setfield(L, data_index, "mech_count");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataWorldCount, 1);
	lua_setfield(L, data_index, "world_count");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataTownCount, 1);
	lua_setfield(L, data_index, "town_count");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataPassageCount, 1);
	lua_setfield(L, data_index, "passage_count");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaDataModMessages, 1);
	lua_setfield(L, data_index, "mod_messages");

	// Writable sub-tables for migration-side content/text/toml registries. The
	// outer data table stays read-only, but scripts may register validated
	// content and localization into these namespaces.
	lua_newtable(L);
	lua_setfield(L, data_index, "content");

	// `vangers.text` and `vangers.toml` are the real module tables. Creating
	// them before the Lua modules load lets `vangers.content.text/toml` alias
	// the same tables instead of exposing placeholder functions.
	lua_getfield(L, vangers_index, "text");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setfield(L, vangers_index, "text");
	}
	lua_setfield(L, data_index, "text");

	lua_getfield(L, vangers_index, "toml");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setfield(L, vangers_index, "toml");
	}
	lua_setfield(L, data_index, "toml");

	WrapReadOnly(L, data_index);
	lua_setfield(L, vangers_index, "data");

	if (ext_types_enabled_) {
		if (!type_catalog_error_.empty()) {
			lua_pop(L, 1); // vangers
			if (error != nullptr) {
				*error = type_catalog_error_;
			}
			return false;
		}
		lua_newtable(L);
		const int types_index = lua_gettop(L);
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesGet, 1);
		lua_setfield(L, types_index, "get");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesRegister, 1);
		lua_setfield(L, types_index, "register");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesList, 1);
		lua_setfield(L, types_index, "list");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesExists, 1);
		lua_setfield(L, types_index, "exists");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesCount, 1);
		lua_setfield(L, types_index, "count");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesLegacyId, 1);
		lua_setfield(L, types_index, "legacy_id");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesSimHash, 1);
		lua_setfield(L, types_index, "sim_hash");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesContentHash, 1);
		lua_setfield(L, types_index, "content_hash");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesSealed, 1);
		lua_setfield(L, types_index, "sealed");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesCategories, 1);
		lua_setfield(L, types_index, "categories");
		WrapReadOnly(L, types_index);
		lua_setfield(L, vangers_index, "types");
	} else {
		lua_pushnil(L);
		lua_setfield(L, vangers_index, "types");
	}

	lua_newtable(L);
	lua_getfield(L, vangers_index, "data");
	lua_setfield(L, -2, "data");
	lua_getfield(L, vangers_index, "types");
	lua_setfield(L, -2, "types");
	lua_newtable(L);
	for (const std::string &pack : loaded_content_packs_) {
		lua_pushlstring(L, pack.data(), pack.size());
		lua_rawseti(L, -2, static_cast<lua_Integer>(lua_rawlen(L, -2) + 1));
	}
	WrapReadOnly(L, lua_gettop(L));
	lua_setfield(L, -2, "packs");
	lua_getfield(L, vangers_index, "text");
	lua_setfield(L, -2, "text");
	lua_getfield(L, vangers_index, "toml");
	lua_setfield(L, -2, "toml");
	lua_setfield(L, vangers_index, "content");

	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
