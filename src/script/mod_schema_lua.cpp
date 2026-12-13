#include "mod_schema_lua.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <algorithm>
#include <cstring>
#include <new>
#include <string>
#include <utility>

namespace vangers::script {
namespace {

constexpr const char *kSchemaMetatable = "vangers.mod_schema";
constexpr const char *kObjectTypeMetatable = "vangers.mod_schema.object_type";
constexpr const char *kModeMetatable = "vangers.mod_schema.mode";

struct SchemaState {
	CompiledModSchema schema;
	bool frozen = false;
};

struct ObjectTypeHandle {
	std::string name;
};

struct ModeHandle {
	std::string name;
};

SchemaState *CheckSchema(lua_State *L, int index) {
	auto **slot = static_cast<SchemaState **>(luaL_checkudata(L, index, kSchemaMetatable));
	SchemaState *state = slot != nullptr ? *slot : nullptr;
	if (state == nullptr) {
		luaL_error(L, "mod_schema: schema state is unavailable");
	}
	if (state->frozen) {
		luaL_error(L, "mod_schema_frozen: mod_schema is already sealed");
	}
	return state;
}

void CheckAllowedKeys(
	lua_State *L,
	int index,
	std::initializer_list<const char *> allowed,
	const char *context
) {
	index = lua_absindex(L, index);
	lua_pushnil(L);
	while (lua_next(L, index) != 0) {
		if (lua_type(L, -2) != LUA_TSTRING) {
			lua_pop(L, 1);
			luaL_error(L, "%s: keys must be strings", context);
		}
		const std::string key = lua_tostring(L, -2);
		const bool known = std::any_of(
			allowed.begin(),
			allowed.end(),
			[&](const char *candidate) { return key == candidate; }
		);
		if (!known) {
			lua_pop(L, 1);
			luaL_error(L, "%s: unknown key '%s'", context, key.c_str());
		}
		lua_pop(L, 1);
	}
}

std::string GetString(
	lua_State *L,
	int index,
	const char *key,
	bool required,
	const std::string &fallback = {}
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (required) {
			luaL_error(L, "missing required key '%s'", key);
		}
		return fallback;
	}
	if (lua_type(L, -1) != LUA_TSTRING) {
		lua_pop(L, 1);
		luaL_error(L, "'%s' must be a string", key);
	}
	std::string value = lua_tostring(L, -1);
	lua_pop(L, 1);
	return value;
}

std::int64_t GetInteger(
	lua_State *L,
	int index,
	const char *key,
	bool required,
	std::int64_t fallback = 0
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (required) {
			luaL_error(L, "missing required key '%s'", key);
		}
		return fallback;
	}
	if (!lua_isinteger(L, -1)) {
		lua_pop(L, 1);
		luaL_error(L, "'%s' must be an integer", key);
	}
	const std::int64_t value = lua_tointeger(L, -1);
	lua_pop(L, 1);
	return value;
}

bool GetBoolean(lua_State *L, int index, const char *key, bool fallback = false) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		return fallback;
	}
	if (lua_type(L, -1) != LUA_TBOOLEAN) {
		lua_pop(L, 1);
		luaL_error(L, "'%s' must be a boolean", key);
	}
	const bool value = lua_toboolean(L, -1) != 0;
	lua_pop(L, 1);
	return value;
}

void RejectField(lua_State *L, int index, const char *key, const char *type_name) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (!lua_isnil(L, -1)) {
		lua_pop(L, 1);
		luaL_error(L, "'%s' is not allowed for %s", key, type_name);
	}
	lua_pop(L, 1);
}

std::string ReadObjectTypeName(lua_State *L, int index) {
	if (lua_type(L, index) == LUA_TSTRING) {
		return lua_tostring(L, index);
	}
	if (auto *handle = static_cast<ObjectTypeHandle *>(luaL_testudata(L, index, kObjectTypeMetatable))) {
		return handle->name;
	}
	luaL_error(L, "object slot value must be an object handle or name");
	return {};
}

template <typename Handle>
void PushHandle(lua_State *L, const char *metatable, const std::string &name) {
	void *memory = lua_newuserdatauv(L, sizeof(Handle), 0);
	new (memory) Handle{name};
	luaL_setmetatable(L, metatable);
}

int ObjectTypeGc(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	handle->~ObjectTypeHandle();
	return 0;
}

int ModeGc(lua_State *L) {
	auto *handle = static_cast<ModeHandle *>(luaL_checkudata(L, 1, kModeMetatable));
	handle->~ModeHandle();
	return 0;
}

