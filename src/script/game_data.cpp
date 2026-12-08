#include "game_data.h"

#include "script_engine.h"

#include <cctype>
#include <charconv>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

const char *const PRM_SIGNATURE = "uniVang-ParametersFile_Ver_1";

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
	lua_pushinteger(L, static_cast<lua_Integer>(record.sim_hash));
	lua_setfield(L, -2, "sim_hash");
	lua_pushinteger(L, static_cast<lua_Integer>(record.content_hash));
	lua_setfield(L, -2, "content_hash");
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

} // namespace

bool GameData::LoadDirectory(const std::string &directory, std::string *error) {
	Clear();

	if (!LoadItems(JoinPath(directory, "item.prm"), error)) {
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
		item.steeler_full < 0 || item.steeler_empty < 0) {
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
		return nullptr;
	}
	return &mechs_[found->second];
}

const WorldDefinition *GameData::FindWorld(std::string_view key) const {
	const auto found = world_names_.find(std::string(key));
	if (found == world_names_.end()) {
		return nullptr;
	}
	return &worlds_[found->second];
}

const TownDefinition *GameData::FindTown(std::string_view name) const {
	const auto found = town_names_.find(std::string(name));
	if (found == town_names_.end()) {
		return nullptr;
	}
	return &towns_[found->second];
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
	mechs_.clear();
	worlds_.clear();
	towns_.clear();
	passages_.clear();
	item_names_.clear();
	mech_names_.clear();
	world_names_.clear();
	town_names_.clear();
	prices_.clear();
	mod_items_.clear();
	types_.Reset();
	type_catalog_error_.clear();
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

	// Writable sub-tables for migration-side content/text/toml registries. The
	// outer data table stays read-only, but scripts may register validated
	// content and localization into these namespaces.
	lua_newtable(L);
	lua_setfield(L, data_index, "content");
	lua_newtable(L);
	lua_setfield(L, data_index, "text");
	lua_newtable(L);
	lua_setfield(L, data_index, "toml");

	WrapReadOnly(L, data_index);
	lua_setfield(L, vangers_index, "data");

	if (ext_types_enabled_) {
		if (!types_.IsSealed()) {
			lua_pop(L, 1); // vangers
			if (error != nullptr) {
				*error = type_catalog_error_.empty()
					? "type registry is not sealed"
					: type_catalog_error_;
			}
			return false;
		}
		lua_newtable(L);
		const int types_index = lua_gettop(L);
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaTypesGet, 1);
		lua_setfield(L, types_index, "get");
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

	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
