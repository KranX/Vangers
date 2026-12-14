#include "behavior_host.h"

#include "script_engine.h"
#include "script_host.h"
#include "type_registry.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <new>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

constexpr std::size_t kMaxBehaviors = 64;
constexpr const char *kLiveObjectTypeMetatable = "vangers.mod_behavior.live_object_type";

void PushContext(lua_State *L, const BehaviorContext &context) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(context.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, context.type.data(), context.type.size());
	lua_setfield(L, -2, "type");
	lua_pushlstring(L, context.name.data(), context.name.size());
	lua_setfield(L, -2, "name");
	lua_pushinteger(L, static_cast<lua_Integer>(context.x));
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, static_cast<lua_Integer>(context.y));
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, static_cast<lua_Integer>(context.z));
	lua_setfield(L, -2, "z");
	lua_pushinteger(L, static_cast<lua_Integer>(context.tick));
	lua_setfield(L, -2, "tick");
	lua_pushinteger(L, static_cast<lua_Integer>(context.owner_id));
	lua_setfield(L, -2, "owner_id");
	lua_pushinteger(L, static_cast<lua_Integer>(context.slot));
	lua_setfield(L, -2, "slot");
	lua_pushinteger(L, static_cast<lua_Integer>(context.ammo));
	lua_setfield(L, -2, "ammo");
	lua_pushinteger(L, static_cast<lua_Integer>(context.cooldown));
	lua_setfield(L, -2, "cooldown");
}

int PushErrorTable(lua_State *L, const char *code, const std::string &message) {
	lua_pushboolean(L, 0);
	lua_newtable(L);
	lua_pushstring(L, code);
	lua_setfield(L, -2, "code");
	lua_pushlstring(L, message.data(), message.size());
	lua_setfield(L, -2, "message");
	return 2;
}

int PushNilError(lua_State *L, const char *code, const std::string &message) {
	lua_pushnil(L);
	lua_newtable(L);
	lua_pushstring(L, code);
	lua_setfield(L, -2, "code");
	lua_pushlstring(L, message.data(), message.size());
	lua_setfield(L, -2, "message");
	return 2;
}

std::string CanonicalObjectName(const std::string &mod, const std::string &name) {
	const std::string prefix = mod + ":";
	if (name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0) {
		return mod + ":object/" + name.substr(prefix.size());
	}
	return name;
}

} // namespace

struct LiveBehaviorHost::Impl {
	struct ObjectType {
		std::string name;
		std::string canonical_name;
		std::string module;
		std::uint16_t version = 1;
		std::string model;
		int height = 0;
		double scale = 1.0;
		std::string label;
		int ctx = LUA_NOREF;
		int on_create = LUA_NOREF;
		int on_tick = LUA_NOREF;
		int on_damage = LUA_NOREF;
		int on_destroy = LUA_NOREF;
		bool create_disabled = false;
		bool tick_disabled = false;
		bool damage_disabled = false;
		bool destroy_disabled = false;
		std::vector<PropertySchema> properties;
	};

	struct Mod {
		std::string module;
		std::string name;
		int ctx = LUA_NOREF;
		int stop = LUA_NOREF;
	};

	struct Registration {
		Impl *impl = nullptr;
		const CompiledModSchema *schema = nullptr;
		std::string module;
		int ctx = LUA_NOREF;
		std::unordered_set<std::string> declared;
		bool active = true;
	};

	explicit Impl(ScriptEngine &engine_value, ScriptHost &host_value)
		: engine(engine_value), host(host_value) {}

	ScriptEngine &engine;
	ScriptHost &host;
	std::map<std::string, ObjectType> types;
	std::unordered_map<std::string, std::string> aliases;
	std::vector<Mod> mods;
	std::unordered_map<std::uint32_t, int> properties;
	LiveBehaviorHost::LogCallback log_callback;
	std::vector<std::string> warnings;

	void Log(std::string_view module, std::string_view line) {
		if (log_callback) {
			log_callback(module, line);
			return;
		}
		std::cerr << "[" << module << "] " << line << '\n';
	}

	ObjectType *FindMutable(std::string_view type) {
		const auto direct = types.find(std::string(type));
		if (direct != types.end()) {
			return &direct->second;
		}
		const auto alias = aliases.find(std::string(type));
		if (alias != aliases.end()) {
			const auto found = types.find(alias->second);
			if (found != types.end()) {
				return &found->second;
			}
		}
		return nullptr;
	}

	const ObjectType *Find(std::string_view type) const {
		const auto direct = types.find(std::string(type));
		if (direct != types.end()) {
			return &direct->second;
		}
		const auto alias = aliases.find(std::string(type));
		if (alias != aliases.end()) {
			const auto found = types.find(alias->second);
			if (found != types.end()) {
				return &found->second;
			}
		}
		return nullptr;
	}

