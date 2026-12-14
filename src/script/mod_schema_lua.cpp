#include "mod_schema_lua.h"

#include "mod_limits.h"
#include "mod_sandbox.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <algorithm>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>

namespace vangers::script {
namespace {

constexpr const char *kSchemaMetatable = "vangers.mod_schema";
constexpr const char *kObjectTypeMetatable = "vangers.mod_schema.object_type";
constexpr const char *kModeMetatable = "vangers.mod_schema.mode";

struct SourceLocation {
	std::string path;
	int line = 0;
};

struct SchemaState {
	CompiledModSchema schema;
	bool frozen = false;
	std::map<std::string, SourceLocation> object_locations;
	std::map<std::string, SourceLocation> mode_locations;
};

struct ObjectTypeHandle {
	std::string name;
};

struct ModeHandle {
	std::string name;
};

SourceLocation CurrentLocation(lua_State *L) {
	SourceLocation location;
	lua_Debug frame;
	if (lua_getstack(L, 1, &frame) != 0 && lua_getinfo(L, "Sl", &frame) != 0) {
		if (frame.short_src != nullptr) {
			location.path = frame.short_src;
		}
		location.line = frame.currentline;
	}
	return location;
}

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
	const char *context,
	const char *code = nullptr
) {
	index = lua_absindex(L, index);
	lua_pushnil(L);
	while (lua_next(L, index) != 0) {
		if (lua_type(L, -2) != LUA_TSTRING) {
			lua_pop(L, 1);
			if (code != nullptr) {
				luaL_error(L, "%s: %s: keys must be strings", code, context);
			}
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
			if (code != nullptr) {
				luaL_error(L, "%s: %s: unknown key '%s'", code, context, key.c_str());
			}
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
	const std::string &fallback = {},
	const char *code = nullptr
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (required) {
			if (code != nullptr) {
				luaL_error(L, "%s: missing required key '%s'", code, key);
			}
			luaL_error(L, "missing required key '%s'", key);
		}
		return fallback;
	}
	if (lua_type(L, -1) != LUA_TSTRING) {
		lua_pop(L, 1);
		if (code != nullptr) {
			luaL_error(L, "%s: '%s' must be a string", code, key);
		}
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
	std::int64_t fallback = 0,
	const char *code = nullptr
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (required) {
			if (code != nullptr) {
				luaL_error(L, "%s: missing required key '%s'", code, key);
			}
			luaL_error(L, "missing required key '%s'", key);
		}
		return fallback;
	}
	if (!lua_isinteger(L, -1)) {
		lua_pop(L, 1);
		if (code != nullptr) {
			luaL_error(L, "%s: '%s' must be an integer", code, key);
		}
		luaL_error(L, "'%s' must be an integer", key);
	}
	const std::int64_t value = lua_tointeger(L, -1);
	lua_pop(L, 1);
	return value;
}

bool GetBoolean(
	lua_State *L,
	int index,
	const char *key,
	bool fallback = false,
	const char *code = nullptr
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		return fallback;
	}
	if (lua_type(L, -1) != LUA_TBOOLEAN) {
		lua_pop(L, 1);
		if (code != nullptr) {
			luaL_error(L, "%s: '%s' must be a boolean", code, key);
		}
		luaL_error(L, "'%s' must be a boolean", key);
	}
	const bool value = lua_toboolean(L, -1) != 0;
	lua_pop(L, 1);
	return value;
}

void RejectField(
	lua_State *L,
	int index,
	const char *key,
	const char *type_name,
	const char *code = nullptr
) {
	index = lua_absindex(L, index);
	lua_getfield(L, index, key);
	if (!lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (code != nullptr) {
			luaL_error(L, "%s: '%s' is not allowed for %s", code, key, type_name);
		}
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
	luaL_error(
		L,
		"mod_schema_bad_object_type_slot: object type slot value must be an object type handle or name"
	);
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
		luaL_error(
			L,
			"mod_schema_bad_property: property '%s' must be a table",
			property->name.c_str()
		);
	}
	CheckAllowedKeys(
		L,
		index,
		{"type", "min", "max", "max_text", "required", "opaque"},
		"property",
		"mod_schema_bad_property"
	);
	const std::string type =
		GetString(L, index, "type", true, {}, "mod_schema_bad_property");
	if (!ParseObjectPropertyType(type, &property->type)) {
		luaL_error(
			L,
			"mod_schema_bad_property: property '%s': unknown type '%s'",
			property->name.c_str(),
			type.c_str()
		);
	}
	if (property->type == ObjectPropertyType::Int) {
		const std::int64_t min =
			GetInteger(L, index, "min", true, 0, "mod_schema_bad_property");
		const std::int64_t max =
			GetInteger(L, index, "max", true, 0, "mod_schema_bad_property");
		property->min_value = min;
		property->max_value = max;
		RejectField(
			L,
			index,
			"max_text",
			"int property",
			"mod_schema_bad_property"
		);
	} else if (property->type == ObjectPropertyType::Text) {
		property->max_text_bytes = static_cast<int>(
			GetInteger(L, index, "max_text", true, 0, "mod_schema_bad_property")
		);
		RejectField(L, index, "min", "text property", "mod_schema_bad_property");
		RejectField(L, index, "max", "text property", "mod_schema_bad_property");
	} else {
		RejectField(L, index, "min", "bool property", "mod_schema_bad_property");
		RejectField(L, index, "max", "bool property", "mod_schema_bad_property");
		RejectField(L, index, "max_text", "bool property", "mod_schema_bad_property");
	}
	property->required =
		GetBoolean(L, index, "required", false, "mod_schema_bad_property");
	property->opaque = GetBoolean(L, index, "opaque", false, "mod_schema_bad_property");
}

void ReadSetting(lua_State *L, int index, SettingSchema *setting) {
	if (!lua_istable(L, index)) {
		luaL_error(
			L,
			"mod_schema_bad_setting: setting '%s' must be a table",
			setting->name.c_str()
		);
	}
	CheckAllowedKeys(
		L,
		index,
		{"type", "min", "max", "max_text"},
		"setting",
		"mod_schema_bad_setting"
	);
	const std::string type =
		GetString(L, index, "type", true, {}, "mod_schema_bad_setting");
	if (!ParseObjectPropertyType(type, &setting->type)) {
		luaL_error(
			L,
			"mod_schema_bad_setting: setting '%s': unknown type '%s'",
			setting->name.c_str(),
			type.c_str()
		);
	}
	if (setting->type == ObjectPropertyType::Int) {
		setting->min_value =
			GetInteger(L, index, "min", true, 0, "mod_schema_bad_setting");
		setting->max_value =
			GetInteger(L, index, "max", true, 0, "mod_schema_bad_setting");
		RejectField(L, index, "max_text", "int setting", "mod_schema_bad_setting");
	} else if (setting->type == ObjectPropertyType::Text) {
		setting->max_text_bytes = static_cast<int>(
			GetInteger(L, index, "max_text", true, 0, "mod_schema_bad_setting")
		);
		RejectField(L, index, "min", "text setting", "mod_schema_bad_setting");
		RejectField(L, index, "max", "text setting", "mod_schema_bad_setting");
	} else {
		RejectField(L, index, "min", "bool setting", "mod_schema_bad_setting");
		RejectField(L, index, "max", "bool setting", "mod_schema_bad_setting");
		RejectField(L, index, "max_text", "bool setting", "mod_schema_bad_setting");
	}
}

int AddObjectType(lua_State *L) {
	SchemaState *state = CheckSchema(L, 1);
	const SourceLocation location = CurrentLocation(L);
	const char *raw_name = luaL_checkstring(L, 2);
	luaL_checktype(L, 3, LUA_TTABLE);
	CheckAllowedKeys(L, 3, {"version", "visible_to", "team", "properties"}, "object");
	if (state->schema.object_types.size() >= kMaxModObjectTypes) {
		luaL_error(L, "mod_schema_limit_exceeded: too many object types");
	}

	ObjectTypeSchema object;
	object.name = raw_name;
	const std::int64_t version =
		GetInteger(L, 3, "version", false, 1, "mod_schema_bad_version");
	if (version < 1 || version > 65535) {
		luaL_error(
			L,
			"mod_schema_bad_version: object type '%s': version must be in 1..65535",
			object.name.c_str()
		);
	}
	object.version = static_cast<std::uint16_t>(version);
	lua_getfield(L, 3, "visible_to");
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		luaL_error(
			L,
			"mod_schema_missing_visible_to: object type '%s' is missing visible_to",
			object.name.c_str()
		);
	}
	if (lua_type(L, -1) != LUA_TSTRING) {
		lua_pop(L, 1);
		luaL_error(
			L,
			"mod_schema_bad_visible_to: object type '%s': visible_to must be a string",
			object.name.c_str()
		);
	}
	const std::string visible_to = lua_tostring(L, -1);
	lua_pop(L, 1);
	if (!ParseObjectVisibility(visible_to, &object.visible_to)) {
		luaL_error(
			L,
			"mod_schema_bad_visible_to: object type '%s': unknown visible_to '%s'",
			object.name.c_str(),
			visible_to.c_str()
		);
	}