int HandleIndex(lua_State *L) {
	if (lua_type(L, 2) == LUA_TSTRING && std::strcmp(lua_tostring(L, 2), "name") == 0) {
		if (auto *object = static_cast<ObjectTypeHandle *>(luaL_testudata(L, 1, kObjectTypeMetatable))) {
			lua_pushlstring(L, object->name.data(), object->name.size());
			return 1;
		}
		if (auto *mode = static_cast<ModeHandle *>(luaL_testudata(L, 1, kModeMetatable))) {
			lua_pushlstring(L, mode->name.data(), mode->name.size());
			return 1;
		}
	}
	lua_pushnil(L);
	return 1;
}

void ReadProperty(lua_State *L, int index, PropertySchema *property) {
	if (!lua_istable(L, index)) {
		luaL_error(L, "property '%s' must be a table", property->name.c_str());
	}
	CheckAllowedKeys(
		L,
		index,
		{"type", "min", "max", "max_text", "required", "opaque"},
		"property"
	);
	const std::string type = GetString(L, index, "type", true);
	if (!ParseEntityStateFieldType(type, &property->type)) {
		luaL_error(L, "property '%s': unknown type '%s'", property->name.c_str(), type.c_str());
	}
	if (property->type == EntityStateFieldType::Int) {
		const std::int64_t min = GetInteger(L, index, "min", true);
		const std::int64_t max = GetInteger(L, index, "max", true);
		property->min_value = min;
		property->max_value = max;
		RejectField(L, index, "max_text", "int property");
	} else if (property->type == EntityStateFieldType::Text) {
		property->max_text_bytes = static_cast<int>(GetInteger(L, index, "max_text", true));
		RejectField(L, index, "min", "text property");
		RejectField(L, index, "max", "text property");
	} else {
		RejectField(L, index, "min", "bool property");
		RejectField(L, index, "max", "bool property");
		RejectField(L, index, "max_text", "bool property");
	}
	property->required = GetBoolean(L, index, "required", false);
	property->opaque = GetBoolean(L, index, "opaque", false);
}

void ReadSetting(lua_State *L, int index, SettingSchema *setting) {
	if (!lua_istable(L, index)) {
		luaL_error(L, "setting '%s' must be a table", setting->name.c_str());
	}
	CheckAllowedKeys(L, index, {"type", "min", "max", "max_text"}, "setting");
	const std::string type = GetString(L, index, "type", true);
	if (!ParseEntityStateFieldType(type, &setting->type)) {
		luaL_error(L, "setting '%s': unknown type '%s'", setting->name.c_str(), type.c_str());
	}
	if (setting->type == EntityStateFieldType::Int) {
		setting->min_value = GetInteger(L, index, "min", true);
		setting->max_value = GetInteger(L, index, "max", true);
		RejectField(L, index, "max_text", "int setting");
	} else if (setting->type == EntityStateFieldType::Text) {
		setting->max_text_bytes = static_cast<int>(GetInteger(L, index, "max_text", true));
		RejectField(L, index, "min", "text setting");
		RejectField(L, index, "max", "text setting");
	} else {
		RejectField(L, index, "min", "bool setting");
		RejectField(L, index, "max", "bool setting");
		RejectField(L, index, "max_text", "bool setting");
	}
}

int AddObjectType(lua_State *L) {
	SchemaState *state = CheckSchema(L, 1);
	const char *raw_name = luaL_checkstring(L, 2);
	luaL_checktype(L, 3, LUA_TTABLE);
	CheckAllowedKeys(L, 3, {"version", "visible_to", "team", "properties"}, "object");

	ObjectTypeSchema object;
	object.name = raw_name;
	const std::int64_t version = GetInteger(L, 3, "version", false, 1);
	if (version < 1 || version > 65535) {
		luaL_error(L, "object '%s': version must be in 1..65535", object.name.c_str());
	}
	object.version = static_cast<std::uint16_t>(version);
	const std::string visible_to = GetString(L, 3, "visible_to", true);
	if (!ParseObjectVisibility(visible_to, &object.visible_to)) {
		luaL_error(
			L,
			"object '%s': unknown visible_to '%s'",
			object.name.c_str(),
			visible_to.c_str()
		);
	}

	lua_getfield(L, 3, "team");
	if (!lua_isnil(L, -1)) {
		if (!lua_isinteger(L, -1)) {
			lua_pop(L, 1);
			luaL_error(L, "object '%s': team must be an integer", object.name.c_str());
		}
		const std::int64_t team = lua_tointeger(L, -1);
		if (team < 0 || team > 31) {
			lua_pop(L, 1);
			luaL_error(L, "object '%s': team must be in 0..31", object.name.c_str());
		}
		object.team = static_cast<std::uint8_t>(team);
	}
	lua_pop(L, 1);

	lua_getfield(L, 3, "properties");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(L, "object '%s': properties must be a table", object.name.c_str());
		}
		const int properties_index = lua_gettop(L);
		lua_pushnil(L);
		while (lua_next(L, properties_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(L, "object '%s': property names must be strings", object.name.c_str());
			}
			PropertySchema property;
			property.name = lua_tostring(L, -2);
			ReadProperty(L, lua_gettop(L), &property);
			object.properties.push_back(std::move(property));
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	state->schema.object_types.push_back(std::move(object));
	PushHandle<ObjectTypeHandle>(L, kObjectTypeMetatable, raw_name);
	return 1;
}