	int CreateContext(const CompiledModSchema &schema, const std::string &module) {
		lua_State *L = engine.LuaState();
		lua_newtable(L);
		lua_pushlstring(L, schema.name.data(), schema.name.size());
		lua_setfield(L, -2, "name");
		lua_pushlstring(L, schema.version.data(), schema.version.size());
		lua_setfield(L, -2, "version");
		lua_pushinteger(L, schema.api);
		lua_setfield(L, -2, "api");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, module.data(), module.size());
		lua_pushcclosure(L, LuaLog, 2);
		lua_setfield(L, -2, "log");
		return luaL_ref(L, LUA_REGISTRYINDEX);
	}

	int CreatePropertyTable(const ObjectType &type) {
		lua_State *L = engine.LuaState();
		lua_newtable(L);
		for (const PropertySchema &property : type.properties) {
			switch (property.type) {
			case EntityStateFieldType::Int:
				lua_pushinteger(L, 0);
				break;
			case EntityStateFieldType::Bool:
				lua_pushboolean(L, 0);
				break;
			case EntityStateFieldType::Text:
				lua_pushliteral(L, "");
				break;
			}
			lua_setfield(L, -2, property.name.c_str());
		}
		return luaL_ref(L, LUA_REGISTRYINDEX);
	}

	int PropertyRef(const ObjectType &type, std::uint32_t id) {
		const auto found = properties.find(id);
		if (found != properties.end()) {
			return found->second;
		}
		const int ref = CreatePropertyTable(type);
		properties[id] = ref;
		return ref;
	}

	void ReleaseProperties(std::uint32_t id) {
		const auto found = properties.find(id);
		if (found == properties.end()) {
			return;
		}
		lua_State *L = engine.LuaState();
		if (L != nullptr) {
			luaL_unref(L, LUA_REGISTRYINDEX, found->second);
		}
		properties.erase(found);
	}

	bool CallObject(
		ObjectType &type,
		int ref,
		bool &disabled,
		const BehaviorContext &context,
		const std::function<void(lua_State *)> &push_extra,
		int extra_count,
		std::string *error
	) {
		if (ref == LUA_NOREF || disabled) {
			return true;
		}
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			if (error != nullptr) {
				*error = "script engine is not initialized";
			}
			return false;
		}
		const int base = lua_gettop(L);
		lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
		if (!lua_isfunction(L, -1)) {
			lua_settop(L, base);
			return true;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, type.ctx);
		PushObjectTable(L, &type, context, PropertyRef(type, context.id));
		if (push_extra) {
			push_extra(L);
		}
		std::string call_error;
		if (!engine.CallWithBudget(2 + extra_count, 0, &call_error)) {
			lua_settop(L, base);
			disabled = true;
			if (error != nullptr) {
				*error = call_error.empty() ? "behavior callback failed" : call_error;
			}
			return false;
		}
		lua_settop(L, base);
		return true;
	}

	bool Spawn(const BehaviorContext &context, std::string *error) {
		ObjectType *type = FindMutable(context.type);
		if (type == nullptr) {
			if (error != nullptr) {
				*error = "unknown behavior type: " + context.type;
			}
			return false;
		}
		const bool ok =
			CallObject(*type, type->on_create, type->create_disabled, context, {}, 0, error);
		if (!ok) {
			ReleaseProperties(context.id);
		}
		return ok;
	}

	bool Tick(const BehaviorContext &context, std::string *error) {
		ObjectType *type = FindMutable(context.type);
		if (type == nullptr) {
			if (error != nullptr) {
				*error = "unknown behavior type: " + context.type;
			}
			return false;
		}
		const int dt_ms = context.dt_ms;
		return CallObject(
			*type,
			type->on_tick,
			type->tick_disabled,
			context,
			[dt_ms](lua_State *L) { lua_pushinteger(L, dt_ms); },
			1,
			error
		);
	}

	bool Damage(
		const BehaviorContext &context,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error
	) {
		ObjectType *type = FindMutable(context.type);
		if (type == nullptr) {
			if (error != nullptr) {
				*error = "unknown behavior type: " + context.type;
			}
			return false;
		}
		return CallObject(
			*type,
			type->on_damage,
			type->damage_disabled,
			context,
			[amount, source_actor_id](lua_State *L) {
				lua_pushinteger(L, amount);
				lua_pushinteger(L, static_cast<lua_Integer>(source_actor_id));
			},
			2,
			error
		);
	}

	bool Destroy(const BehaviorContext &context, std::string *error) {
		ObjectType *type = FindMutable(context.type);
		if (type == nullptr) {
			ReleaseProperties(context.id);
			return true;
		}
		const bool ok = CallObject(
			*type,
			type->on_destroy,
			type->destroy_disabled,
			context,
			[](lua_State *L) { lua_pushliteral(L, "despawned"); },
			1,
			error
		);
		ReleaseProperties(context.id);
		return ok;
	}

	bool Stop(std::string *error) {
		(void)error;
		lua_State *L = engine.LuaState();
		for (auto mod = mods.rbegin(); mod != mods.rend(); ++mod) {
			if (mod->stop == LUA_NOREF || L == nullptr) {
				continue;
			}
			const int base = lua_gettop(L);
			if (!host.PushModuleValue(mod->module)) {
				warnings.push_back(
					"mod " + mod->name + ": mod:on_stop failed: module value is unavailable"
				);
				continue;
			}
			lua_rawgeti(L, LUA_REGISTRYINDEX, mod->stop);
			lua_pushvalue(L, -2); // module table as `self`
			lua_rawgeti(L, LUA_REGISTRYINDEX, mod->ctx);
			std::string call_error;
			if (!engine.CallWithBudget(2, 0, &call_error)) {
				warnings.push_back(
					"mod " + mod->name + ": mod:on_stop: " +
					(call_error.empty() ? "unknown error" : call_error)
				);
			}
			lua_settop(L, base);
		}
		if (L != nullptr) {
			for (auto &entry : types) {
				ObjectType &type = entry.second;
				const int refs[] = {
					type.on_create,
					type.on_tick,
					type.on_damage,
					type.on_destroy,
				};
				for (const int ref : refs) {
					if (ref != LUA_NOREF) {
						luaL_unref(L, LUA_REGISTRYINDEX, ref);
					}
				}
			}
			for (const auto &entry : properties) {
				luaL_unref(L, LUA_REGISTRYINDEX, entry.second);
			}
			for (const Mod &mod : mods) {
				if (mod.ctx != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, mod.ctx);
				}
				if (mod.stop != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, mod.stop);
				}
			}
		}
		types.clear();
		aliases.clear();
		properties.clear();
		mods.clear();
		return true;
	}

	static int LuaLog(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t module_length = 0;
		const char *module = lua_tolstring(L, lua_upvalueindex(2), &module_length);
		std::string line;
		const int top = lua_gettop(L);
		for (int index = 1; index <= top; ++index) {
			std::size_t length = 0;
			const char *text = luaL_tolstring(L, index, &length);
			if (index > 1) {
				line += '\t';
			}
			if (text != nullptr) {
				line.append(text, length);
			}
			lua_pop(L, 1);
		}
		if (impl != nullptr && module != nullptr) {
			impl->Log(std::string_view(module, module_length), line);
		}
		return 0;
	}

	static void EnsureMetatables(lua_State *L) {
		luaL_newmetatable(L, kLiveObjectTypeMetatable);
		lua_newtable(L);
		SetFunction(L, -1, "set_model", LuaSetModel);
		SetFunction(L, -1, "set_height", LuaSetHeight);
		SetFunction(L, -1, "set_scale", LuaSetScale);
		SetFunction(L, -1, "set_label", LuaSetLabel);
		SetFunction(L, -1, "on_create", LuaOnCreate);
		SetFunction(L, -1, "on_tick", LuaOnTick);
		SetFunction(L, -1, "on_damage", LuaOnDamage);
		SetFunction(L, -1, "on_destroy", LuaOnDestroy);
		lua_setfield(L, -2, "__index");
		lua_pop(L, 1);
	}

	static void SetFunction(lua_State *L, int index, const char *name, lua_CFunction function) {
		index = lua_absindex(L, index);
		lua_pushcfunction(L, function);
		lua_setfield(L, index, name);
	}

	struct ObjectTypeHandle {
		Impl *impl = nullptr;
		ObjectType *type = nullptr;
	};

	static ObjectTypeHandle *CheckHandle(lua_State *L) {
		return static_cast<ObjectTypeHandle *>(
			luaL_checkudata(L, 1, kLiveObjectTypeMetatable)
		);
	}

	static int LuaSetModel(lua_State *L) {
		ObjectTypeHandle *handle = CheckHandle(L);
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		if (length > 64) {
			return luaL_error(L, "behavior_bad_setter: model must be 0..64 bytes");
		}
		handle->type->model.assign(text, length);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaSetHeight(lua_State *L) {
		ObjectTypeHandle *handle = CheckHandle(L);
		const lua_Integer height = luaL_checkinteger(L, 2);
		if (height < -32768 || height > 32767) {
			return luaL_error(L, "behavior_bad_setter: height must be in -32768..32767");
		}
		handle->type->height = static_cast<int>(height);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaSetScale(lua_State *L) {
		ObjectTypeHandle *handle = CheckHandle(L);
		const lua_Number scale = luaL_checknumber(L, 2);
		if (!std::isfinite(static_cast<double>(scale)) || scale < 0.01 || scale > 100.0) {
			return luaL_error(L, "behavior_bad_setter: scale must be in 0.01..100.0");
		}
		handle->type->scale = static_cast<double>(scale);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaSetLabel(lua_State *L) {
		ObjectTypeHandle *handle = CheckHandle(L);
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		if (length > 64) {
			return luaL_error(L, "behavior_bad_setter: label must be 0..64 bytes");
		}
		handle->type->label.assign(text, length);
		lua_settop(L, 1);
		return 1;
	}

	static int SetCallback(
		lua_State *L,
		int ObjectType::*field,
		const char *name
	) {
		ObjectTypeHandle *handle = CheckHandle(L);
		if (!lua_isfunction(L, 2)) {
			return luaL_error(
				L,
				"behavior_bad_setter: %s callback must be a function",
				name
			);
		}
		if (handle->type->*field != LUA_NOREF) {
			return luaL_error(
				L,
				"behavior_duplicate_callback: object type '%s' already has %s",
				handle->type->name.c_str(),
				name
			);
		}
		lua_pushvalue(L, 2);
		handle->type->*field = luaL_ref(L, LUA_REGISTRYINDEX);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaOnCreate(lua_State *L) {
		return SetCallback(L, &ObjectType::on_create, "on_create");
	}
	static int LuaOnTick(lua_State *L) {
		return SetCallback(L, &ObjectType::on_tick, "on_tick");
	}
	static int LuaOnDamage(lua_State *L) {
		return SetCallback(L, &ObjectType::on_damage, "on_damage");
	}
	static int LuaOnDestroy(lua_State *L) {
		return SetCallback(L, &ObjectType::on_destroy, "on_destroy");
	}

	static int LuaRegisterObjectType(lua_State *L) {
		auto *registration =
			static_cast<Registration *>(lua_touserdata(L, lua_upvalueindex(1)));
		if (registration == nullptr || !registration->active) {
			return luaL_error(
				L,
				"behavior_outside_start: register_object_type is only available in mod:start"
			);
		}
		std::size_t length = 0;
		const char *raw_name = luaL_checklstring(L, 2, &length);
		const std::string name(raw_name, length);
		const auto schema_type = std::find_if(
			registration->schema->object_types.begin(),
			registration->schema->object_types.end(),
			[&](const ObjectTypeSchema &candidate) { return candidate.name == name; }
		);
		if (schema_type == registration->schema->object_types.end()) {
			return luaL_error(
				L,
				"behavior_unknown_object_type: '%s' is not declared by mod:init",
				name.c_str()
			);
		}
		if (!registration->declared.insert(name).second ||
			registration->impl->FindMutable(name) != nullptr) {
			return luaL_error(
				L,
				"behavior_duplicate_registration: object type '%s' is already registered",
				name.c_str()
			);
		}
		const std::string canonical =
			CanonicalObjectName(registration->schema->name, name);
		ObjectType type;
		type.name = name;
		type.canonical_name = canonical;
		type.module = registration->module;
		type.version = schema_type->version;
		type.ctx = registration->ctx;
		type.properties = schema_type->properties;
		auto inserted = registration->impl->types.emplace(canonical, std::move(type));
		registration->impl->aliases[name] = canonical;

		void *memory = lua_newuserdatauv(L, sizeof(ObjectTypeHandle), 0);
		auto *handle = new (memory) ObjectTypeHandle;
		handle->impl = registration->impl;
		handle->type = &inserted.first->second;
		luaL_setmetatable(L, kLiveObjectTypeMetatable);
		return 1;
	}

	static int LuaRegisterMultiplayerMode(lua_State *L) {
		return luaL_error(
			L,
			"behavior_not_available: live multiplayer mode registration is not integrated yet"
		);
	}

	static void PushObjectMethod(
		lua_State *L,
		ObjectType *type,
		std::uint32_t id,
		int property_ref,
		lua_CFunction function,
		const char *name
	) {
		lua_pushlightuserdata(L, type);
		lua_pushlstring(L, type->canonical_name.data(), type->canonical_name.size());
		lua_pushinteger(L, static_cast<lua_Integer>(id));
		lua_pushinteger(L, property_ref);
		lua_pushcclosure(L, function, 4);
		lua_setfield(L, -2, name);
	}

	static void PushObjectTable(
		lua_State *L,
		ObjectType *type,
		const BehaviorContext &context,
		int property_ref
	) {
		lua_newtable(L);
		lua_pushlstring(L, context.type.data(), context.type.size());
		lua_setfield(L, -2, "type");
		lua_pushlstring(L, context.name.data(), context.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, static_cast<lua_Integer>(context.x));
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, static_cast<lua_Integer>(context.y));
		lua_setfield(L, -2, "y");
		lua_pushinteger(L, static_cast<lua_Integer>(context.z));
		lua_setfield(L, -2, "z");
		lua_pushinteger(L, static_cast<lua_Integer>(context.tick));
		lua_setfield(L, -2, "tick");
		PushObjectMethod(L, type, context.id, property_ref, LuaObjectId, "id");
		PushObjectMethod(
			L,
			type,
			context.id,
			property_ref,
			LuaObjectTypeName,
			"object_type"
		);
		PushObjectMethod(
			L,
			type,
			context.id,
			property_ref,
			LuaObjectTypeVersion,
			"type_version"
		);
		PushObjectMethod(L, type, context.id, property_ref, LuaObjectGet, "get");
		PushObjectMethod(L, type, context.id, property_ref, LuaObjectSet, "set");
		PushObjectMethod(
			L,
			type,
			context.id,
			property_ref,
			LuaObjectIsValid,
			"is_valid"
		);
	}

	static int LuaObjectId(lua_State *L) {
		lua_pushinteger(L, lua_tointeger(L, lua_upvalueindex(3)));
		return 1;
	}

	static int LuaObjectTypeName(lua_State *L) {
		auto *type = static_cast<ObjectType *>(lua_touserdata(L, lua_upvalueindex(1)));
		lua_pushlstring(L, type->canonical_name.data(), type->canonical_name.size());
		return 1;
	}

	static int LuaObjectTypeVersion(lua_State *L) {
		auto *type = static_cast<ObjectType *>(lua_touserdata(L, lua_upvalueindex(1)));
		lua_pushinteger(L, type->version);
		return 1;
	}

	static int LuaObjectIsValid(lua_State *L) {
		lua_pushboolean(L, 1);
		return 1;
	}

	static const PropertySchema *FindProperty(
		const ObjectType &type,
		const std::string &name
	) {
		const auto found = std::find_if(
			type.properties.begin(),
			type.properties.end(),
			[&](const PropertySchema &property) { return property.name == name; }
		);
		return found == type.properties.end() ? nullptr : &*found;
	}

	static int LuaObjectGet(lua_State *L) {
		auto *type = static_cast<ObjectType *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *raw_name = luaL_checklstring(L, 2, &length);
		const std::string name(raw_name, length);
		if (FindProperty(*type, name) == nullptr) {
			return PushNilError(
				L,
				"unknown_property",
				"object type '" + type->canonical_name + "' has no property '" + name + "'"
			);
		}
		const int property_ref = static_cast<int>(lua_tointeger(L, lua_upvalueindex(4)));
		lua_rawgeti(L, LUA_REGISTRYINDEX, property_ref);
		lua_getfield(L, -1, name.c_str());
		lua_remove(L, -2);
		return 1;
	}

	static int LuaObjectSet(lua_State *L) {
		auto *type = static_cast<ObjectType *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t name_length = 0;
		const char *raw_name = luaL_checklstring(L, 2, &name_length);
		const std::string name(raw_name, name_length);
		const PropertySchema *property = FindProperty(*type, name);
		if (property == nullptr) {
			return PushErrorTable(
				L,
				"unknown_property",
				"object type '" + type->canonical_name + "' has no property '" + name + "'"
			);
		}
		switch (property->type) {
		case EntityStateFieldType::Int: {
			if (!lua_isinteger(L, 3)) {
				return PushErrorTable(
					L,
					"invalid_argument",
					"property '" + name + "' must be an integer"
				);
			}
			const lua_Integer value = lua_tointeger(L, 3);
			if (value < property->min_value || value > property->max_value) {
				return PushErrorTable(
					L,
					"property_out_of_range",
					"property '" + name + "' is outside " +
						std::to_string(property->min_value) + ".." +
						std::to_string(property->max_value)
				);
			}
			break;
		}
		case EntityStateFieldType::Bool:
			if (!lua_isboolean(L, 3)) {
				return PushErrorTable(
					L,
					"invalid_argument",
					"property '" + name + "' must be a boolean"
				);
			}
			break;
		case EntityStateFieldType::Text: {
			std::size_t text_length = 0;
			if (lua_type(L, 3) != LUA_TSTRING) {
				return PushErrorTable(
					L,
					"invalid_argument",
					"property '" + name + "' must be a string"
				);
			}
			lua_tolstring(L, 3, &text_length);
			if (static_cast<int>(text_length) > property->max_text_bytes) {
				return PushErrorTable(
					L,
					"property_text_too_long",
					"property '" + name + "' exceeds max_text"
				);
			}
			break;
		}
		}
		const int property_ref = static_cast<int>(lua_tointeger(L, lua_upvalueindex(4)));
		lua_rawgeti(L, LUA_REGISTRYINDEX, property_ref);
		lua_pushvalue(L, 3);
		lua_setfield(L, -2, name.c_str());
		lua_pop(L, 1);
		lua_pushboolean(L, 1);
		return 1;
	}

	bool RegisterMod(
		std::string_view module,
		const CompiledModSchema &schema,
		const CompiledModBehavior &behavior,
		std::string *error
	) {
		if (!behavior.has_start) {
			return true;
		}
		if (std::any_of(mods.begin(), mods.end(), [&](const Mod &mod) {
				return mod.module == module;
			})) {
			if (error != nullptr) {
				*error = "behavior_duplicate_registration: module '" + std::string(module) +
						 "' is already registered";
			}
			return false;
		}
		if (!host.RequireModule(module, error)) {
			return false;
		}
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			if (error != nullptr) {
				*error = "script engine is not initialized";
			}
			return false;
		}
		if (!host.PushModuleValue(module)) {
			if (error != nullptr) {
				*error = "mod '" + std::string(module) + "': module value is unavailable";
			}
			return false;
		}
		const int module_index = lua_gettop(L);
		if (!lua_istable(L, module_index)) {
			lua_pop(L, 1);
			if (error != nullptr) {
				*error = "mod '" + std::string(module) + "': main.lua must return a table";
			}
			return false;
		}
		lua_getfield(L, module_index, "start");
		if (!lua_isfunction(L, -1)) {
			lua_pop(L, 2);
			if (error != nullptr) {
				*error = "mod '" + std::string(module) + "': mod:start must be a function";
			}
			return false;
		}
		const int start_index = lua_gettop(L);

		lua_getfield(L, module_index, "on_stop");
		int stop_ref = LUA_NOREF;
		if (!lua_isnil(L, -1)) {
			if (!lua_isfunction(L, -1)) {
				lua_pop(L, 3);
				if (error != nullptr) {
					*error = "mod '" + std::string(module) + "': mod:on_stop must be a function";
				}
				return false;
			}
			stop_ref = luaL_ref(L, LUA_REGISTRYINDEX);
		} else {
			lua_pop(L, 1);
		}

		Mod mod;
		mod.module = std::string(module);
		mod.name = schema.name;
		mod.ctx = CreateContext(schema, mod.module);
		mod.stop = stop_ref;

		EnsureMetatables(L);
		Registration registration;
		registration.impl = this;
		registration.schema = &schema;
		registration.module = mod.module;
		registration.ctx = mod.ctx;

		lua_pushliteral(L, "register_object_type");
		lua_pushlightuserdata(L, &registration);
		lua_pushcclosure(L, LuaRegisterObjectType, 1);
		lua_rawset(L, module_index);
		lua_pushliteral(L, "register_multiplayer_mode");
		lua_pushlightuserdata(L, &registration);
		lua_pushcclosure(L, LuaRegisterMultiplayerMode, 1);
		lua_rawset(L, module_index);

		lua_pushvalue(L, start_index);
		lua_pushvalue(L, module_index);
		lua_rawgeti(L, LUA_REGISTRYINDEX, mod.ctx);
		std::string call_error;
		const bool started = engine.CallWithBudget(2, 0, &call_error);

		registration.active = false;
		lua_pushliteral(L, "register_object_type");
		lua_pushnil(L);
		lua_rawset(L, module_index);
		lua_pushliteral(L, "register_multiplayer_mode");
		lua_pushnil(L);
		lua_rawset(L, module_index);

		if (!started) {
			for (auto type = types.begin(); type != types.end();) {
				if (type->second.module != mod.module) {
					++type;
					continue;
				}
				const int refs[] = {
					type->second.on_create,
					type->second.on_tick,
					type->second.on_damage,
					type->second.on_destroy,
				};
				for (const int ref : refs) {
					if (ref != LUA_NOREF) {
						luaL_unref(L, LUA_REGISTRYINDEX, ref);
					}
				}
				for (auto alias = aliases.begin(); alias != aliases.end();) {
					if (alias->second == type->first) {
						alias = aliases.erase(alias);
					} else {
						++alias;
					}
				}
				type = types.erase(type);
			}
			luaL_unref(L, LUA_REGISTRYINDEX, mod.ctx);
			if (mod.stop != LUA_NOREF) {
				luaL_unref(L, LUA_REGISTRYINDEX, mod.stop);
			}
			lua_settop(L, module_index - 1);
			if (error != nullptr) {
				*error = "mod '" + std::string(module) + "': mod:start: " +
						 (call_error.empty() ? "unknown error" : call_error);
			}
			return false;
		}
		lua_settop(L, module_index - 1);
		mods.push_back(std::move(mod));
		return true;
	}
};

LiveBehaviorHost::LiveBehaviorHost(ScriptEngine &engine, ScriptHost &host)
	: impl_(std::make_unique<Impl>(engine, host)) {}

LiveBehaviorHost::~LiveBehaviorHost() = default;

bool LiveBehaviorHost::RegisterMod(
	std::string_view module,
	const CompiledModSchema &schema,
	const CompiledModBehavior &behavior,
	std::string *error
) {
	return impl_->RegisterMod(module, schema, behavior, error);
}

bool LiveBehaviorHost::Stop(std::string *error) {
	return impl_->Stop(error);
}

bool LiveBehaviorHost::Spawn(const BehaviorContext &context, std::string *error) {
	return impl_->Spawn(context, error);
}

bool LiveBehaviorHost::Tick(const BehaviorContext &context, std::string *error) {
	return impl_->Tick(context, error);
}

bool LiveBehaviorHost::Touch(
	const BehaviorContext &context,
	const BehaviorContext &other,
	std::string *error
) {
	(void)other;
	if (!impl_->Find(context.type)) {
		if (error != nullptr) {
			*error = "unknown behavior type: " + context.type;
		}
		return false;
	}
	return true;
}

bool LiveBehaviorHost::Destroy(const BehaviorContext &context, std::string *error) {
	return impl_->Destroy(context, error);
}

bool LiveBehaviorHost::Damage(
	const BehaviorContext &context,
	int amount,
	std::uint32_t source_actor_id,
	std::string *error
) {
	return impl_->Damage(context, amount, source_actor_id, error);
}

bool LiveBehaviorHost::CallHook(
	std::string_view type,
	std::string_view hook,
	const BehaviorContext &context,
	std::string *error
) {
	if (!impl_->Find(type)) {
		if (error != nullptr) {
			*error = "unknown behavior type: " + std::string(type);
		}
		return false;
	}
	if (hook == "spawn") {
		return impl_->Spawn(context, error);
	}
	if (hook == "tick") {
		return impl_->Tick(context, error);
	}
	if (hook == "destroy") {
		return impl_->Destroy(context, error);
	}
	return true;
}

bool LiveBehaviorHost::Has(std::string_view type) const {
	return impl_->Find(type) != nullptr;
}

std::size_t LiveBehaviorHost::TypeCount() const {
	return impl_->types.size();
}

void LiveBehaviorHost::SetLogCallback(LogCallback callback) {
	impl_->log_callback = std::move(callback);
}

const std::vector<std::string> &LiveBehaviorHost::Warnings() const noexcept {
	return impl_->warnings;
}

BehaviorHost::BehaviorHost(ScriptEngine &engine, ScriptHost &host)
	: engine_(engine), host_(host), live_(engine, host) {}

bool BehaviorHost::Register(
	std::string_view type,
	std::string_view module,
	std::string *error,
	TypeCategory category
) {
	if (type.empty() || type.size() > 96) {
		if (error != nullptr) {
			*error = "behavior type must be 1..96 bytes";
		}
		return false;
	}
	if (!TypeRegistry::ValidateName(type, category, error)) {
		return false;
	}
	if (module.empty() || module.size() > 96) {
		if (error != nullptr) {
			*error = "behavior module must be 1..96 bytes";
		}
		return false;
	}
	if (modules_.size() >= kMaxBehaviors) {
		if (error != nullptr) {
			*error = "behavior registry is full";
		}
		return false;
	}
	if (modules_.find(std::string(type)) != modules_.end()) {
		if (error != nullptr) {
			*error = "behavior already registered: " + std::string(type);
		}
		return false;
	}
	if (!host_.RequireModule(module, error)) {
		return false;
	}
	if (!host_.PushModuleValue(module)) {
		if (error != nullptr) {
			*error = "behavior module did not return a value: " + std::string(module);
		}
		return false;
	}
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		return false;
	}
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "behavior module must return a table: " + std::string(module);
		}
		return false;
	}
	static const char *const hooks[] = {
		"spawn",
		"tick",
		"touch",
		"destroy",
		"device_in",
		"device_out",
		"device_active",
		"device_deactive",
		"device_quant",
		"device_empty",
	};
	for (const char *hook : hooks) {
		lua_getfield(L, -1, hook);
		if (!lua_isnil(L, -1) && !lua_isfunction(L, -1)) {
			lua_pop(L, 2);
			if (error != nullptr) {
				*error = "behavior hook " + std::string(hook) + " must be a function";
			}
			return false;
		}
		lua_pop(L, 1);
	}
	lua_pop(L, 1);
	modules_.emplace(std::string(type), std::string(module));
	return true;
}