	lua_getfield(L, 3, "team");
	if (!lua_isnil(L, -1)) {
		if (!lua_isinteger(L, -1)) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_team: object type '%s': team must be an integer",
				object.name.c_str()
			);
		}
		const std::int64_t team = lua_tointeger(L, -1);
		if (team < 0 || team > 31) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_team: object type '%s': team must be in 0..31",
				object.name.c_str()
			);
		}
		object.team = static_cast<std::uint8_t>(team);
	}
	lua_pop(L, 1);
	if (object.team.has_value() && object.visible_to != ObjectVisibility::Team) {
		luaL_error(
			L,
			"mod_schema_bad_team: object type '%s': team requires visible_to = 'team'",
			object.name.c_str()
		);
	}

	lua_getfield(L, 3, "properties");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_property: object type '%s': properties must be a table",
				object.name.c_str()
			);
		}
		const int properties_index = lua_gettop(L);
		std::size_t property_count = 0;
		lua_pushnil(L);
		while (lua_next(L, properties_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_bad_property: object type '%s': property names must be strings",
					object.name.c_str()
				);
			}
			if (property_count >= kMaxModProperties) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_limit_exceeded: object type '%s' has too many properties",
					object.name.c_str()
				);
			}
			PropertySchema property;
			property.name = lua_tostring(L, -2);
			ReadProperty(L, lua_gettop(L), &property);
			object.properties.push_back(std::move(property));
			++property_count;
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	state->object_locations.emplace(object.name, location);
	state->schema.object_types.push_back(std::move(object));
	PushHandle<ObjectTypeHandle>(L, kObjectTypeMetatable, raw_name);
	return 1;
}