int AddMultiplayerMode(lua_State *L) {
	SchemaState *state = CheckSchema(L, 1);
	const char *raw_name = luaL_checkstring(L, 2);
	luaL_checktype(L, 3, LUA_TTABLE);
	CheckAllowedKeys(
		L,
		3,
		{"version", "default_access", "object_types", "access", "settings"},
		"multiplayer_mode"
	);

	MultiplayerModeSchema mode;
	mode.name = raw_name;
	const std::int64_t version = GetInteger(L, 3, "version", false, 1);
	if (version < 1 || version > 65535) {
		luaL_error(L, "multiplayer_mode '%s': version must be in 1..65535", mode.name.c_str());
	}
	mode.version = static_cast<std::uint16_t>(version);
	const std::string default_access = GetString(L, 3, "default_access", false, "owner");
	if (!ParseModAccess(default_access, &mode.default_access)) {
		luaL_error(
			L,
			"multiplayer_mode '%s': unknown default_access '%s'",
			mode.name.c_str(),
			default_access.c_str()
		);
	}

	lua_getfield(L, 3, "object_types");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(L, "multiplayer_mode '%s': objects must be a table", mode.name.c_str());
		}
		const int objects_index = lua_gettop(L);
		lua_pushnil(L);
		while (lua_next(L, objects_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(L, "multiplayer_mode '%s': slot names must be strings", mode.name.c_str());
			}
			ObjectTypeSlot slot;
			slot.slot = lua_tostring(L, -2);
			slot.object_type_name = ReadObjectTypeName(L, lua_gettop(L));
			mode.slots.push_back(std::move(slot));
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	lua_getfield(L, 3, "access");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(L, "multiplayer_mode '%s': access must be a table", mode.name.c_str());
		}
		const int access_index = lua_gettop(L);
		lua_pushnil(L);
		while (lua_next(L, access_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING || !lua_istable(L, -1)) {
				lua_pop(L, 2);
				luaL_error(L, "multiplayer_mode '%s': access entries must be tables", mode.name.c_str());
			}
			AccessEntry entry;
			entry.slot = lua_tostring(L, -2);
			const int rule_index = lua_gettop(L);
			CheckAllowedKeys(L, rule_index, {"create", "update", "delete"}, "access");
			const std::string create = GetString(L, rule_index, "create", false, "owner");
			const std::string update = GetString(L, rule_index, "update", false, "owner");
			const std::string remove = GetString(L, rule_index, "delete", false, "owner");
			if (!ParseModAccess(create, &entry.access.create) ||
				!ParseModAccess(update, &entry.access.update) ||
				!ParseModAccess(remove, &entry.access.remove)) {
				lua_pop(L, 2);
				luaL_error(L, "multiplayer_mode '%s': invalid access for slot '%s'",
						   mode.name.c_str(), entry.slot.c_str());
			}
			mode.access.push_back(std::move(entry));
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	lua_getfield(L, 3, "settings");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(L, "multiplayer_mode '%s': settings must be a table", mode.name.c_str());
		}
		const int settings_index = lua_gettop(L);
		lua_pushnil(L);
		while (lua_next(L, settings_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(L, "multiplayer_mode '%s': setting names must be strings", mode.name.c_str());
			}
			SettingSchema setting;
			setting.name = lua_tostring(L, -2);
			ReadSetting(L, lua_gettop(L), &setting);
			mode.settings.push_back(std::move(setting));
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	state->schema.modes.push_back(std::move(mode));
	PushHandle<ModeHandle>(L, kModeMetatable, raw_name);
	return 1;
}