std::size_t BehaviorHost::RegisterFromRegistry(const TypeRegistry &registry, std::string *error) {
	if (!registry.IsSealed()) {
		if (error != nullptr) {
			*error = "type registry must be sealed before behavior registration";
		}
		return 0;
	}
	std::size_t registered = 0;
	std::string first_error;
	static const TypeCategory categories[] = {
		TypeCategory::Object,
		TypeCategory::Effect,
		TypeCategory::Sensor,
		TypeCategory::Engine,
		TypeCategory::Bullet,
		TypeCategory::Device,
	};
	for (TypeCategory category : categories) {
		for (const TypeRecord &record : registry.List(category)) {
			if (record.behavior.empty() || Has(record.name)) {
				continue;
			}
			std::string register_error;
			if (Register(record.name, record.behavior, &register_error, record.category)) {
				++registered;
			} else if (first_error.empty()) {
				first_error = register_error;
			}
		}
	}
	if (!first_error.empty() && error != nullptr) {
		*error = first_error;
	}
	return registered;
}

bool BehaviorHost::RegisterModBehavior(
	std::string_view module,
	const CompiledModSchema &schema,
	const CompiledModBehavior &behavior,
	std::string *error
) {
	return live_.RegisterMod(module, schema, behavior, error);
}

bool BehaviorHost::StopMods(std::string *error) {
	return live_.Stop(error);
}