int AddMultiplayerMode(lua_State *L) {
	SchemaState *state = CheckSchema(L, 1);
	const SourceLocation location = CurrentLocation(L);
	const char *raw_name = luaL_checkstring(L, 2);
	luaL_checktype(L, 3, LUA_TTABLE);
	CheckAllowedKeys(
		L,
		3,
		{"version", "default_access", "object_types", "access", "settings"},
		"multiplayer_mode"
	);
	if (state->schema.modes.size() >= kMaxModModes) {
		luaL_error(L, "mod_schema_limit_exceeded: too many multiplayer modes");
	}

	MultiplayerModeSchema mode;
	mode.name = raw_name;
	const std::int64_t version =
		GetInteger(L, 3, "version", false, 1, "mod_schema_bad_version");
	if (version < 1 || version > 65535) {
		luaL_error(
			L,
			"mod_schema_bad_version: multiplayer mode '%s': version must be in 1..65535",
			mode.name.c_str()
		);
	}
	mode.version = static_cast<std::uint16_t>(version);
	const std::string default_access =
		GetString(L, 3, "default_access", false, "owner", "mod_schema_bad_access");
	if (!ParseModAccess(default_access, &mode.default_access)) {
		luaL_error(
			L,
			"mod_schema_bad_access: multiplayer mode '%s': unknown default_access '%s'",
			mode.name.c_str(),
			default_access.c_str()
		);
	}

	lua_getfield(L, 3, "object_types");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_object_type_slot: multiplayer mode '%s': object_types must be a table",
				mode.name.c_str()
			);
		}
		const int objects_index = lua_gettop(L);
		std::size_t slot_count = 0;
		lua_pushnil(L);
		while (lua_next(L, objects_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_bad_object_type_slot: multiplayer mode '%s': slot names must be strings",
					mode.name.c_str()
				);
			}
			if (slot_count >= kMaxModeSlots) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_limit_exceeded: multiplayer mode '%s' has too many slots",
					mode.name.c_str()
				);
			}
			ObjectTypeSlot slot;
			slot.slot = lua_tostring(L, -2);
			slot.object_type_name = ReadObjectTypeName(L, lua_gettop(L));
			mode.slots.push_back(std::move(slot));
			++slot_count;
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	lua_getfield(L, 3, "access");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_access: multiplayer mode '%s': access must be a table",
				mode.name.c_str()
			);
		}
		const int access_index = lua_gettop(L);
		std::size_t access_count = 0;
		lua_pushnil(L);
		while (lua_next(L, access_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING || !lua_istable(L, -1)) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_bad_access: multiplayer mode '%s': access entries must be tables",
					mode.name.c_str()
				);
			}
			if (access_count >= kMaxModeAccessRules) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_limit_exceeded: multiplayer mode '%s' has too many access rules",
					mode.name.c_str()
				);
			}
			AccessEntry entry;
			entry.slot = lua_tostring(L, -2);
			const int rule_index = lua_gettop(L);
			CheckAllowedKeys(
				L,
				rule_index,
				{"create", "update", "delete"},
				"access",
				"mod_schema_bad_access"
			);
			const std::string create = GetString(
				L,
				rule_index,
				"create",
				false,
				"owner",
				"mod_schema_bad_access"
			);
			const std::string update = GetString(
				L,
				rule_index,
				"update",
				false,
				"owner",
				"mod_schema_bad_access"
			);
			const std::string remove = GetString(
				L,
				rule_index,
				"delete",
				false,
				"owner",
				"mod_schema_bad_access"
			);
			if (!ParseModAccess(create, &entry.access.create) ||
				!ParseModAccess(update, &entry.access.update) ||
				!ParseModAccess(remove, &entry.access.remove)) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_bad_access: multiplayer mode '%s': invalid access for slot '%s'",
					mode.name.c_str(),
					entry.slot.c_str()
				);
			}
			mode.access.push_back(std::move(entry));
			++access_count;
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);
	lua_getfield(L, 3, "settings");
	if (!lua_isnil(L, -1)) {
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			luaL_error(
				L,
				"mod_schema_bad_setting: multiplayer mode '%s': settings must be a table",
				mode.name.c_str()
			);
		}
		const int settings_index = lua_gettop(L);
		std::size_t setting_count = 0;
		lua_pushnil(L);
		while (lua_next(L, settings_index) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				luaL_error(
					L,
					"mod_schema_bad_setting: multiplayer mode '%s': setting names must be strings",
					mode.name.c_str()
				);
			}
			if (setting_count >= kMaxModeSettings) {
				lua_pop(L, 2);
				return luaL_error(
					L,
					"mod_schema_limit_exceeded: multiplayer mode '%s' has too many settings",
					mode.name.c_str()
				);
			}
			SettingSchema setting;
			setting.name = lua_tostring(L, -2);
			ReadSetting(L, lua_gettop(L), &setting);
			mode.settings.push_back(std::move(setting));
			++setting_count;
			lua_pop(L, 1);
		}
	}
	lua_pop(L, 1);

	state->mode_locations.emplace(mode.name, location);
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
	std::string *error,
	bool ext_types_enabled
) {
	if (schema == nullptr) {
		return Fail("mod_schema: schema output is null", error);
	}
	*schema = CompiledModSchema{};
	if (error != nullptr) {
		error->clear();
	}

	ModSandboxState sandbox;
	lua_State *L = NewModSandboxState(&sandbox);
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
	BeginModSandboxPhase(L, &sandbox, kModChunkInstructionBudget);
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
		BeginModSandboxPhase(L, &sandbox, kModInitInstructionBudget);
		if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
			const std::string message = lua_tostring(L, -1);
			lua_close(L);
			return Fail("mod_schema: " + message, error);
		}
	}
	state.frozen = true;
	// Finalizers created by mod:init must not mutate a frozen schema. Run them
	// deterministically before normalization and before the state is copied out.
	BeginModSandboxPhase(L, &sandbox, kModInitInstructionBudget);
	lua_gc(L, LUA_GCCOLLECT, 0);

	NormalizeModSchema(&state.schema);
	ModSchemaDiagnostic diagnostic;
	ModSchemaValidationPolicy policy;
	policy.ext_types_enabled = ext_types_enabled;
	if (!ValidateModSchema(state.schema, &diagnostic, policy)) {
		lua_close(L);
		std::string location = main_lua.generic_string() + ":1";
		const auto object_location = state.object_locations.find(diagnostic.subject);
		if (object_location != state.object_locations.end()) {
			location = object_location->second.path + ":" +
					   std::to_string(object_location->second.line);
		} else {
			const auto mode_location = state.mode_locations.find(diagnostic.subject);
			if (mode_location != state.mode_locations.end()) {
				location = mode_location->second.path + ":" +
						   std::to_string(mode_location->second.line);
			}
		}
		return Fail(location + ": " + diagnostic.code + ": " + diagnostic.message, error);
	}

	*schema = std::move(state.schema);
	lua_close(L);
	return true;
}

} // namespace vangers::script