void CreateMetatables(lua_State *L) {
	luaL_newmetatable(L, kSchemaMetatable);
	lua_newtable(L);
	lua_pushcfunction(L, AddObjectType);
	lua_setfield(L, -2, "add_object_type");
	lua_pushcfunction(L, AddMultiplayerMode);
	lua_setfield(L, -2, "add_multiplayer_mode");
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);

	luaL_newmetatable(L, kObjectTypeMetatable);
	lua_pushcfunction(L, ObjectTypeGc);
	lua_setfield(L, -2, "__gc");
	lua_pushcfunction(L, HandleIndex);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);

	luaL_newmetatable(L, kModeMetatable);
	lua_pushcfunction(L, ModeGc);
	lua_setfield(L, -2, "__gc");
	lua_pushcfunction(L, HandleIndex);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);
}

void PushSchema(lua_State *L, SchemaState *state) {
	void *memory = lua_newuserdatauv(L, sizeof(SchemaState *), 0);
	*static_cast<SchemaState **>(memory) = state;
	luaL_setmetatable(L, kSchemaMetatable);
}

void OpenSandbox(lua_State *L) {
	static const luaL_Reg safe_libraries[] = {
		{"_G", luaopen_base},
		{LUA_TABLIBNAME, luaopen_table},
		{LUA_STRLIBNAME, luaopen_string},
		{LUA_MATHLIBNAME, luaopen_math},
		{LUA_UTF8LIBNAME, luaopen_utf8},
		{nullptr, nullptr},
	};
	for (const luaL_Reg *library = safe_libraries; library->name != nullptr; ++library) {
		luaL_requiref(L, library->name, library->func, 1);
		lua_pop(L, 1);
	}
	static const char *const blocked_globals[] = {
		"dofile",
		"loadfile",
		"load",
		"collectgarbage",
		"print",
		"warn",
		"require",
	};
	for (const char *name : blocked_globals) {
		lua_pushnil(L);
		lua_setglobal(L, name);
	}
	lua_getglobal(L, "math");
	if (lua_istable(L, -1)) {
		lua_pushnil(L);
		lua_setfield(L, -2, "random");
		lua_pushnil(L);
		lua_setfield(L, -2, "randomseed");
	}
	lua_pop(L, 1);
}

bool Fail(const std::string &message, std::string *error) {
	if (error != nullptr) {
		*error = message;
	}
	return false;
}

} // namespace

bool RunModSchemaSandbox(
	const std::filesystem::path &main_lua,
	const std::string &mod_name,
	const std::string &mod_version,
	int api,
	const std::vector<std::string> &requires,
	CompiledModSchema *schema,
	std::string *error
) {
	if (schema == nullptr) {
		return Fail("mod_schema: schema output is null", error);
	}
	*schema = CompiledModSchema{};
	if (error != nullptr) {
		error->clear();
	}

	lua_State *L = luaL_newstate();
	if (L == nullptr) {
		return Fail("mod_schema: cannot create Lua state", error);
	}
	OpenSandbox(L);
	CreateMetatables(L);

	SchemaState state;
	state.schema.schema = 2;
	state.schema.name = mod_name;
	state.schema.version = mod_version;
	state.schema.api = api;
	state.schema.requires = requires;

	lua_newtable(L);
	const int mod_index = lua_gettop(L);

	if (luaL_loadfile(L, main_lua.string().c_str()) != LUA_OK) {
		const std::string message = lua_tostring(L, -1);
		lua_close(L);
		return Fail("mod_schema: " + message, error);
	}
	lua_pushvalue(L, mod_index);
	if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
		const std::string message = lua_tostring(L, -1);
		lua_close(L);
		return Fail("mod_schema: " + message, error);
	}
	if (!lua_istable(L, -1)) {
		lua_close(L);
		return Fail("manifest_bad_module: main.lua must return a table", error);
	}
	const int returned_mod = lua_gettop(L);

	lua_getfield(L, returned_mod, "init");
	if (!lua_isnil(L, -1)) {
		if (!lua_isfunction(L, -1)) {
			lua_close(L);
			return Fail("mod:init must be a function", error);
		}
		lua_pushvalue(L, returned_mod);
		PushSchema(L, &state);
		if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
			const std::string message = lua_tostring(L, -1);
			lua_close(L);
			return Fail("mod_schema: " + message, error);
		}
	}
	state.frozen = true;

	NormalizeModSchema(&state.schema);
	ModSchemaDiagnostic diagnostic;
	if (!ValidateModSchema(state.schema, &diagnostic)) {
		lua_close(L);
		return Fail(
			"mod_schema: " + diagnostic.code + ": " + diagnostic.message,
			error
		);
	}

	*schema = std::move(state.schema);
	lua_close(L);
	return true;
}

} // namespace vangers::script