bool BehaviorHost::Spawn(const BehaviorContext &context, std::string *error) {
	if (live_.Has(context.type)) {
		return live_.Spawn(context, error);
	}
	return Call(context.type, "spawn", &context, nullptr, error);
}

bool BehaviorHost::Tick(const BehaviorContext &context, std::string *error) {
	if (live_.Has(context.type)) {
		return live_.Tick(context, error);
	}
	return Call(context.type, "tick", &context, nullptr, error);
}

bool BehaviorHost::Touch(
	const BehaviorContext &context,
	const BehaviorContext &other,
	std::string *error
) {
	if (live_.Has(context.type)) {
		return live_.Touch(context, other, error);
	}
	return Call(context.type, "touch", &context, &other, error);
}

bool BehaviorHost::Destroy(const BehaviorContext &context, std::string *error) {
	if (live_.Has(context.type)) {
		return live_.Destroy(context, error);
	}
	return Call(context.type, "destroy", &context, nullptr, error);
}

bool BehaviorHost::Damage(
	const BehaviorContext &context,
	int amount,
	std::uint32_t source_actor_id,
	std::string *error
) {
	if (live_.Has(context.type)) {
		return live_.Damage(context, amount, source_actor_id, error);
	}
	return true;
}

bool BehaviorHost::CallHook(
	std::string_view type,
	std::string_view hook,
	const BehaviorContext &context,
	std::string *error
) {
	if (live_.Has(type)) {
		return live_.CallHook(type, hook, context, error);
	}
	const std::string hook_name(hook);
	return Call(type, hook_name.c_str(), &context, nullptr, error);
}

bool BehaviorHost::Has(std::string_view type) const {
	return live_.Has(type) || modules_.find(std::string(type)) != modules_.end();
}

std::size_t BehaviorHost::Count() const noexcept {
	return modules_.size() + live_.TypeCount();
}

std::size_t BehaviorHost::LiveTypeCount() const {
	return live_.TypeCount();
}

void BehaviorHost::SetLogCallback(LiveBehaviorHost::LogCallback callback) {
	live_.SetLogCallback(std::move(callback));
}

const std::vector<std::string> &BehaviorHost::Warnings() const noexcept {
	return live_.Warnings();
}

bool BehaviorHost::Call(
	std::string_view type,
	const char *hook,
	const BehaviorContext *context,
	const BehaviorContext *other,
	std::string *error
) {
	const auto found = modules_.find(std::string(type));
	if (found == modules_.end()) {
		if (error != nullptr) {
			*error = "unknown behavior type: " + std::string(type);
		}
		return false;
	}
	if (!host_.PushModuleValue(found->second)) {
		if (error != nullptr) {
			*error = "behavior module value is unavailable: " + found->second;
		}
		return false;
	}
	lua_State *L = engine_.LuaState();
	if (L == nullptr || !lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "behavior module is not a table: " + found->second;
		}
		return false;
	}
	lua_getfield(L, -1, hook);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 2);
		return true;
	}
	if (!lua_isfunction(L, -1)) {
		lua_pop(L, 2);
		if (error != nullptr) {
			*error = "behavior hook " + std::string(hook) + " is not a function";
		}
		return false;
	}
	PushContext(L, *context);
	int arguments = 1;
	if (other != nullptr) {
		PushContext(L, *other);
		arguments = 2;
	}
	std::string call_error;
	if (!engine_.CallWithBudget(arguments, 0, &call_error)) {
		if (error != nullptr) {
			*error = call_error.empty() ? "behavior hook failed" : call_error;
		}
		lua_pop(L, 1); // module table
		return false;
	}
	lua_pop(L, 1); // module table
	return true;
}

} // namespace vangers::script
