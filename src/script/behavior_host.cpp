#include "behavior_host.h"

#include "live_network.h"
#include "mod_diagnostics.h"
#include "mod_limits.h"
#include "script_engine.h"
#include "script_host.h"
#include "type_registry.h"

#include <algorithm>
#include <cmath>
#include <cstring>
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
constexpr const char *kLiveModeMetatable = "vangers.mod_behavior.live_multiplayer_mode";
constexpr const char *kLiveDriverMetatable = "vangers.mod_behavior.live_race";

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

	bool RequiresCapability(const std::vector<std::string> &requires, std::string_view prefix) {
		for (const std::string &capability : requires) {
			if (capability == prefix) {
				return true;
			}
			if (capability.size() > prefix.size() &&
				capability.compare(0, prefix.size(), prefix) == 0 &&
				capability[prefix.size()] == '.') {
				return true;
			}
		}
		return false;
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
		std::string visible_to = "same_world";
		int default_team = -1;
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

	struct Mode {
		std::string name;
		std::string module;
		const MultiplayerModeSchema *schema = nullptr;
		std::string title;
		int ctx = LUA_NOREF;
		int settings = LUA_NOREF;
		int on_start = LUA_NOREF;
		int on_tick = LUA_NOREF;
		int on_finish = LUA_NOREF;
		int on_host_start = LUA_NOREF;
		int driver_on_checkpoint = LUA_NOREF;
		int driver_on_finish = LUA_NOREF;
		std::string driver;
		int pass_radius = 48;
		int spawn_radius = 400;
		int spawn_ring_slots = 8;
		double checkpoint_scale = 1.0;
		std::string checkpoint_model;
		std::string start_message;
		std::string progress_field;
		std::string timer_field;
		std::vector<BehaviorSettingDefault> setting_defaults;
		bool is_host = false;
		bool active = false;
		bool finished = false;
		std::string finish_reason;
	};

	struct NetObject {
		std::uint64_t id = 0;
		std::string type;
		std::uint16_t type_version = 1;
		std::string name;
		std::int64_t x = 0;
		std::int64_t y = 0;
		int radius = 0;
		std::uint16_t world = 0;
		std::uint32_t station_id = 0;
		int team = -1;
		std::string visible_to = "same_world";
		std::uint32_t revision = 1;
		int properties = LUA_NOREF;
		std::string view_model;
		int view_height = 0;
		double view_scale = 1.0;
		std::string view_label;
		bool dirty = false;
		bool deleting = false;
		std::unordered_map<std::string, std::vector<int>> subscriptions;
	};

	enum class CreationState {
		Pending,
		Created,
		Rejected,
		Cancelled,
	};

	struct Creation {
		std::uint32_t id = 0;
		CreationState state = CreationState::Pending;
		NetObject object;
		std::uint32_t client_seq = 0;
		int on_created = LUA_NOREF;
		int on_rejected = LUA_NOREF;
		bool created_delivered = false;
		bool rejected_delivered = false;
		std::string error_code;
		std::string error_message;
	};

	struct Registration {
		Impl *impl = nullptr;
		const CompiledModSchema *schema = nullptr;
		std::string module;
		int ctx = LUA_NOREF;
		std::unordered_set<std::string> declared;
		std::unordered_set<std::string> declared_modes;
		bool active = true;
	};

	explicit Impl(ScriptEngine &engine_value, ScriptHost &host_value)
		: engine(engine_value), host(host_value) {}

	ScriptEngine &engine;
	ScriptHost &host;
	std::map<std::string, ObjectType> types;
	std::map<std::string, ModDiagnostics> diagnostics;
	std::unordered_map<std::string, std::string> aliases;
	std::map<std::string, Mode> modes;
	std::vector<Mod> mods;
	std::unordered_map<std::uint64_t, int> properties;
	std::map<std::uint64_t, NetObject> net_objects;
	std::map<std::uint32_t, Creation> creations;
	std::vector<std::uint32_t> pending_create_ids;
	std::vector<std::uint64_t> pending_deletes;
	std::unordered_map<std::string, std::vector<int>> global_net_events;
	std::vector<int> retired_properties;
	std::uint64_t next_net_id = 1;
	std::uint32_t next_creation_id = 1;
	LiveNetworkSink *network_sink = nullptr;
	LiveBehaviorHost::CompassIntent compass_intent;
	LiveBehaviorHost::SpawnIntent spawn_intent;
	bool context_active = false;
	bool context_host = false;
	int context_world = 0;
	int context_station = 0;
	std::uint64_t context_tick = 0;
	std::int64_t context_now_ms = 0;
	int context_map_x = 0;
	int context_map_y = 0;
	LiveBehaviorHost::LogCallback log_callback;
	LiveBehaviorHost::MessageIntent message_intent;
	std::vector<std::string> warnings;
	bool has_last_net_tick_now = false;
	std::int64_t last_net_tick_now_ms = 0;

	static void PushGlobalVangersField(lua_State *L, const char *name) {
		lua_getglobal(L, "vangers");
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			lua_pushnil(L);
			return;
		}
		lua_getfield(L, -1, name);
		lua_remove(L, -2);
	}

	void PushOptionalGlobal(lua_State *L, int table_index, const char *name, const char *field) {
		PushGlobalVangersField(L, name);
		if (lua_istable(L, -1)) {
			lua_setfield(L, table_index, field);
		} else {
			lua_pop(L, 1);
		}
	}

	void Log(std::string_view module, std::string_view line) {
		if (log_callback) {
			log_callback(module, line);
			return;
		}
		std::cerr << "[mod:" << module << "] " << line << '\n';
	}

	static int LiveReadOnlyNewIndex(lua_State *L) {
		return luaL_error(L, "ctx_read_only: ctx is read-only");
	}

	static int LiveReadOnlyIndex(lua_State *L) {
		if (lua_type(L, 2) != LUA_TSTRING) {
			lua_pushnil(L);
			return 1;
		}
		const char *key = lua_tostring(L, 2);
		lua_getfield(L, lua_upvalueindex(1), key);
		if (lua_istable(L, -1)) {
			PushLiveReadOnlyTable(L, lua_gettop(L));
		}
		return 1;
	}

	static void PushLiveReadOnlyTable(lua_State *L, int index) {
		index = lua_absindex(L, index);
		lua_newtable(L);
		const int proxy = lua_gettop(L);
		lua_newtable(L);
		lua_pushvalue(L, index);
		lua_pushcclosure(L, LiveReadOnlyIndex, 1);
		lua_setfield(L, -2, "__index");
		lua_pushcfunction(L, LiveReadOnlyNewIndex);
		lua_setfield(L, -2, "__newindex");
		lua_pushliteral(L, "ctx");
		lua_setfield(L, -2, "__metatable");
		lua_setmetatable(L, proxy);
		lua_remove(L, index);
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

	Mode *FindModeMutable(std::string_view name) {
		const auto found = modes.find(std::string(name));
		return found == modes.end() ? nullptr : &found->second;
	}

	const Mode *FindMode(std::string_view name) const {
		const auto found = modes.find(std::string(name));
		return found == modes.end() ? nullptr : &found->second;
	}

	int CreateModeContext(
		Mode &mode,
		const std::string &module,
		const CompiledModSchema *schema
	) {
		lua_State *L = engine.LuaState();
		lua_newtable(L);
		const int ctx = lua_gettop(L);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_setfield(L, ctx, "name");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, module.data(), module.size());
		lua_pushcclosure(L, LuaLog, 2);
		lua_setfield(L, ctx, "log");
		PushDiagnosticsTable(L, &diagnostics[module]);
		lua_setfield(L, ctx, "diagnostics");
		PushOptionalGlobal(L, ctx, "events", "events");
		if (schema != nullptr) {
			PushModsTable(L, *schema);
			lua_setfield(L, ctx, "mods");
		}

		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setfield(L, ctx, "settings");
		mode.settings = luaL_ref(L, LUA_REGISTRYINDEX);

		lua_newtable(L);
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_pushcclosure(L, LuaCtxModeSetting, 2);
		lua_setfield(L, -2, "setting");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, module.data(), module.size());
		lua_pushcclosure(L, LuaCtxModeShowMessage, 2);
		lua_setfield(L, -2, "show_message");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_pushcclosure(L, LuaCtxModeFinish, 2);
		lua_setfield(L, -2, "finish");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_pushcclosure(L, LuaCtxModeObjectType, 2);
		lua_setfield(L, -2, "object_type");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_pushcclosure(L, LuaCtxModeContext, 2);
		lua_setfield(L, -2, "context");
		lua_pushlightuserdata(L, this);
		lua_pushlstring(L, mode.name.data(), mode.name.size());
		lua_pushcclosure(L, LuaCtxModeIsHost, 2);
		lua_setfield(L, -2, "is_host");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaCtxModeSetCompass, 1);
		lua_setfield(L, -2, "set_compass");
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, LuaCtxModeSetSpawn, 1);
		lua_setfield(L, -2, "set_spawn");
		lua_setfield(L, ctx, "multiplayer_mode");

		if (schema != nullptr && RequiresCapability(schema->requires, "net")) {
			PushNetNamespace(L, this);
			lua_setfield(L, ctx, "net");
		}
		if (schema != nullptr && RequiresCapability(schema->requires, "world")) {
			PushOptionalGlobal(L, ctx, "world", "world");
		}
		PushLiveReadOnlyTable(L, ctx);
		return luaL_ref(L, LUA_REGISTRYINDEX);
	}

	void ApplyModeSettings(
		std::string_view name,
		const std::vector<LiveNetworkProperty> &settings
	) {
		if (settings.empty()) {
			return;
		}
		Mode *mode = FindModeMutable(name);
		lua_State *L = engine.LuaState();
		if (mode == nullptr || L == nullptr || mode->settings == LUA_NOREF) {
			return;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, mode->settings);
		for (const LiveNetworkProperty &field : settings) {
			switch (field.type) {
			case LiveNetworkPropertyType::Int:
				lua_pushinteger(L, static_cast<lua_Integer>(field.int_value));
				break;
			case LiveNetworkPropertyType::Bool:
				lua_pushboolean(L, field.int_value != 0 ? 1 : 0);
				break;
			case LiveNetworkPropertyType::Text:
				lua_pushlstring(L, field.text_value.data(), field.text_value.size());
				break;
			}
			lua_setfield(L, -2, field.name.c_str());
		}
		lua_pop(L, 1);
	}

	bool CallMode(
		Mode &mode,
		int ref,
		const std::function<void(lua_State *)> &push_extra,
		int extra_count,
		std::uint64_t instruction_budget,
		std::string *error
	) {
		if (ref == LUA_NOREF) {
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
		lua_rawgeti(L, LUA_REGISTRYINDEX, mode.ctx);
		if (push_extra) {
			push_extra(L);
		}
		std::string call_error;
		if (!engine.CallWithBudget(1 + extra_count, 0, instruction_budget, &call_error)) {
			lua_settop(L, base);
			if (error != nullptr) {
				*error = "multiplayer mode callback failed: " + call_error;
			}
			return false;
		}
		lua_settop(L, base);
		return true;
	}

	bool StartMode(std::string_view name, std::string *error) {
		Mode *mode = FindModeMutable(name);
		if (mode == nullptr) {
			if (error != nullptr) {
				*error = "unknown multiplayer mode: " + std::string(name);
			}
			return false;
		}
		if (mode->finished) {
			if (error != nullptr) {
				*error = "multiplayer mode is already finished: " + std::string(name);
			}
			return false;
		}
		mode->active = true;
		return CallMode(
			*mode,
			mode->on_start,
			{},
			0,
			kModeLifecycleInstructionBudget,
			error
		);
	}

	bool TickMode(std::string_view name, int dt_ms, std::string *error) {
		Mode *mode = FindModeMutable(name);
		if (mode == nullptr) {
			if (error != nullptr) {
				*error = "unknown multiplayer mode: " + std::string(name);
			}
			return false;
		}
		if (mode->finished) {
			return true;
		}
		if (!mode->active) {
			if (error != nullptr) {
				*error = "multiplayer mode is not active: " + std::string(name);
			}
			return false;
		}
		return CallMode(
			*mode,
			mode->on_tick,
			[dt_ms](lua_State *L) { lua_pushinteger(L, dt_ms); },
			1,
			kModeTickInstructionBudget,
			error
		);
	}

	bool FinishMode(std::string_view name, std::string_view reason, std::string *error) {
		Mode *mode = FindModeMutable(name);
		if (mode == nullptr) {
			if (error != nullptr) {
				*error = "unknown multiplayer mode: " + std::string(name);
			}
			return false;
		}
		if (mode->finished) {
			if (error != nullptr) {
				*error = "multiplayer mode is already finished: " + std::string(name);
			}
			return false;
		}
		mode->finished = true;
		mode->finish_reason = std::string(reason);
		std::string driver_error;
		const bool driver_ok = CallMode(
			*mode,
			mode->driver_on_finish,
			[&](lua_State *L) {
				lua_pushlstring(L, reason.data(), reason.size());
			},
			1,
			kModeLifecycleInstructionBudget,
			&driver_error
		);
		std::string finish_error;
		const bool finish_ok = CallMode(
			*mode,
			mode->on_finish,
			[&](lua_State *L) {
				lua_pushlstring(L, reason.data(), reason.size());
			},
			1,
			kModeLifecycleInstructionBudget,
			&finish_error
		);
		if (!driver_ok || !finish_ok) {
			if (error != nullptr) {
				*error = !driver_ok ? driver_error : finish_error;
			}
			mode->active = false;
			return false;
		}
		mode->active = false;
		return true;
	}

	bool HostStartMode(std::string_view name, std::string *error) {
		Mode *mode = FindModeMutable(name);
		if (mode == nullptr) {
			if (error != nullptr) {
				*error = "unknown multiplayer mode: " + std::string(name);
			}
			return false;
		}
		return CallMode(
			*mode,
			mode->on_host_start,
			{},
			0,
			kModeLifecycleInstructionBudget,
			error
		);
	}

	void PushModsTable(lua_State *L, const CompiledModSchema &schema) {
		lua_newtable(L);
		for (const std::string &dependency : schema.dependencies) {
			const std::size_t space = dependency.find(' ');
			const std::string name =
				space == std::string::npos ? dependency : dependency.substr(0, space);
			if (name.empty()) {
				continue;
			}
			if (host.PushModuleValue(name)) {
				lua_setfield(L, -2, name.c_str());
			}
		}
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
		PushDiagnosticsTable(L, &diagnostics[module]);
		lua_setfield(L, -2, "diagnostics");
		PushOptionalGlobal(L, lua_gettop(L), "events", "events");
		PushModsTable(L, schema);
		lua_setfield(L, -2, "mods");
		if (RequiresCapability(schema.requires, "net")) {
			PushNetNamespace(L, this);
			lua_setfield(L, -2, "net");
		}
		if (RequiresCapability(schema.requires, "world")) {
			PushOptionalGlobal(L, lua_gettop(L), "world", "world");
		}
		PushLiveReadOnlyTable(L, lua_gettop(L));
		return luaL_ref(L, LUA_REGISTRYINDEX);
	}

	int CreatePropertyTable(const ObjectType &type) {
		lua_State *L = engine.LuaState();
		lua_newtable(L);
		for (const PropertySchema &property : type.properties) {
			switch (property.type) {
			case ObjectPropertyType::Int:
				lua_pushinteger(L, 0);
				break;
			case ObjectPropertyType::Bool:
				lua_pushboolean(L, 0);
				break;
			case ObjectPropertyType::Text:
				lua_pushliteral(L, "");
				break;
			}
			lua_setfield(L, -2, property.name.c_str());
		}
		return luaL_ref(L, LUA_REGISTRYINDEX);
	}

	int PropertyRef(const ObjectType &type, std::uint64_t id) {
		const auto found = properties.find(id);
		if (found != properties.end()) {
			return found->second;
		}
		const int ref = CreatePropertyTable(type);
		properties[id] = ref;
		return ref;
	}

	void ReleaseProperties(std::uint64_t id) {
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

	void ReleaseRef(int ref) {
		lua_State *L = engine.LuaState();
		if (L != nullptr && ref != LUA_NOREF) {
			luaL_unref(L, LUA_REGISTRYINDEX, ref);
		}
	}

	void ReleaseSubscriptions(std::unordered_map<std::string, std::vector<int>> &subscriptions) {
		for (auto &entry : subscriptions) {
			for (const int ref : entry.second) {
				ReleaseRef(ref);
			}
		}
		subscriptions.clear();
	}

	Creation *FindCreation(std::uint32_t id) {
		const auto found = creations.find(id);
		return found == creations.end() ? nullptr : &found->second;
	}

	Creation *FindCreationForObject(std::uint64_t object_id) {
		for (auto &entry : creations) {
			if (entry.second.state == CreationState::Created &&
				entry.second.object.id == object_id) {
				return &entry.second;
			}
		}
		return nullptr;
	}

	bool EraseNetObject(std::uint64_t id) {
		const auto found = net_objects.find(id);
		if (found == net_objects.end()) {
			return false;
		}
		ReleaseSubscriptions(found->second.subscriptions);
		if (found->second.properties != LUA_NOREF) {
			retired_properties.push_back(found->second.properties);
		}
		net_objects.erase(found);
		return true;
	}

	bool CallEventRef(
		int ref,
		const std::function<void(lua_State *)> &push_args,
		int argument_count,
		std::string *error
	) {
		lua_State *L = engine.LuaState();
		if (L == nullptr || ref == LUA_NOREF) {
			return true;
		}
		const int base = lua_gettop(L);
		lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
		push_args(L);
		std::string call_error;
		if (!engine.CallWithBudget(
				argument_count,
				0,
				kModObjectCallbackInstructionBudget,
				&call_error
			)) {
			lua_settop(L, base);
			if (error != nullptr) {
				*error = call_error.empty() ? "net event callback failed" : call_error;
			}
			return false;
		}
		lua_settop(L, base);
		return true;
	}

	bool EmitGlobalNet(
		const char *event,
		const std::function<void(lua_State *)> &push_args,
		int argument_count
	) {
		const auto found = global_net_events.find(event);
		if (found == global_net_events.end()) {
			return true;
		}
		std::string first_error;
		for (const int ref : found->second) {
			std::string error;
			if (!CallEventRef(ref, push_args, argument_count, &error) && first_error.empty()) {
				first_error = std::move(error);
			}
		}
		if (!first_error.empty()) {
			warnings.push_back(first_error);
		}
		return first_error.empty();
	}

	bool EmitObjectNet(
		NetObject &object,
		const char *event,
		const std::function<void(lua_State *)> &push_args,
		int argument_count
	) {
		const auto found = object.subscriptions.find(event);
		if (found == object.subscriptions.end()) {
			return true;
		}
		std::string first_error;
		for (const int ref : found->second) {
			std::string error;
			if (!CallEventRef(ref, push_args, argument_count, &error) && first_error.empty()) {
				first_error = std::move(error);
			}
		}
		if (!first_error.empty()) {
			warnings.push_back(first_error);
		}
		return first_error.empty();
	}

	std::uint32_t AllocateCreationId() {
		const std::uint32_t id = next_creation_id++;
		if (next_creation_id == 0) {
			next_creation_id = 1;
		}
		return id;
	}

	std::uint64_t AllocateNetId() {
		const std::uint64_t id = next_net_id++;
		if (next_net_id == 0) {
			next_net_id = 1;
		}
		return id;
	}

	NetObject *FindNetObject(std::uint64_t id) {
		const auto found = net_objects.find(id);
		return found == net_objects.end() ? nullptr : &found->second;
	}

	bool ModuleAtObjectLimit(const std::string &module) const {
		std::size_t count = 0;
		for (const auto &entry : net_objects) {
			if (entry.second.deleting) {
				continue;
			}
			const ObjectType *type = Find(entry.second.type);
			if (type != nullptr && type->module == module) {
				if (++count >= kMaxRuntimeObjectsPerMod) {
					return true;
				}
			}
		}
		for (const auto &entry : creations) {
			if (entry.second.state != CreationState::Pending) {
				continue;
			}
			const ObjectType *type = Find(entry.second.object.type);
			if (type != nullptr && type->module == module) {
				if (++count >= kMaxRuntimeObjectsPerMod) {
					return true;
				}
			}
		}
		return false;
	}

	bool QueueDeleteNetObject(std::uint64_t id, std::string *error) {
		NetObject *object = FindNetObject(id);
		if (object == nullptr) {
			if (error != nullptr) {
				*error = "object_not_found";
			}
			return false;
		}
		if (object->deleting) {
			return true;
		}
		if (network_sink == nullptr) {
			const auto push_object = [this, id](lua_State *L) {
				NetObject *current = FindNetObject(id);
				if (current != nullptr) {
					PushNetObject(L, this, *current);
				} else {
					lua_pushnil(L);
				}
			};
			EmitObjectNet(
				*object,
				"removed",
				[](lua_State *L) { lua_pushliteral(L, "deleted"); },
				1
			);
			InvokeNetDestroy(id, "deleted");
			EmitGlobalNet(
				"removed",
				[&](lua_State *L) {
					push_object(L);
					lua_pushliteral(L, "deleted");
				},
				2
			);
			EraseNetObject(id);
			return true;
		}
		if (std::find(pending_deletes.begin(), pending_deletes.end(), id) ==
			pending_deletes.end() &&
			pending_deletes.size() >= kMaxRuntimeDeleteQueue) {
			if (error != nullptr) {
				*error = "queue_full: too many queued network deletes";
			}
			return false;
		}
		object->deleting = true;
		if (std::find(pending_deletes.begin(), pending_deletes.end(), id) ==
			pending_deletes.end()) {
			pending_deletes.push_back(id);
		}
		return true;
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
		PushObjectTable(L, this, &type, context, PropertyRef(type, context.id));
		if (push_extra) {
			push_extra(L);
		}
		std::string call_error;
		if (!engine.CallWithBudget(
				2 + extra_count,
				0,
				kModObjectCallbackInstructionBudget,
				&call_error
			)) {
			lua_settop(L, base);
			disabled = true;
			++diagnostics[type.module].callbacks_disabled;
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
			if (!engine.CallWithBudget(2, 0, kModeLifecycleInstructionBudget, &call_error)) {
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
			for (const auto &entry : net_objects) {
				if (entry.second.properties != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, entry.second.properties);
				}
				for (const auto &subscription : entry.second.subscriptions) {
					for (const int ref : subscription.second) {
						luaL_unref(L, LUA_REGISTRYINDEX, ref);
					}
				}
			}
			for (const auto &entry : creations) {
				if (entry.second.object.properties != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, entry.second.object.properties);
				}
				if (entry.second.on_created != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, entry.second.on_created);
				}
				if (entry.second.on_rejected != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, entry.second.on_rejected);
				}
			}
			for (const auto &subscription : global_net_events) {
				for (const int ref : subscription.second) {
					luaL_unref(L, LUA_REGISTRYINDEX, ref);
				}
			}
			for (const int ref : retired_properties) {
				luaL_unref(L, LUA_REGISTRYINDEX, ref);
			}
			for (auto &entry : modes) {
				ReleaseMode(entry.second);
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
		diagnostics.clear();
		aliases.clear();
		properties.clear();
		net_objects.clear();
		creations.clear();
		pending_create_ids.clear();
		pending_deletes.clear();
		global_net_events.clear();
		retired_properties.clear();
		modes.clear();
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
		if (line.size() > kMaxRuntimeLogBytes) {
			line.resize(kMaxRuntimeLogBytes);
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
		lua_pushcclosure(L, LuaObjectTypeIndex, 1);
		lua_setfield(L, -2, "__index");
		lua_pop(L, 1);

		luaL_newmetatable(L, kLiveModeMetatable);
		lua_newtable(L);
		SetFunction(L, -1, "set_title", LuaModeSetTitle);
		SetFunction(L, -1, "set_setting_default", LuaModeSetSettingDefault);
		SetFunction(L, -1, "on_start", LuaModeOnStart);
		SetFunction(L, -1, "on_tick", LuaModeOnTick);
		SetFunction(L, -1, "on_finish", LuaModeOnFinish);
		SetFunction(L, -1, "on_host_start", LuaModeOnHostStart);
		SetFunction(L, -1, "finish", LuaModeFinishMethod);
		SetFunction(L, -1, "use_checkpoint_race", LuaUseCheckpointRace);
		SetFunction(L, -1, "use_timed_race", LuaUseTimedRace);
		lua_setfield(L, -2, "__index");
		lua_pop(L, 1);

		luaL_newmetatable(L, kLiveDriverMetatable);
		lua_newtable(L);
		SetFunction(L, -1, "set_pass_radius", LuaDriverSetPassRadius);
		SetFunction(L, -1, "set_spawn_radius", LuaDriverSetSpawnRadius);
		SetFunction(L, -1, "set_spawn_ring_slots", LuaDriverSetSpawnRingSlots);
		SetFunction(L, -1, "set_progress_field", LuaDriverSetProgressField);
		SetFunction(L, -1, "set_timer_field", LuaDriverSetTimerField);
		SetFunction(L, -1, "set_checkpoint_model", LuaDriverSetModel);
		SetFunction(L, -1, "set_checkpoint_scale", LuaDriverSetScale);
		SetFunction(L, -1, "set_start_message", LuaDriverSetMessage);
		SetFunction(L, -1, "on_checkpoint", LuaDriverOnCheckpoint);
		SetFunction(L, -1, "on_finish", LuaDriverOnFinish);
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

	static int LuaObjectTypeIndex(lua_State *L) {
		if (lua_type(L, 2) == LUA_TSTRING) {
			const char *key = lua_tostring(L, 2);
			if (key != nullptr && std::strcmp(key, "name") == 0) {
				auto *handle = static_cast<ObjectTypeHandle *>(
					luaL_testudata(L, 1, kLiveObjectTypeMetatable)
				);
				if (handle == nullptr || handle->type == nullptr) {
					lua_pushnil(L);
				} else {
					lua_pushlstring(
						L,
						handle->type->name.data(),
						handle->type->name.size()
					);
				}
				return 1;
			}
		}
		lua_pushvalue(L, lua_upvalueindex(1));
		lua_pushvalue(L, 2);
		lua_gettable(L, -2);
		lua_remove(L, -2);
		return 1;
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
		type.visible_to = ObjectVisibilityName(schema_type->visible_to);
		type.default_team =
			schema_type->team.has_value() ? static_cast<int>(*schema_type->team) : -1;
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
		auto *registration =
			static_cast<Registration *>(lua_touserdata(L, lua_upvalueindex(1)));
		if (registration == nullptr || !registration->active) {
			return luaL_error(
				L,
				"behavior_outside_start: register_multiplayer_mode is only available in mod:start"
			);
		}
		std::size_t length = 0;
		const char *raw_name = luaL_checklstring(L, 2, &length);
		const std::string name(raw_name, length);
		const auto schema_mode = std::find_if(
			registration->schema->modes.begin(),
			registration->schema->modes.end(),
			[&](const MultiplayerModeSchema &candidate) { return candidate.name == name; }
		);
		if (schema_mode == registration->schema->modes.end()) {
			return luaL_error(
				L,
				"behavior_unknown_multiplayer_mode: '%s' is not declared by mod:init",
				name.c_str()
			);
		}
		if (!registration->declared_modes.insert(name).second ||
			registration->impl->FindModeMutable(name) != nullptr) {
			return luaL_error(
				L,
				"behavior_duplicate_registration: multiplayer mode '%s' is already registered",
				name.c_str()
			);
		}
		Mode mode;
		mode.name = name;
		mode.module = registration->module;
		mode.schema = &*schema_mode;
		mode.ctx = registration->impl->CreateModeContext(
			mode,
			registration->module,
			registration->schema
		);
		auto inserted = registration->impl->modes.emplace(name, std::move(mode));

		void *memory = lua_newuserdatauv(L, sizeof(ModeHandle), 0);
		auto *handle = new (memory) ModeHandle;
		handle->impl = registration->impl;
		handle->mode = &inserted.first->second;
		luaL_setmetatable(L, kLiveModeMetatable);
		return 1;
	}

	struct ModeHandle {
		Impl *impl = nullptr;
		Mode *mode = nullptr;
	};

	struct LiveDriverHandle {
		Impl *impl = nullptr;
		Mode *mode = nullptr;
	};

	static ModeHandle *CheckModeHandle(lua_State *L) {
		return static_cast<ModeHandle *>(luaL_checkudata(L, 1, kLiveModeMetatable));
	}

	static LiveDriverHandle *CheckLiveDriver(lua_State *L) {
		return static_cast<LiveDriverHandle *>(luaL_checkudata(L, 1, kLiveDriverMetatable));
	}

	static int LuaModeSetTitle(lua_State *L) {
		ModeHandle *handle = CheckModeHandle(L);
		std::size_t length = 0;
		const char *title = luaL_checklstring(L, 2, &length);
		if (length < 1 || length > 64) {
			return luaL_error(L, "behavior_bad_setter: title must be 1..64 bytes");
		}
		handle->mode->title.assign(title, length);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaModeSetSettingDefault(lua_State *L) {
		ModeHandle *handle = CheckModeHandle(L);
		std::size_t name_length = 0;
		const char *raw_name = luaL_checklstring(L, 2, &name_length);
		const std::string name(raw_name, name_length);
		const auto setting = std::find_if(
			handle->mode->schema->settings.begin(),
			handle->mode->schema->settings.end(),
			[&](const SettingSchema &candidate) { return candidate.name == name; }
		);
		if (setting == handle->mode->schema->settings.end()) {
			return luaL_error(
				L,
				"behavior_unknown_setting: '%s' is not declared by mod:init",
				name.c_str()
			);
		}
		const auto existing = std::find_if(
			handle->mode->setting_defaults.begin(),
			handle->mode->setting_defaults.end(),
			[&](const BehaviorSettingDefault &candidate) { return candidate.name == name; }
		);
		if (existing != handle->mode->setting_defaults.end() && existing->is_set) {
			return luaL_error(
				L,
				"behavior_duplicate_setting_default: '%s' already has a default",
				name.c_str()
			);
		}
		BehaviorSettingDefault value;
		value.name = name;
		value.is_set = true;
		switch (setting->type) {
		case ObjectPropertyType::Int: {
			if (!lua_isinteger(L, 3)) {
				return luaL_error(
					L,
					"behavior_bad_setting_default: '%s' must be an integer",
					name.c_str()
				);
			}
			const lua_Integer number = lua_tointeger(L, 3);
			if (number < setting->min_value || number > setting->max_value) {
				const std::string minimum = std::to_string(setting->min_value);
				const std::string maximum = std::to_string(setting->max_value);
				return luaL_error(
					L,
					"behavior_bad_setting_default: '%s' is outside %s..%s",
					name.c_str(),
					minimum.c_str(),
					maximum.c_str()
				);
			}
			value.int_value = static_cast<std::int64_t>(number);
			break;
		}
		case ObjectPropertyType::Bool:
			if (lua_type(L, 3) != LUA_TBOOLEAN) {
				return luaL_error(
					L,
					"behavior_bad_setting_default: '%s' must be a boolean",
					name.c_str()
				);
			}
			value.int_value = lua_toboolean(L, 3) != 0 ? 1 : 0;
			break;
		case ObjectPropertyType::Text: {
			std::size_t text_length = 0;
			const char *text = luaL_checklstring(L, 3, &text_length);
			if (static_cast<int>(text_length) > setting->max_text_bytes) {
				return luaL_error(
					L,
					"behavior_bad_setting_default: '%s' exceeds max_text",
					name.c_str()
				);
			}
			value.text_value.assign(text, text_length);
			break;
		}
		}
		if (existing != handle->mode->setting_defaults.end()) {
			*existing = value;
		} else {
			handle->mode->setting_defaults.push_back(value);
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, handle->mode->settings);
		lua_pushvalue(L, 3);
		lua_setfield(L, -2, name.c_str());
		lua_pop(L, 1);
		lua_settop(L, 1);
		return 1;
	}

	static int SetModeCallback(
		lua_State *L,
		int Mode::*field,
		const char *name
	) {
		ModeHandle *handle = CheckModeHandle(L);
		if (!lua_isfunction(L, 2)) {
			return luaL_error(L, "behavior_bad_setter: %s callback must be a function", name);
		}
		if (handle->mode->*field != LUA_NOREF) {
			return luaL_error(
				L,
				"behavior_duplicate_callback: multiplayer mode '%s' already has %s",
				handle->mode->name.c_str(),
				name
			);
		}
		lua_pushvalue(L, 2);
		handle->mode->*field = luaL_ref(L, LUA_REGISTRYINDEX);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaModeOnStart(lua_State *L) {
		return SetModeCallback(L, &Mode::on_start, "on_start");
	}
	static int LuaModeOnTick(lua_State *L) {
		return SetModeCallback(L, &Mode::on_tick, "on_tick");
	}
	static int LuaModeOnFinish(lua_State *L) {
		return SetModeCallback(L, &Mode::on_finish, "on_finish");
	}
	static int LuaModeOnHostStart(lua_State *L) {
		return SetModeCallback(L, &Mode::on_host_start, "on_host_start");
	}

	static int LuaModeFinishMethod(lua_State *L) {
		ModeHandle *handle = CheckModeHandle(L);
		std::size_t length = 0;
		const char *reason = luaL_checklstring(L, 2, &length);
		if (length < 1 || length > 64) {
			return luaL_error(L, "behavior_bad_setter: finish reason must be 1..64 bytes");
		}
		std::string error;
		const bool finished = handle->impl->FinishMode(
			handle->mode->name,
			std::string_view(reason, length),
			&error
		);
		lua_pushboolean(L, finished ? 1 : 0);
		return 1;
	}

	static int LuaUseDriver(lua_State *L, const char *driver_name) {
		ModeHandle *handle = CheckModeHandle(L);
		if (!handle->mode->driver.empty() || handle->mode->on_tick != LUA_NOREF) {
			return luaL_error(
				L,
				"behavior_driver_conflict: multiplayer mode '%s' already has a driver or on_tick",
				handle->mode->name.c_str()
			);
		}
		handle->mode->driver = driver_name;
		void *memory = lua_newuserdatauv(L, sizeof(LiveDriverHandle), 0);
		auto *driver = new (memory) LiveDriverHandle;
		driver->impl = handle->impl;
		driver->mode = handle->mode;
		luaL_setmetatable(L, kLiveDriverMetatable);
		return 1;
	}

	static int LuaUseCheckpointRace(lua_State *L) {
		return LuaUseDriver(L, "checkpoint_race");
	}

	static int LuaUseTimedRace(lua_State *L) {
		return LuaUseDriver(L, "timed_race");
	}

	static int LuaDriverSetPassRadius(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		const lua_Integer value = luaL_checkinteger(L, 2);
		if (value < 1 || value > 10000) {
			return luaL_error(L, "behavior_bad_setter: pass radius must be in 1..10000");
		}
		driver->mode->pass_radius = static_cast<int>(value);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetSpawnRadius(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		const lua_Integer value = luaL_checkinteger(L, 2);
		if (value < 0 || value > 10000) {
			return luaL_error(L, "behavior_bad_setter: spawn radius must be in 0..10000");
		}
		driver->mode->spawn_radius = static_cast<int>(value);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetSpawnRingSlots(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		const lua_Integer value = luaL_checkinteger(L, 2);
		if (value < 1 || value > 64) {
			return luaL_error(L, "behavior_bad_setter: spawn ring slots must be in 1..64");
		}
		driver->mode->spawn_ring_slots = static_cast<int>(value);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetField(
		lua_State *L,
		std::string Mode::*field,
		const char *name
	) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		if (length < 1 || length > 64) {
			return luaL_error(L, "behavior_bad_setter: %s must be 1..64 bytes", name);
		}
		driver->mode->*field = std::string(text, length);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetProgressField(lua_State *L) {
		return LuaDriverSetField(L, &Mode::progress_field, "progress field name");
	}

	static int LuaDriverSetTimerField(lua_State *L) {
		return LuaDriverSetField(L, &Mode::timer_field, "timer field name");
	}

	static int LuaDriverSetModel(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		if (length < 1 || length > 64) {
			return luaL_error(L, "behavior_bad_setter: model must be 1..64 bytes");
		}
		driver->mode->checkpoint_model.assign(text, length);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetScale(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		const lua_Number value = luaL_checknumber(L, 2);
		if (!std::isfinite(static_cast<double>(value)) || value < 0.01 || value > 100.0) {
			return luaL_error(L, "behavior_bad_setter: scale must be in 0.01..100.0");
		}
		driver->mode->checkpoint_scale = static_cast<double>(value);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverSetMessage(lua_State *L) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		if (length > 256) {
			return luaL_error(L, "behavior_bad_setter: message must be 0..256 bytes");
		}
		driver->mode->start_message.assign(text, length);
		lua_settop(L, 1);
		return 1;
	}

	static int SetDriverCallback(lua_State *L, int Mode::*field, const char *name) {
		LiveDriverHandle *driver = CheckLiveDriver(L);
		if (!lua_isfunction(L, 2)) {
			return luaL_error(L, "behavior_bad_setter: driver callback must be a function");
		}
		if (driver->mode->*field != LUA_NOREF) {
			return luaL_error(
				L,
				"behavior_duplicate_callback: multiplayer mode '%s' already has %s",
				driver->mode->name.c_str(),
				name
			);
		}
		lua_pushvalue(L, 2);
		driver->mode->*field = luaL_ref(L, LUA_REGISTRYINDEX);
		lua_settop(L, 1);
		return 1;
	}

	static int LuaDriverOnCheckpoint(lua_State *L) {
		return SetDriverCallback(L, &Mode::driver_on_checkpoint, "checkpoint callback");
	}

	static int LuaDriverOnFinish(lua_State *L) {
		return SetDriverCallback(L, &Mode::driver_on_finish, "driver finish callback");
	}

	static int LuaCtxModeSetting(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *raw_name = lua_tolstring(L, lua_upvalueindex(2), &length);
		if (impl == nullptr || raw_name == nullptr) {
			lua_pushnil(L);
			return 1;
		}
		const std::string mode_name(raw_name, length);
		const std::string setting = luaL_checkstring(L, 1);
		Mode *mode = impl->FindModeMutable(mode_name);
		if (mode == nullptr || mode->settings == LUA_NOREF) {
			lua_pushnil(L);
			return 1;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, mode->settings);
		lua_getfield(L, -1, setting.c_str());
		lua_remove(L, -2);
		return 1;
	}

	static int LuaCtxModeShowMessage(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 1, &length);
		if (length == 0 || length > 256) {
			lua_pushboolean(L, 0);
			lua_pushliteral(L, "mode message must be 1..256 bytes");
			return 2;
		}
		if (impl != nullptr && impl->message_intent) {
			impl->message_intent(std::string(text, length));
			lua_pushboolean(L, 1);
			return 1;
		}
		std::size_t module_length = 0;
		const char *module = lua_tolstring(L, lua_upvalueindex(2), &module_length);
		if (impl != nullptr && module != nullptr) {
			impl->Log(
				std::string_view(module, module_length),
				std::string_view(text, length)
			);
		}
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaCtxModeFinish(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *name = lua_tolstring(L, lua_upvalueindex(2), &length);
		std::size_t reason_length = 0;
		const char *reason = luaL_checklstring(L, 1, &reason_length);
		if (impl == nullptr || name == nullptr) {
			lua_pushboolean(L, 0);
			return 1;
		}
		const bool finished = impl->FinishMode(
			std::string_view(name, length),
			std::string_view(reason, reason_length),
			nullptr
		);
		lua_pushboolean(L, finished ? 1 : 0);
		return 1;
	}

	static int LuaCtxModeObjectType(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *raw_name = lua_tolstring(L, lua_upvalueindex(2), &length);
		std::size_t slot_length = 0;
		const char *slot = luaL_checklstring(L, 1, &slot_length);
		if (impl == nullptr || raw_name == nullptr) {
			lua_pushnil(L);
			lua_pushliteral(L, "not_available");
			return 2;
		}
		Mode *mode = impl->FindModeMutable(std::string_view(raw_name, length));
		if (mode == nullptr || mode->schema == nullptr) {
			lua_pushnil(L);
			lua_pushliteral(L, "unknown_mode");
			return 2;
		}
		const std::string slot_name(slot, slot_length);
		const auto binding = std::find_if(
			mode->schema->slots.begin(),
			mode->schema->slots.end(),
			[&](const ObjectTypeSlot &candidate) { return candidate.slot == slot_name; }
		);
		if (binding == mode->schema->slots.end()) {
			lua_pushnil(L);
			lua_pushliteral(L, "unknown_slot");
			return 2;
		}
		ObjectType *type =
			impl->FindMutable(CanonicalObjectName(mode->module, binding->object_type_name));
		if (type == nullptr) {
			lua_pushnil(L);
			lua_pushliteral(L, "unregistered_object_type");
			return 2;
		}
		void *memory = lua_newuserdatauv(L, sizeof(ObjectTypeHandle), 0);
		auto *handle = new (memory) ObjectTypeHandle;
		handle->impl = impl;
		handle->type = type;
		luaL_setmetatable(L, kLiveObjectTypeMetatable);
		return 1;
	}

	static int LuaCtxModeContext(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *raw_name = lua_tolstring(L, lua_upvalueindex(2), &length);
		if (impl == nullptr || raw_name == nullptr) {
			lua_pushnil(L);
			return 1;
		}
		Mode *mode = impl->FindModeMutable(std::string_view(raw_name, length));
		if (mode == nullptr || !mode->active) {
			lua_pushnil(L);
			return 1;
		}
		lua_newtable(L);
		lua_pushlstring(L, mode->name.data(), mode->name.size());
		lua_setfield(L, -2, "multiplayer_mode_name");
		lua_pushinteger(L, mode->schema != nullptr ? mode->schema->version : 1);
		lua_setfield(L, -2, "multiplayer_mode_version");
		lua_pushinteger(L, impl->context_world);
		lua_setfield(L, -2, "world_id");
		lua_pushinteger(L, impl->context_station);
		lua_setfield(L, -2, "station_id");
		lua_pushinteger(L, impl->context_host ? impl->context_station : 0);
		lua_setfield(L, -2, "host_station_id");
		lua_pushinteger(L, static_cast<lua_Integer>(impl->context_tick));
		lua_setfield(L, -2, "tick");
		lua_pushinteger(L, static_cast<lua_Integer>(impl->context_now_ms));
		lua_setfield(L, -2, "time_ms");
		lua_newtable(L);
		lua_pushinteger(L, impl->context_map_x);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, impl->context_map_y);
		lua_setfield(L, -2, "y");
		lua_setfield(L, -2, "map_size");
		lua_newtable(L);
		if (mode->settings != LUA_NOREF) {
			lua_rawgeti(L, LUA_REGISTRYINDEX, mode->settings);
			lua_pushnil(L);
			while (lua_next(L, -2) != 0) {
				lua_pushvalue(L, -2);
				lua_insert(L, -2);
				lua_settable(L, -5);
			}
			lua_pop(L, 1);
		}
		lua_setfield(L, -2, "settings");
		return 1;
	}

	static int LuaCtxModeIsHost(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t length = 0;
		const char *raw_name = lua_tolstring(L, lua_upvalueindex(2), &length);
		if (impl == nullptr || raw_name == nullptr) {
			lua_pushboolean(L, 0);
			return 1;
		}
		Mode *mode = impl->FindModeMutable(std::string_view(raw_name, length));
		lua_pushboolean(
			L,
			mode != nullptr && mode->active && (mode->is_host || impl->context_host) ? 1 : 0
		);
		return 1;
	}

	static int LuaCtxModeSetCompass(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const lua_Integer x = luaL_checkinteger(L, 1);
		const lua_Integer y = luaL_checkinteger(L, 2);
		const lua_Integer world =
			lua_gettop(L) >= 3 ? luaL_checkinteger(L, 3) : impl != nullptr ? impl->context_world : 0;
		if (impl == nullptr || !impl->compass_intent) {
			lua_pushnil(L);
			lua_pushliteral(L, "not_available");
			return 2;
		}
		impl->compass_intent(
			static_cast<int>(x),
			static_cast<int>(y),
			static_cast<int>(world)
		);
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaCtxModeSetSpawn(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const lua_Integer x = luaL_checkinteger(L, 1);
		const lua_Integer y = luaL_checkinteger(L, 2);
		if (impl == nullptr || !impl->spawn_intent) {
			lua_pushnil(L);
			lua_pushliteral(L, "not_available");
			return 2;
		}
		impl->spawn_intent(static_cast<int>(x), static_cast<int>(y));
		lua_pushboolean(L, 1);
		return 1;
	}

	static void PushObjectMethod(
		lua_State *L,
		Impl *impl,
		ObjectType *type,
		std::uint64_t id,
		int property_ref,
		lua_CFunction function,
		const char *name
	) {
		lua_pushlightuserdata(L, type);
		lua_pushlstring(L, type->canonical_name.data(), type->canonical_name.size());
		lua_pushinteger(L, static_cast<lua_Integer>(id));
		lua_pushinteger(L, property_ref);
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, function, 5);
		lua_setfield(L, -2, name);
	}

	static void PushObjectTable(
		lua_State *L,
		Impl *impl,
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
		PushObjectMethod(L, impl, type, context.id, property_ref, LuaObjectId, "id");
		PushObjectMethod(
			L,
			impl,
			type,
			context.id,
			property_ref,
			LuaObjectTypeName,
			"object_type"
		);
		PushObjectMethod(
			L,
			impl,
			type,
			context.id,
			property_ref,
			LuaObjectTypeVersion,
			"type_version"
		);
		PushObjectMethod(L, impl, type, context.id, property_ref, LuaObjectGet, "get");
		PushObjectMethod(L, impl, type, context.id, property_ref, LuaObjectSet, "set");
		PushObjectMethod(
			L,
			impl,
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
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(5)));
		const auto id = static_cast<std::uint64_t>(lua_tointeger(L, lua_upvalueindex(3)));
		if (impl != nullptr && id != 0) {
			lua_pushboolean(L, impl->FindNetObject(id) != nullptr ? 1 : 0);
			return 1;
		}
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaNetStatus(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		LiveNetworkSink *sink = impl != nullptr ? impl->network_sink : nullptr;
		const int station = sink != nullptr ? sink->LocalStation() : -1;
		const int world = sink != nullptr ? sink->LocalWorld() : 0;
		bool is_host = impl != nullptr && impl->context_host;
		if (impl != nullptr) {
			for (const auto &entry : impl->modes) {
				if (entry.second.active && entry.second.is_host) {
					is_host = true;
					break;
				}
			}
		}
		lua_newtable(L);
		lua_pushboolean(L, sink != nullptr ? 1 : 0);
		lua_setfield(L, -2, "connected");
		lua_pushboolean(L, is_host ? 1 : 0);
		lua_setfield(L, -2, "is_host");
		lua_pushinteger(L, station);
		lua_setfield(L, -2, "station_id");
		lua_pushinteger(L, world);
		lua_setfield(L, -2, "world_id");
		lua_pushinteger(L, is_host ? station : 0);
		lua_setfield(L, -2, "host_station_id");
		lua_newtable(L);
		lua_pushinteger(L, sink != nullptr ? sink->MapSizeX() : 0);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, sink != nullptr ? sink->MapSizeY() : 0);
		lua_setfield(L, -2, "y");
		lua_setfield(L, -2, "map_size");
		return 1;
	}

	static bool ReadNetInteger(
		lua_State *L,
		int options,
		const char *key,
		std::int64_t minimum,
		std::int64_t maximum,
		std::int64_t *value,
		std::string *error
	) {
		lua_getfield(L, options, key);
		if (lua_isnil(L, -1)) {
			lua_pop(L, 1);
			return true;
		}
		if (!lua_isinteger(L, -1)) {
			lua_pop(L, 1);
			*error = std::string(key) + " must be an integer";
			return false;
		}
		const lua_Integer number = lua_tointeger(L, -1);
		lua_pop(L, 1);
		if (number < minimum || number > maximum) {
			*error = std::string(key) + " is outside " + std::to_string(minimum) + ".." +
					 std::to_string(maximum);
			return false;
		}
		*value = static_cast<std::int64_t>(number);
		return true;
	}

	static bool ValidatePropertyValue(
		lua_State *L,
		int index,
		const PropertySchema &property,
		std::string *error
	) {
		switch (property.type) {
		case ObjectPropertyType::Int: {
			if (!lua_isinteger(L, index)) {
				*error = "property '" + property.name + "' must be an integer";
				return false;
			}
			const lua_Integer value = lua_tointeger(L, index);
			if (value < property.min_value || value > property.max_value) {
				*error = "property '" + property.name + "' is outside " +
						 std::to_string(property.min_value) + ".." +
						 std::to_string(property.max_value);
				return false;
			}
			return true;
		}
		case ObjectPropertyType::Bool:
			if (!lua_isboolean(L, index)) {
				*error = "property '" + property.name + "' must be a boolean";
				return false;
			}
			return true;
		case ObjectPropertyType::Text: {
			if (lua_type(L, index) != LUA_TSTRING) {
				*error = "property '" + property.name + "' must be a string";
				return false;
			}
			std::size_t length = 0;
			lua_tolstring(L, index, &length);
			if (static_cast<int>(length) > property.max_text_bytes) {
				*error = "property '" + property.name + "' exceeds max_text";
				return false;
			}
			return true;
		}
		}
		return false;
	}

	static bool ReadNetProperties(
		lua_State *L,
		int options,
		const ObjectType &type,
		int table,
		std::string *error
	) {
		if (options == 0) {
			return true;
		}
		lua_getfield(L, options, "properties");
		if (lua_isnil(L, -1)) {
			lua_pop(L, 1);
			return true;
		}
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			*error = "properties must be a table";
			return false;
		}
		lua_pushnil(L);
		while (lua_next(L, -2) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				*error = "property names must be strings";
				return false;
			}
			const std::string name = lua_tostring(L, -2);
			const PropertySchema *property = FindProperty(type, name);
			if (property == nullptr) {
				lua_pop(L, 2);
				*error = "unknown property '" + name + "'";
				return false;
			}
			if (!ValidatePropertyValue(L, -1, *property, error)) {
				lua_pop(L, 2);
				return false;
			}
			lua_pushvalue(L, -2);
			lua_pushvalue(L, -2);
			lua_settable(L, table);
			lua_pop(L, 1);
		}
		lua_pop(L, 1);
		return true;
	}

	static bool ReadNetView(
		lua_State *L,
		int options,
		NetObject *object,
		std::string *error
	) {
		lua_getfield(L, options, "view");
		if (lua_isnil(L, -1)) {
			lua_pop(L, 1);
			return true;
		}
		if (!lua_istable(L, -1)) {
			lua_pop(L, 1);
			*error = "view must be a table";
			return false;
		}
		const int view = lua_gettop(L);
		lua_getfield(L, view, "model");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_pop(L, 2);
				*error = "view.model must be a string";
				return false;
			}
			std::size_t length = 0;
			const char *model = lua_tolstring(L, -1, &length);
			if (length > 64) {
				lua_pop(L, 2);
				*error = "view.model is too long";
				return false;
			}
			object->view_model.assign(model, length);
		}
		lua_pop(L, 1);
		lua_getfield(L, view, "height");
		if (!lua_isnil(L, -1)) {
			if (!lua_isinteger(L, -1)) {
				lua_pop(L, 2);
				*error = "view.height must be an integer";
				return false;
			}
			const lua_Integer height = lua_tointeger(L, -1);
			if (height < -32768 || height > 32767) {
				lua_pop(L, 2);
				*error = "view.height is outside -32768..32767";
				return false;
			}
			object->view_height = static_cast<int>(height);
		}
		lua_pop(L, 1);
		lua_getfield(L, view, "scale");
		if (!lua_isnil(L, -1)) {
			if (!lua_isnumber(L, -1)) {
				lua_pop(L, 2);
				*error = "view.scale must be a number";
				return false;
			}
			const double scale = static_cast<double>(lua_tonumber(L, -1));
			if (!std::isfinite(scale) || scale < 0.01 || scale > 100.0) {
				lua_pop(L, 2);
				*error = "view.scale is outside 0.01..100.0";
				return false;
			}
			object->view_scale = scale;
		}
		lua_pop(L, 1);
		lua_getfield(L, view, "label");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_pop(L, 2);
				*error = "view.label must be a string";
				return false;
			}
			std::size_t length = 0;
			const char *label = lua_tolstring(L, -1, &length);
			if (length > 64) {
				lua_pop(L, 2);
				*error = "view.label is too long";
				return false;
			}
			object->view_label.assign(label, length);
		}
		lua_pop(L, 2);
		return true;
	}

	static const char *CreationStateName(CreationState state) {
		switch (state) {
		case CreationState::Pending:
			return "pending";
		case CreationState::Created:
			return "created";
		case CreationState::Rejected:
			return "rejected";
		case CreationState::Cancelled:
			return "cancelled";
		}
		return "cancelled";
	}

	static int LuaCreationId(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint32_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		Creation *creation = impl != nullptr ? impl->FindCreation(id) : nullptr;
		if (creation != nullptr && creation->state == CreationState::Created) {
			lua_pushinteger(L, static_cast<lua_Integer>(creation->object.id));
		} else {
			lua_pushnil(L);
		}
		return 1;
	}

	static int LuaCreationState(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint32_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		Creation *creation = impl != nullptr ? impl->FindCreation(id) : nullptr;
		lua_pushstring(
			L,
			creation != nullptr ? CreationStateName(creation->state) : "cancelled"
		);
		return 1;
	}

	static int LuaCreationCancel(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint32_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		Creation *creation = impl != nullptr ? impl->FindCreation(id) : nullptr;
		if (creation == nullptr || creation->state != CreationState::Pending) {
			lua_pushboolean(L, 0);
			return 1;
		}
		creation->state = CreationState::Cancelled;
		auto &pending = impl->pending_create_ids;
		pending.erase(std::remove(pending.begin(), pending.end(), id), pending.end());
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaCreationOnCreated(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint32_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		if (impl == nullptr) {
			return luaL_error(L, "net.objects is unavailable");
		}
		if (!lua_isfunction(L, 2)) {
			return luaL_error(L, "on_created expects a function");
		}
		Creation *creation = impl->FindCreation(id);
		if (creation == nullptr) {
			lua_settop(L, 1);
			return 1;
		}
		lua_pushvalue(L, 2);
		creation->on_created = luaL_ref(L, LUA_REGISTRYINDEX);
		// A callback registered after the terminal event runs on the next
		// FlushNetwork pass, not re-entrantly from the registration call.
		lua_settop(L, 1);
		return 1;
	}

	static int LuaCreationOnRejected(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint32_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		if (impl == nullptr) {
			return luaL_error(L, "net.objects is unavailable");
		}
		if (!lua_isfunction(L, 2)) {
			return luaL_error(L, "on_rejected expects a function");
		}
		Creation *creation = impl->FindCreation(id);
		if (creation == nullptr) {
			lua_settop(L, 1);
			return 1;
		}
		lua_pushvalue(L, 2);
		creation->on_rejected = luaL_ref(L, LUA_REGISTRYINDEX);
		lua_settop(L, 1);
		return 1;
	}

	static void PushCreationError(
		lua_State *L,
		const std::string &code,
		const std::string &message
	) {
		lua_newtable(L);
		lua_pushlstring(L, code.data(), code.size());
		lua_setfield(L, -2, "code");
		lua_pushlstring(L, message.data(), message.size());
		lua_setfield(L, -2, "message");
	}

	static void PushNetCreation(lua_State *L, Impl *impl, std::uint32_t id) {
		lua_newtable(L);
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, id);
		lua_pushcclosure(L, LuaCreationId, 2);
		lua_setfield(L, -2, "id");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, id);
		lua_pushcclosure(L, LuaCreationState, 2);
		lua_setfield(L, -2, "state");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, id);
		lua_pushcclosure(L, LuaCreationCancel, 2);
		lua_setfield(L, -2, "cancel");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, id);
		lua_pushcclosure(L, LuaCreationOnCreated, 2);
		lua_setfield(L, -2, "on_created");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, id);
		lua_pushcclosure(L, LuaCreationOnRejected, 2);
		lua_setfield(L, -2, "on_rejected");
	}

	static int LuaSubscriptionCancel(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		std::size_t event_length = 0;
		const char *event = lua_tolstring(L, lua_upvalueindex(2), &event_length);
		const int ref = static_cast<int>(lua_tointeger(L, lua_upvalueindex(3)));
		const auto object_id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(4))
		);
		if (impl != nullptr && event != nullptr) {
			std::vector<int> *subscriptions = nullptr;
			if (object_id == 0) {
				subscriptions = &impl->global_net_events[std::string(event, event_length)];
			} else if (NetObject *object = impl->FindNetObject(object_id)) {
				subscriptions = &object->subscriptions[std::string(event, event_length)];
			}
			if (subscriptions != nullptr) {
				const auto found =
					std::find(subscriptions->begin(), subscriptions->end(), ref);
				if (found != subscriptions->end()) {
					subscriptions->erase(found);
					impl->ReleaseRef(ref);
					lua_pushboolean(L, 1);
					return 1;
				}
			}
		}
		lua_pushboolean(L, 0);
		return 1;
	}

	static void PushSubscription(
		lua_State *L,
		Impl *impl,
		const std::string &event,
		int ref,
		std::uint64_t object_id
	) {
		lua_newtable(L);
		lua_pushlightuserdata(L, impl);
		lua_pushlstring(L, event.data(), event.size());
		lua_pushinteger(L, ref);
		lua_pushinteger(L, static_cast<lua_Integer>(object_id));
		lua_pushcclosure(L, LuaSubscriptionCancel, 4);
		lua_setfield(L, -2, "cancel");
	}

	static int LuaNetObjectIsValid(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		lua_pushboolean(L, impl != nullptr && impl->FindNetObject(id) != nullptr ? 1 : 0);
		return 1;
	}

	static int LuaNetObjectDelete(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		std::string error;
		if (impl == nullptr || !impl->QueueDeleteNetObject(id, &error)) {
			return PushErrorTable(
				L,
				"object_not_found",
				error.empty() ? "unknown object id" : error
			);
		}
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaNetObjectRevision(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		lua_pushinteger(L, object != nullptr ? object->revision : 0);
		return 1;
	}

	static int LuaNetObjectProperties(lua_State *L) {
		const int ref = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
		lua_newtable(L);
		if (ref == LUA_NOREF) {
			return 1;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
		lua_pushnil(L);
		while (lua_next(L, -2) != 0) {
			lua_pushvalue(L, -2);
			lua_insert(L, -2);
			lua_settable(L, -5);
		}
		lua_pop(L, 1);
		return 1;
	}

	static int LuaNetObjectField(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		const int field = static_cast<int>(lua_tointeger(L, lua_upvalueindex(3)));
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		switch (field) {
		case 0:
			lua_pushinteger(L, object != nullptr ? object->type_version : 0);
			break;
		case 1:
			lua_pushinteger(L, object != nullptr ? object->world : 0);
			break;
		case 2:
			lua_pushinteger(L, object != nullptr ? object->station_id : 0);
			break;
		case 3:
			lua_pushinteger(L, object != nullptr ? object->x : 0);
			break;
		case 4:
			lua_pushinteger(L, object != nullptr ? object->y : 0);
			break;
		case 5:
			lua_pushinteger(L, object != nullptr ? object->radius : 0);
			break;
		case 6:
			lua_pushlstring(
				L,
				object != nullptr ? object->visible_to.data() : "same_world",
				object != nullptr ? object->visible_to.size() : 10
			);
			break;
		case 7:
			if (object != nullptr && object->team >= 0) {
				lua_pushinteger(L, object->team);
			} else {
				lua_pushnil(L);
			}
			break;
		default:
			lua_pushnil(L);
			break;
		}
		return 1;
	}

	static void PushNetObjectField(
		lua_State *L,
		Impl *impl,
		std::uint64_t id,
		int field,
		const char *name
	) {
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(id));
		lua_pushinteger(L, field);
		lua_pushcclosure(L, LuaNetObjectField, 3);
		lua_setfield(L, -2, name);
	}

	static int LuaNetObjectView(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		lua_newtable(L);
		if (object == nullptr) {
			return 1;
		}
		lua_pushlstring(L, object->view_model.data(), object->view_model.size());
		lua_setfield(L, -2, "model");
		lua_pushinteger(L, object->view_height);
		lua_setfield(L, -2, "height");
		lua_pushnumber(L, object->view_scale);
		lua_setfield(L, -2, "scale");
		lua_pushlstring(L, object->view_label.data(), object->view_label.size());
		lua_setfield(L, -2, "label");
		return 1;
	}

	static int LuaNetObjectSetVisibleTo(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		const char *visible_to = luaL_checkstring(L, 2);
		ObjectVisibility visibility = ObjectVisibility::SameWorld;
		if (!ParseObjectVisibility(visible_to, &visibility)) {
			return PushErrorTable(L, "invalid_argument", "unknown visible_to value");
		}
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		if (object == nullptr) {
			return PushErrorTable(L, "object_not_found", "unknown object id");
		}
		object->visible_to = visible_to;
		if (!lua_isnoneornil(L, 3)) {
			object->team = static_cast<int>(luaL_checkinteger(L, 3));
			if (object->team < 0 || object->team > 31) {
				return PushErrorTable(L, "invalid_argument", "team must be 0..31");
			}
		} else if (visibility != ObjectVisibility::Team) {
			object->team = -1;
		}
		object->dirty = true;
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaNetObjectSetView(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		if (object == nullptr) {
			return PushErrorTable(L, "object_not_found", "unknown object id");
		}
		if (!lua_istable(L, 2)) {
			return PushErrorTable(L, "invalid_argument", "view must be a table");
		}
		lua_getfield(L, 2, "model");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.model must be a string");
			}
			std::size_t length = 0;
			const char *model = lua_tolstring(L, -1, &length);
			if (length > 64) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.model is too long");
			}
			object->view_model.assign(model, length);
		}
		lua_pop(L, 1);
		lua_getfield(L, 2, "height");
		if (!lua_isnil(L, -1)) {
			if (!lua_isinteger(L, -1)) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.height must be an integer");
			}
			object->view_height = static_cast<int>(lua_tointeger(L, -1));
		}
		lua_pop(L, 1);
		lua_getfield(L, 2, "scale");
		if (!lua_isnil(L, -1)) {
			if (!lua_isnumber(L, -1)) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.scale must be a number");
			}
			const double scale = static_cast<double>(lua_tonumber(L, -1));
			if (!std::isfinite(scale) || scale < 0.01 || scale > 100.0) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.scale is outside 0.01..100.0");
			}
			object->view_scale = scale;
		}
		lua_pop(L, 1);
		lua_getfield(L, 2, "label");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.label must be a string");
			}
			std::size_t length = 0;
			const char *label = lua_tolstring(L, -1, &length);
			if (length > 64) {
				lua_pop(L, 1);
				return PushErrorTable(L, "invalid_argument", "view.label is too long");
			}
			object->view_label.assign(label, length);
		}
		lua_pop(L, 1);
		object->dirty = true;
		lua_pushboolean(L, 1);
		return 1;
	}

	static int LuaNetObjectCanChange(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		lua_pushboolean(L, object != nullptr && !object->deleting ? 1 : 0);
		return 1;
	}

	static int LuaNetObjectOn(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		const char *event = luaL_checkstring(L, 2);
		if (strcmp(event, "updated") != 0 && strcmp(event, "removed") != 0 &&
			strcmp(event, "rejected") != 0) {
			return luaL_error(
				L,
				"invalid_argument: unknown object event '%s'",
				event
			);
		}
		luaL_checktype(L, 3, LUA_TFUNCTION);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		if (object == nullptr) {
			return luaL_error(L, "object_not_found: unknown object id");
		}
		lua_pushvalue(L, 3);
		const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
		object->subscriptions[event].push_back(ref);
		PushSubscription(L, impl, event, ref, id);
		return 1;
	}

	static int LuaNetObjectsOn(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const char *event = luaL_checkstring(L, 1);
		if (strcmp(event, "created") != 0 && strcmp(event, "updated") != 0 &&
			strcmp(event, "removed") != 0 && strcmp(event, "rejected") != 0) {
			return luaL_error(
				L,
				"invalid_argument: unknown object event '%s'",
				event
			);
		}
		luaL_checktype(L, 2, LUA_TFUNCTION);
		if (impl == nullptr) {
			return luaL_error(L, "net.objects is unavailable");
		}
		lua_pushvalue(L, 2);
		const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
		impl->global_net_events[event].push_back(ref);
		PushSubscription(L, impl, event, ref, 0);
		return 1;
	}

	static void PushNetObject(lua_State *L, Impl *impl, NetObject &object) {
		ObjectType *type = impl->FindMutable(object.type);
		if (type == nullptr) {
			lua_pushnil(L);
			return;
		}
		BehaviorContext context;
		context.id = object.id;
		context.type = object.type;
		context.name = object.name;
		context.x = object.x;
		context.y = object.y;
		PushObjectTable(L, impl, type, context, object.properties);
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectDelete, 2);
		lua_setfield(L, -2, "delete");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectRevision, 2);
		lua_setfield(L, -2, "revision");
		lua_pushinteger(L, object.properties);
		lua_pushcclosure(L, LuaNetObjectProperties, 1);
		lua_setfield(L, -2, "properties");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectSetVisibleTo, 2);
		lua_setfield(L, -2, "set_visible_to");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectIsValid, 2);
		lua_setfield(L, -2, "is_valid");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectSetView, 2);
		lua_setfield(L, -2, "set_view");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectView, 2);
		lua_setfield(L, -2, "view");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectOn, 2);
		lua_setfield(L, -2, "on");
		PushNetObjectField(L, impl, object.id, 0, "type_version");
		PushNetObjectField(L, impl, object.id, 1, "world_id");
		PushNetObjectField(L, impl, object.id, 2, "station_id");
		PushNetObjectField(L, impl, object.id, 3, "x");
		PushNetObjectField(L, impl, object.id, 4, "y");
		PushNetObjectField(L, impl, object.id, 5, "radius");
		PushNetObjectField(L, impl, object.id, 6, "visible_to");
		PushNetObjectField(L, impl, object.id, 7, "team");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectCanChange, 2);
		lua_setfield(L, -2, "can_update");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectCanChange, 2);
		lua_setfield(L, -2, "can_delete");
		lua_pushlightuserdata(L, impl);
		lua_pushinteger(L, static_cast<lua_Integer>(object.id));
		lua_pushcclosure(L, LuaNetObjectSetPosition, 2);
		lua_setfield(L, -2, "set_position");
	}

	static int LuaNetObjectSetPosition(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const auto id = static_cast<std::uint64_t>(
			lua_tointeger(L, lua_upvalueindex(2))
		);
		NetObject *object = impl != nullptr ? impl->FindNetObject(id) : nullptr;
		if (object == nullptr) {
			return PushErrorTable(L, "object_not_found", "unknown object id");
		}
		const lua_Integer x = luaL_checkinteger(L, 2);
		const lua_Integer y = luaL_checkinteger(L, 3);
		if (x < -1000000 || x > 1000000 || y < -1000000 || y > 1000000) {
			return PushErrorTable(L, "invalid_argument", "position is out of range");
		}
		object->x = static_cast<std::int64_t>(x);
		object->y = static_cast<std::int64_t>(y);
		object->dirty = true;
		lua_pushboolean(L, 1);
		return 1;
	}

	bool CallNetObjectCallback(
		NetObject &object,
		int ref,
		bool &disabled,
		const std::function<void(lua_State *)> &push_extra,
		int extra_count,
		std::string *error
	) {
		if (ref == LUA_NOREF || disabled) {
			return true;
		}
		ObjectType *type = FindMutable(object.type);
		lua_State *L = engine.LuaState();
		if (type == nullptr || L == nullptr) {
			return true;
		}
		const int base = lua_gettop(L);
		lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
		if (!lua_isfunction(L, -1)) {
			lua_settop(L, base);
			return true;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, type->ctx);
		PushNetObject(L, this, object);
		if (push_extra) {
			push_extra(L);
		}
		std::string call_error;
		if (!engine.CallWithBudget(
				2 + extra_count,
				0,
				kModObjectCallbackInstructionBudget,
				&call_error
			)) {
			lua_settop(L, base);
			disabled = true;
			++diagnostics[type->module].callbacks_disabled;
			if (error != nullptr) {
				*error = call_error.empty() ? "behavior callback failed" : call_error;
			}
			return false;
		}
		lua_settop(L, base);
		return true;
	}

	void InvokeNetCreate(std::uint64_t id) {
		NetObject *object = FindNetObject(id);
		if (object == nullptr) {
			return;
		}
		ObjectType *type = FindMutable(object->type);
		if (type == nullptr) {
			return;
		}
		std::string error;
		if (!CallNetObjectCallback(
				*object,
				type->on_create,
				type->create_disabled,
				{},
				0,
				&error
			) &&
			!error.empty()) {
			warnings.push_back(error);
		}
	}

	void InvokeNetDestroy(std::uint64_t id, const char *reason) {
		NetObject *object = FindNetObject(id);
		if (object == nullptr) {
			return;
		}
		ObjectType *type = FindMutable(object->type);
		if (type == nullptr) {
			return;
		}
		const char *value = reason != nullptr ? reason : "deleted";
		std::string error;
		if (!CallNetObjectCallback(
				*object,
				type->on_destroy,
				type->destroy_disabled,
				[value](lua_State *L) { lua_pushstring(L, value); },
				1,
				&error
			) &&
			!error.empty()) {
			warnings.push_back(error);
		}
	}

	bool TickNetworkObjects(std::string *error) {
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			return true;
		}
		int dt_ms = 16;
		if (has_last_net_tick_now && context_now_ms > last_net_tick_now_ms &&
			context_now_ms - last_net_tick_now_ms <= 1000) {
			dt_ms = static_cast<int>(context_now_ms - last_net_tick_now_ms);
		}
		has_last_net_tick_now = true;
		last_net_tick_now_ms = context_now_ms;
		std::vector<std::uint64_t> ids;
		ids.reserve(net_objects.size());
		for (const auto &entry : net_objects) {
			if (!entry.second.deleting) {
				ids.push_back(entry.first);
			}
		}
		bool ok = true;
		std::string first_error;
		for (const std::uint64_t id : ids) {
			NetObject *object = FindNetObject(id);
			if (object == nullptr) {
				continue;
			}
			ObjectType *type = FindMutable(object->type);
			if (type == nullptr || type->on_tick == LUA_NOREF || type->tick_disabled) {
				continue;
			}
			if (context_active && context_world >= 0 && object->world != context_world) {
				continue;
			}
			std::string callback_error;
			if (!CallNetObjectCallback(
					*object,
					type->on_tick,
					type->tick_disabled,
					[dt_ms](lua_State *state) {
						lua_pushinteger(state, static_cast<lua_Integer>(dt_ms));
					},
					1,
					&callback_error
				)) {
				ok = false;
				if (first_error.empty()) {
					first_error = callback_error;
				}
			}
		}
		if (!ok && error != nullptr) {
			*error = first_error;
		}
		return ok;
	}

	static int LuaNetCreate(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		if (impl == nullptr) {
			return PushNilError(L, "not_connected", "net.objects is unavailable");
		}
		ObjectType *type = nullptr;
		if (auto *handle = static_cast<ObjectTypeHandle *>(
				luaL_testudata(L, 1, kLiveObjectTypeMetatable)
			)) {
			type = handle->type;
		} else {
			std::size_t length = 0;
			const char *raw_name = luaL_checklstring(L, 1, &length);
			type = impl->FindMutable(std::string_view(raw_name, length));
		}
		if (type == nullptr) {
			return PushNilError(L, "unknown_object_type", "object type is not declared");
		}
		if (impl->ModuleAtObjectLimit(type->module)) {
			return PushNilError(
				L,
				"limit_exceeded",
				"too many active objects for mod"
			);
		}
		int options = 0;
		if (!lua_isnoneornil(L, 2)) {
			luaL_checktype(L, 2, LUA_TTABLE);
			options = 2;
		}
		NetObject object;
		object.type = type->canonical_name;
		object.type_version = type->version;
		object.name = type->canonical_name;
		object.visible_to = type->visible_to;
		object.team = type->default_team;
		object.view_model = type->model;
		object.view_height = type->height;
		object.view_scale = type->scale;
		object.view_label = type->label;
		std::string error;
		if (options != 0) {
			lua_getfield(L, options, "name");
			if (!lua_isnil(L, -1)) {
				if (lua_type(L, -1) != LUA_TSTRING) {
					lua_pop(L, 1);
					return PushNilError(L, "invalid_argument", "name must be a string");
				}
				object.name = lua_tostring(L, -1);
			}
			lua_pop(L, 1);
			std::int64_t radius = 0;
			std::int64_t world = 0;
			std::int64_t team = 0;
			if (!ReadNetInteger(L, options, "x", -1000000, 1000000, &object.x, &error) ||
				!ReadNetInteger(L, options, "y", -1000000, 1000000, &object.y, &error) ||
				!ReadNetInteger(L, options, "radius", 0, 32767, &radius, &error) ||
				!ReadNetInteger(L, options, "world_id", 0, 65535, &world, &error)) {
				return PushNilError(L, "invalid_argument", error);
			}
			object.radius = static_cast<int>(radius);
			object.world = static_cast<std::uint16_t>(world);
			lua_getfield(L, options, "visible_to");
			if (!lua_isnil(L, -1)) {
				const char *visible_to = luaL_checkstring(L, -1);
				ObjectVisibility visibility = ObjectVisibility::SameWorld;
				if (!ParseObjectVisibility(visible_to, &visibility)) {
					lua_pop(L, 1);
					return PushNilError(
						L,
						"invalid_argument",
						"visible_to must be same_world, owner, team or everyone"
					);
				}
				object.visible_to = visible_to;
			}
			lua_pop(L, 1);
			lua_getfield(L, options, "team");
			if (!lua_isnil(L, -1)) {
				if (!lua_isinteger(L, -1)) {
					lua_pop(L, 1);
					return PushNilError(L, "invalid_argument", "team must be an integer");
				}
				team = lua_tointeger(L, -1);
				if (team < 0 || team > 31) {
					lua_pop(L, 1);
					return PushNilError(L, "invalid_argument", "team must be 0..31");
				}
				object.team = static_cast<int>(team);
			}
			lua_pop(L, 1);
			if (!ReadNetView(L, options, &object, &error)) {
				return PushNilError(L, "invalid_argument", error);
			}
		}

		lua_newtable(L);
		const int property_table = lua_gettop(L);
		for (const PropertySchema &property : type->properties) {
			switch (property.type) {
			case ObjectPropertyType::Int:
				lua_pushinteger(L, 0);
				break;
			case ObjectPropertyType::Bool:
				lua_pushboolean(L, 0);
				break;
			case ObjectPropertyType::Text:
				lua_pushliteral(L, "");
				break;
			}
			lua_setfield(L, property_table, property.name.c_str());
		}
		if (!ReadNetProperties(L, options, *type, property_table, &error)) {
			lua_pop(L, 1);
			return PushNilError(L, "invalid_argument", error);
		}
		object.properties = luaL_ref(L, LUA_REGISTRYINDEX);
		const std::uint32_t creation_id = impl->AllocateCreationId();
		Creation creation;
		creation.id = creation_id;
		creation.object = object;
		if (impl->network_sink == nullptr) {
			object.id = impl->AllocateNetId();
			creation.state = CreationState::Created;
			creation.object = object;
			impl->net_objects[object.id] = object;
			impl->creations[creation_id] = creation;
			impl->InvokeNetCreate(object.id);
			PushNetCreation(L, impl, creation_id);
			return 1;
		}
		if (impl->pending_create_ids.size() >= kMaxRuntimeCreateQueue) {
			luaL_unref(L, LUA_REGISTRYINDEX, object.properties);
			return PushNilError(L, "queue_full", "too many queued network creates");
		}
		creation.state = CreationState::Pending;
		impl->creations[creation_id] = creation;
		impl->pending_create_ids.push_back(creation_id);
		PushNetCreation(L, impl, creation_id);
		return 1;
	}

	static int LuaNetGet(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const lua_Integer id = luaL_checkinteger(L, 1);
		if (impl == nullptr || id <= 0) {
			lua_pushnil(L);
			return 1;
		}
		NetObject *object = impl->FindNetObject(static_cast<std::uint64_t>(id));
		if (object == nullptr) {
			lua_pushnil(L);
			return 1;
		}
		PushNetObject(L, impl, *object);
		return 1;
	}

	static int LuaNetFind(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		struct FilterProperty {
			std::string name;
			int type = 0;
			std::int64_t int_value = 0;
			bool bool_value = false;
			std::string text_value;
		};
		std::string type_filter;
		int limit = 64;
		bool has_world = false;
		std::int64_t world = 0;
		bool has_station = false;
		std::int64_t station = 0;
		bool has_visible = false;
		std::string visible;
		bool has_team = false;
		std::int64_t team = 0;
		bool has_near = false;
		std::int64_t near_x = 0;
		std::int64_t near_y = 0;
		std::int64_t near_radius = 0;
		std::vector<FilterProperty> properties;
		if (!lua_isnoneornil(L, 1)) {
			luaL_checktype(L, 1, LUA_TTABLE);
			lua_pushnil(L);
			while (lua_next(L, 1) != 0) {
				if (lua_type(L, -2) != LUA_TSTRING) {
					lua_pop(L, 2);
					return luaL_error(L, "invalid_filter: keys must be strings");
				}
				const std::string key = lua_tostring(L, -2);
				if (key == "object_type") {
					if (lua_type(L, -1) != LUA_TSTRING) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: object_type must be a string");
					}
					type_filter = lua_tostring(L, -1);
				} else if (key == "limit") {
					if (!lua_isinteger(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: limit must be an integer");
					}
					limit = static_cast<int>(lua_tointeger(L, -1));
				} else if (key == "world_id") {
					if (!lua_isinteger(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: world_id must be an integer");
					}
					world = lua_tointeger(L, -1);
					has_world = true;
				} else if (key == "station_id" || key == "owner") {
					if (!lua_isinteger(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: station_id must be an integer");
					}
					station = lua_tointeger(L, -1);
					has_station = true;
				} else if (key == "visible_to") {
					if (lua_type(L, -1) != LUA_TSTRING) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: visible_to must be a string");
					}
					visible = lua_tostring(L, -1);
					has_visible = true;
				} else if (key == "team") {
					if (!lua_isinteger(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: team must be an integer");
					}
					team = lua_tointeger(L, -1);
					has_team = true;
				} else if (key == "near") {
					if (!lua_istable(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: near must be a table");
					}
					const int near_index = lua_gettop(L);
					lua_getfield(L, near_index, "x");
					if (!lua_isinteger(L, -1)) {
						return luaL_error(L, "invalid_filter: near.x must be an integer");
					}
					near_x = lua_tointeger(L, -1);
					lua_pop(L, 1);
					lua_getfield(L, near_index, "y");
					if (!lua_isinteger(L, -1)) {
						return luaL_error(L, "invalid_filter: near.y must be an integer");
					}
					near_y = lua_tointeger(L, -1);
					lua_pop(L, 1);
					lua_getfield(L, near_index, "radius");
					if (!lua_isinteger(L, -1)) {
						return luaL_error(L, "invalid_filter: near.radius must be an integer");
					}
					near_radius = lua_tointeger(L, -1);
					lua_pop(L, 1);
					if (near_radius < 0) {
						return luaL_error(L, "invalid_filter: near.radius must be non-negative");
					}
					has_near = true;
				} else if (key == "properties") {
					if (!lua_istable(L, -1)) {
						lua_pop(L, 2);
						return luaL_error(L, "invalid_filter: properties must be a table");
					}
					const int props_index = lua_gettop(L);
					lua_pushnil(L);
					while (lua_next(L, props_index) != 0) {
						if (lua_type(L, -2) != LUA_TSTRING) {
							lua_pop(L, 3);
							return luaL_error(L, "invalid_filter: property names must be strings");
						}
						FilterProperty entry;
						entry.name = lua_tostring(L, -2);
						switch (lua_type(L, -1)) {
						case LUA_TBOOLEAN:
							entry.type = 2;
							entry.bool_value = lua_toboolean(L, -1) != 0;
							break;
						case LUA_TNUMBER:
							if (!lua_isinteger(L, -1)) {
								lua_pop(L, 3);
								return luaL_error(
									L,
									"invalid_filter: property filter number must be an integer"
								);
							}
							entry.type = 1;
							entry.int_value = lua_tointeger(L, -1);
							break;
						case LUA_TSTRING: {
							std::size_t length = 0;
							const char *value = lua_tolstring(L, -1, &length);
							entry.type = 3;
							entry.text_value.assign(value, length);
							break;
						}
						default:
							lua_pop(L, 3);
							return luaL_error(
								L,
								"invalid_filter: property filter values must be int, bool or text"
							);
						}
						properties.push_back(std::move(entry));
						lua_pop(L, 1);
					}
					lua_pop(L, 1);
				} else {
					lua_pop(L, 2);
					return luaL_error(L, "invalid_filter: unknown key '%s'", key.c_str());
				}
				lua_pop(L, 1);
			}
		}
		if (!type_filter.empty() && impl != nullptr) {
			if (ObjectType *resolved = impl->FindMutable(type_filter)) {
				type_filter = resolved->canonical_name;
			}
		}
		limit = std::max(0, std::min(limit, static_cast<int>(kMaxRuntimeFindResults)));
		lua_newtable(L);
		if (impl == nullptr) {
			return 1;
		}
		lua_Integer position = 1;
		for (auto &entry : impl->net_objects) {
			if (position > limit) {
				break;
			}
			NetObject &object = entry.second;
			if (!type_filter.empty() && object.type != type_filter) {
				continue;
			}
			if (has_world && object.world != world) {
				continue;
			}
			if (has_station && object.station_id != station) {
				continue;
			}
			if (has_visible && object.visible_to != visible) {
				continue;
			}
			if (has_team && object.team != team) {
				continue;
			}
			if (has_near) {
				const std::int64_t dx = object.x - near_x;
				const std::int64_t dy = object.y - near_y;
				if (dx * dx + dy * dy > near_radius * near_radius) {
					continue;
				}
			}
			bool matches = true;
			if (!properties.empty() && object.properties != LUA_NOREF) {
				lua_rawgeti(L, LUA_REGISTRYINDEX, object.properties);
				const int object_properties = lua_gettop(L);
				for (const FilterProperty &filter : properties) {
					lua_getfield(L, object_properties, filter.name.c_str());
					bool same = false;
					switch (filter.type) {
					case 1:
						same = lua_isinteger(L, -1) &&
							   lua_tointeger(L, -1) == filter.int_value;
						break;
					case 2:
						same = lua_isboolean(L, -1) &&
							(lua_toboolean(L, -1) != 0) == filter.bool_value;
						break;
					case 3: {
						std::size_t length = 0;
						const char *value =
							lua_type(L, -1) == LUA_TSTRING
								? lua_tolstring(L, -1, &length)
								: nullptr;
						same = value != nullptr && length == filter.text_value.size() &&
							   std::memcmp(value, filter.text_value.data(), length) == 0;
						break;
					}
					default:
						break;
					}
					lua_pop(L, 1);
					if (!same) {
						matches = false;
						break;
					}
				}
				lua_pop(L, 1);
			}
			if (!matches) {
				continue;
			}
			PushNetObject(L, impl, object);
			lua_rawseti(L, -2, position++);
		}
		return 1;
	}

	static int LuaNetDelete(lua_State *L) {
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(1)));
		const lua_Integer id = luaL_checkinteger(L, 1);
		if (impl == nullptr || id <= 0) {
			return PushNilError(L, "object_not_found", "unknown object id");
		}
		std::string error;
		if (!impl->QueueDeleteNetObject(static_cast<std::uint64_t>(id), &error)) {
			const bool queue_full = error.rfind("queue_full", 0) == 0;
			return PushNilError(
				L,
				queue_full ? "queue_full" : "object_not_found",
				error.empty() ? "unknown object id" : error
			);
		}
		lua_pushboolean(L, 1);
		return 1;
	}

	static void PushNetNamespace(lua_State *L, Impl *impl) {
		lua_newtable(L);
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetStatus, 1);
		lua_setfield(L, -2, "status");
		lua_newtable(L);
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetCreate, 1);
		lua_setfield(L, -2, "create");
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetGet, 1);
		lua_setfield(L, -2, "get");
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetFind, 1);
		lua_setfield(L, -2, "find");
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetDelete, 1);
		lua_setfield(L, -2, "delete");
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetObjectsOn, 1);
		lua_setfield(L, -2, "on");
		lua_setfield(L, -2, "objects");
		lua_pushlightuserdata(L, impl);
		lua_pushcclosure(L, LuaNetStatus, 1);
		lua_setfield(L, -2, "info");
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
		case ObjectPropertyType::Int: {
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
		case ObjectPropertyType::Bool:
			if (!lua_isboolean(L, 3)) {
				return PushErrorTable(
					L,
					"invalid_argument",
					"property '" + name + "' must be a boolean"
				);
			}
			break;
		case ObjectPropertyType::Text: {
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
		auto *impl = static_cast<Impl *>(lua_touserdata(L, lua_upvalueindex(5)));
		if (impl != nullptr) {
			const auto id = static_cast<std::uint64_t>(
				lua_tointeger(L, lua_upvalueindex(3))
			);
			if (NetObject *object = impl->FindNetObject(id)) {
				object->dirty = true;
			}
		}
		lua_pushboolean(L, 1);
		return 1;
	}

	void AppendNetProperties(
		lua_State *L,
		const NetObject &object,
		std::vector<LiveNetworkProperty> *properties
	) {
		const ObjectType *type = Find(object.type);
		if (type == nullptr) {
			return;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, object.properties);
		for (const PropertySchema &property : type->properties) {
			lua_getfield(L, -1, property.name.c_str());
			LiveNetworkProperty field;
			field.name = property.name;
			switch (property.type) {
			case ObjectPropertyType::Int:
				field.type = LiveNetworkPropertyType::Int;
				field.int_value = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : 0;
				break;
			case ObjectPropertyType::Bool:
				field.type = LiveNetworkPropertyType::Bool;
				field.int_value = lua_toboolean(L, -1) ? 1 : 0;
				break;
			case ObjectPropertyType::Text: {
				field.type = LiveNetworkPropertyType::Text;
				std::size_t length = 0;
				const char *text =
					lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &length) : "";
				field.text_value.assign(text, length);
				break;
			}
			}
			properties->push_back(std::move(field));
			lua_pop(L, 1);
		}
		lua_pop(L, 1);
	}

	void ApplyNetField(lua_State *L, NetObject &object, const LiveNetworkProperty &field) {
		const ObjectType *type = Find(object.type);
		if (type == nullptr) {
			return;
		}
		const PropertySchema *property = FindProperty(*type, field.name);
		if (property == nullptr || object.properties == LUA_NOREF) {
			return;
		}
		lua_rawgeti(L, LUA_REGISTRYINDEX, object.properties);
		switch (property->type) {
		case ObjectPropertyType::Int:
			lua_pushinteger(L, static_cast<lua_Integer>(field.int_value));
			break;
		case ObjectPropertyType::Bool:
			lua_pushboolean(L, field.int_value != 0 ? 1 : 0);
			break;
		case ObjectPropertyType::Text:
			lua_pushlstring(L, field.text_value.data(), field.text_value.size());
			break;
		}
		lua_setfield(L, -2, field.name.c_str());
		lua_pop(L, 1);
	}

	bool MakeNetObject(const LiveNetworkObject &entity, NetObject *object) {
		if (object == nullptr || entity.id == 0) {
			return false;
		}
		ObjectType *type = FindMutable(entity.object_type);
		if (type == nullptr) {
			return false;
		}
		object->id = entity.id;
		object->type = type->canonical_name;
		object->type_version = entity.type_version;
		object->name = type->canonical_name;
		object->world = entity.world;
		object->station_id = entity.owner;
		object->x = entity.x;
		object->y = entity.y;
		object->radius = entity.radius;
		object->revision = entity.revision == 0 ? 1 : entity.revision;
		object->visible_to =
			entity.visible_to.empty() ? type->visible_to : entity.visible_to;
		object->team = entity.team < 0 ? type->default_team : entity.team;
		object->view_model = type->model;
		object->view_height = type->height;
		object->view_scale = type->scale;
		object->view_label = type->label;
		object->properties = CreatePropertyTable(*type);
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			return false;
		}
		for (const LiveNetworkProperty &field : entity.properties) {
			ApplyNetField(L, *object, field);
		}
		return true;
	}

	void SyncFromSink() {
		if (network_sink == nullptr) {
			return;
		}
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			return;
		}
		const std::vector<LiveNetworkObject> entities = network_sink->Objects();
		std::map<std::uint64_t, const LiveNetworkObject *> remote;
		for (const LiveNetworkObject &entity : entities) {
			if (entity.id > 0) {
				remote[entity.id] = &entity;
			}
		}
		for (const auto &entry : remote) {
			const LiveNetworkObject &entity = *entry.second;
			NetObject *existing = FindNetObject(entry.first);
			if (existing == nullptr) {
				NetObject object;
				if (!MakeNetObject(entity, &object)) {
					continue;
				}
				if (entity.client_seq != 0) {
					for (auto &creation_entry : creations) {
						Creation &creation = creation_entry.second;
						if (creation.state == CreationState::Pending &&
							creation.client_seq == entity.client_seq) {
							object.view_model = creation.object.view_model;
							object.view_height = creation.object.view_height;
							object.view_scale = creation.object.view_scale;
							object.view_label = creation.object.view_label;
							creation.object = object;
							creation.state = CreationState::Created;
							creation.created_delivered = false;
							break;
						}
					}
				}
				const std::uint64_t id = object.id;
				net_objects[id] = std::move(object);
				InvokeNetCreate(id);
				const auto push_object = [this, id](lua_State *state) {
					NetObject *current = FindNetObject(id);
					if (current != nullptr) {
						PushNetObject(state, this, *current);
					} else {
						lua_pushnil(state);
					}
				};
				EmitGlobalNet("created", push_object, 1);
			} else if (entity.revision > existing->revision) {
				existing->x = entity.x;
				existing->y = entity.y;
				existing->radius = entity.radius;
				existing->world = entity.world;
				existing->station_id = entity.owner;
				existing->type_version = entity.type_version;
				existing->revision = entity.revision;
				existing->visible_to =
					entity.visible_to.empty() ? existing->visible_to : entity.visible_to;
				if (entity.team >= 0) {
					existing->team = entity.team;
				}
				existing->dirty = false;
				for (const LiveNetworkProperty &field : entity.properties) {
					ApplyNetField(L, *existing, field);
				}
				const std::uint64_t id = existing->id;
				const auto push_object = [this, id](lua_State *state) {
					NetObject *current = FindNetObject(id);
					if (current != nullptr) {
						PushNetObject(state, this, *current);
					} else {
						lua_pushnil(state);
					}
				};
				EmitObjectNet(*existing, "updated", push_object, 1);
				EmitGlobalNet("updated", push_object, 1);
			}
		}
		std::vector<std::uint64_t> removed;
		for (const auto &entry : net_objects) {
			if (remote.find(entry.first) == remote.end() && !entry.second.deleting) {
				removed.push_back(entry.first);
			}
		}
		for (const std::uint64_t id : removed) {
			NetObject *object = FindNetObject(id);
			if (object == nullptr) {
				continue;
			}
			const auto push_object = [this, id](lua_State *state) {
				NetObject *current = FindNetObject(id);
				if (current != nullptr) {
					PushNetObject(state, this, *current);
				} else {
					lua_pushnil(state);
				}
			};
			InvokeNetDestroy(id, "replicated");
			EmitObjectNet(
				*object,
				"removed",
				[](lua_State *state) { lua_pushliteral(state, "replicated"); },
				1
			);
			EmitGlobalNet(
				"removed",
				[&](lua_State *state) {
					push_object(state);
					lua_pushliteral(state, "replicated");
				},
				2
			);
			EraseNetObject(id);
		}
	}

	void DeliverTerminalCallbacks() {
		for (auto &entry : creations) {
			Creation &creation = entry.second;
			if (creation.state == CreationState::Created && !creation.created_delivered &&
				creation.on_created != LUA_NOREF) {
				const std::uint64_t object_id = creation.object.id;
				const auto push_object = [this, object_id](lua_State *L) {
					NetObject *object = FindNetObject(object_id);
					if (object != nullptr) {
						PushNetObject(L, this, *object);
					} else {
						lua_pushnil(L);
					}
				};
				std::string callback_error;
				CallEventRef(creation.on_created, push_object, 1, &callback_error);
				creation.created_delivered = true;
				if (!callback_error.empty()) {
					warnings.push_back(callback_error);
				}
			} else if (creation.state == CreationState::Rejected &&
					   !creation.rejected_delivered &&
					   creation.on_rejected != LUA_NOREF) {
				const std::string code = creation.error_code;
				const std::string message = creation.error_message;
				const auto push_error = [code, message](lua_State *L) {
					PushCreationError(L, code, message);
				};
				std::string callback_error;
				CallEventRef(creation.on_rejected, push_error, 1, &callback_error);
				creation.rejected_delivered = true;
				if (!callback_error.empty()) {
					warnings.push_back(callback_error);
				}
			}
		}
	}

	bool RejectCreation(
		std::uint32_t client_seq,
		const std::string &code,
		const std::string &message,
		std::string *error
	) {
		if (client_seq == 0) {
			return false;
		}
		for (auto &entry : creations) {
			Creation &creation = entry.second;
			if (creation.client_seq != client_seq) {
				continue;
			}
			if (creation.state == CreationState::Rejected) {
				return true;
			}
			if (creation.state == CreationState::Created) {
				// The server already accepted this creation; keep the terminal
				// created event and ignore the stale rejection.
				return true;
			}
			if (creation.state != CreationState::Pending) {
				return true;
			}
			creation.state = CreationState::Rejected;
			creation.error_code = code.empty() ? "server_rejected" : code;
			creation.error_message =
				message.empty() ? "network create rejected" : message;
			creation.rejected_delivered = false;
			const std::uint32_t rejected_id = creation.id;
			const auto push_creation = [this, rejected_id](lua_State *state) {
				PushNetCreation(state, this, rejected_id);
				Creation *rejected = FindCreation(rejected_id);
				PushCreationError(
					state,
					rejected != nullptr ? rejected->error_code : "server_rejected",
					rejected != nullptr ? rejected->error_message
										: "network create rejected"
				);
			};
			EmitGlobalNet("rejected", push_creation, 2);
			if (error != nullptr) {
				error->clear();
			}
			return true;
		}
		return false;
	}

	bool FlushNetwork(std::string *error) {
		bool ok = true;
		lua_State *L = engine.LuaState();
		auto note_error = [&](const std::string &message) {
			if (ok && error != nullptr) {
				*error = message.empty() ? "network request rejected" : message;
			}
			ok = false;
		};

		if (network_sink == nullptr) {
			for (auto &entry : net_objects) {
				NetObject &object = entry.second;
				if (!object.dirty) {
					continue;
				}
				object.dirty = false;
				++object.revision;
				if (object.revision == 0) {
					object.revision = 1;
				}
				const std::uint64_t id = object.id;
				const auto push_object = [this, id](lua_State *state) {
					NetObject *current = FindNetObject(id);
					if (current != nullptr) {
						PushNetObject(state, this, *current);
					} else {
						lua_pushnil(state);
					}
				};
				EmitObjectNet(object, "updated", push_object, 1);
				EmitGlobalNet("updated", push_object, 1);
			}
			pending_create_ids.clear();
			pending_deletes.clear();
			DeliverTerminalCallbacks();
			return true;
		}

		SyncFromSink();
		for (const std::uint32_t creation_id : pending_create_ids) {
			Creation *creation = FindCreation(creation_id);			if (creation == nullptr || creation->state != CreationState::Pending) {
				continue;
			}
			LiveNetworkCreateRequest request;
			request.object_type = creation->object.type;
			request.type_version = creation->object.type_version;
			request.world = creation->object.world;
			request.x = static_cast<std::int32_t>(creation->object.x);
			request.y = static_cast<std::int32_t>(creation->object.y);
			request.radius = static_cast<std::int16_t>(creation->object.radius);
			request.visible_to = creation->object.visible_to;
			request.team = creation->object.team;
			request.client_seq = network_sink->NextClientSequence();
			if (request.client_seq == 0) {
				request.client_seq = creation->id;
			}
			creation->client_seq = request.client_seq;
			AppendNetProperties(L, creation->object, &request.properties);
			std::string submit_error;
			if (network_sink->SubmitCreate(request, &submit_error)) {
				// Stay pending until OBJECT_CREATED arrives through SyncFromSink.
				// The terminal created callback is delivered after the server
				// assigns the object id.
			} else {
				creation->state = CreationState::Rejected;
				creation->error_code =
					submit_error.find("not_authorized") != std::string::npos
						? "not_authorized"
						: "server_rejected";
				creation->error_message = submit_error.empty()
					? "network create rejected"
					: std::move(submit_error);
				const std::uint32_t rejected_id = creation->id;
				const auto push_creation = [this, rejected_id](lua_State *state) {
					PushNetCreation(state, this, rejected_id);
					Creation *rejected = FindCreation(rejected_id);
					PushCreationError(
						state,
						rejected != nullptr ? rejected->error_code : "server_rejected",
						rejected != nullptr ? rejected->error_message
											: "network create rejected"
					);
				};
				EmitGlobalNet("rejected", push_creation, 2);
				note_error(creation->error_message);
			}
		}
		pending_create_ids.clear();

		std::vector<std::uint64_t> updated_ids;
		for (auto &entry : net_objects) {
			NetObject &object = entry.second;
			if (!object.dirty || object.deleting) {
				continue;
			}
			if (updated_ids.size() >= 32) {
				break;
			}
			LiveNetworkUpdateRequest request;
			request.id = object.id;
			request.revision = object.revision;
			request.has_position = true;
			request.x = static_cast<std::int32_t>(object.x);
			request.y = static_cast<std::int32_t>(object.y);
			request.has_radius = true;
			request.radius = static_cast<std::int16_t>(object.radius);
			request.has_visible_to = true;
			request.visible_to = object.visible_to;
			request.has_team = true;
			request.team = object.team;
			AppendNetProperties(L, object, &request.properties);
			std::string submit_error;
			if (network_sink->SubmitUpdate(request, &submit_error)) {
				object.dirty = false;
				++object.revision;
				if (object.revision == 0) {
					object.revision = 1;
				}
				updated_ids.push_back(object.id);
			} else if (submit_error.find("stale_revision") != std::string::npos) {
				++object.revision;
				if (object.revision == 0) {
					object.revision = 1;
				}
			} else {
				object.dirty = false;
				note_error(submit_error.empty() ? "network update rejected" : submit_error);
			}
		}
		for (const std::uint64_t object_id : updated_ids) {
			NetObject *object = FindNetObject(object_id);
			if (object == nullptr) {
				continue;
			}
			const auto push_object = [this, object_id](lua_State *state) {
				NetObject *current = FindNetObject(object_id);
				if (current != nullptr) {
					PushNetObject(state, this, *current);
				} else {
					lua_pushnil(state);
				}
			};
			EmitObjectNet(*object, "updated", push_object, 1);
			EmitGlobalNet("updated", push_object, 1);
		}

		std::vector<std::pair<std::uint64_t, std::string>> removed;
		for (const std::uint64_t object_id : pending_deletes) {
			NetObject *object = FindNetObject(object_id);
			if (object == nullptr) {
				continue;
			}
			std::string submit_error;
			if (network_sink->SubmitDelete(object_id, &submit_error)) {
				removed.push_back({object_id, "deleted"});
			} else {
				object->deleting = false;
				note_error(submit_error.empty() ? "network delete rejected" : submit_error);
			}
		}
		pending_deletes.clear();
		for (const auto &entry : removed) {
			NetObject *object = FindNetObject(entry.first);
			if (object == nullptr) {
				continue;
			}
			const auto push_object = [this, object_id = entry.first](lua_State *state) {
				NetObject *current = FindNetObject(object_id);
				if (current != nullptr) {
					PushNetObject(state, this, *current);
				} else {
					lua_pushnil(state);
				}
			};
			const std::string reason = entry.second;
			InvokeNetDestroy(entry.first, reason.c_str());
			EmitObjectNet(
				*object,
				"removed",
				[reason](lua_State *state) {
					lua_pushlstring(state, reason.data(), reason.size());
				},
				1
			);
			EmitGlobalNet(
				"removed",
				[&](lua_State *state) {
					push_object(state);
					lua_pushlstring(state, reason.data(), reason.size());
				},
				2
			);
			EraseNetObject(entry.first);
		}

		DeliverTerminalCallbacks();
		return ok;
	}

	void ReleaseMode(Mode &mode) {
		lua_State *L = engine.LuaState();
		if (L == nullptr) {
			return;
		}
		const int refs[] = {
			mode.ctx,
			mode.settings,
			mode.on_start,
			mode.on_tick,
			mode.on_finish,
			mode.on_host_start,
			mode.driver_on_checkpoint,
			mode.driver_on_finish,
		};
		for (const int ref : refs) {
			if (ref != LUA_NOREF) {
				luaL_unref(L, LUA_REGISTRYINDEX, ref);
			}
		}
	}

	void RemoveModuleBindings(const std::string &module) {
		lua_State *L = engine.LuaState();
		for (auto type = types.begin(); type != types.end();) {
			if (type->second.module != module) {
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
				if (L != nullptr && ref != LUA_NOREF) {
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
		for (auto mode = modes.begin(); mode != modes.end();) {
			if (mode->second.module != module) {
				++mode;
				continue;
			}
			ReleaseMode(mode->second);
			mode = modes.erase(mode);
		}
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
		const bool started = engine.CallWithBudget(
			2,
			0,
			kModStartInstructionBudget,
			&call_error
		);

		registration.active = false;
		lua_pushliteral(L, "register_object_type");
		lua_pushnil(L);
		lua_rawset(L, module_index);
		lua_pushliteral(L, "register_multiplayer_mode");
		lua_pushnil(L);
		lua_rawset(L, module_index);

		if (!started) {
			RemoveModuleBindings(mod.module);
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
		for (const MultiplayerModeSchema &schema_mode : schema.modes) {
			const auto found = modes.find(schema_mode.name);
			if (found == modes.end() || found->second.module != mod.module) {
				RemoveModuleBindings(mod.module);
				luaL_unref(L, LUA_REGISTRYINDEX, mod.ctx);
				if (mod.stop != LUA_NOREF) {
					luaL_unref(L, LUA_REGISTRYINDEX, mod.stop);
				}
				lua_settop(L, module_index - 1);
				if (error != nullptr) {
					*error = "mod '" + std::string(module) +
							 "': behavior_unregistered_multiplayer_mode: '" +
							 schema_mode.name + "' is not registered in mod:start";
				}
				return false;
			}
			for (const SettingSchema &setting : schema_mode.settings) {
				const auto value = std::find_if(
					found->second.setting_defaults.begin(),
					found->second.setting_defaults.end(),
					[&](const BehaviorSettingDefault &candidate) {
						return candidate.name == setting.name && candidate.is_set;
					}
				);
				if (value == found->second.setting_defaults.end()) {
					RemoveModuleBindings(mod.module);
					luaL_unref(L, LUA_REGISTRYINDEX, mod.ctx);
					if (mod.stop != LUA_NOREF) {
						luaL_unref(L, LUA_REGISTRYINDEX, mod.stop);
					}
					lua_settop(L, module_index - 1);
					if (error != nullptr) {
						*error = "mod '" + std::string(module) +
								 "': behavior_missing_setting_default: '" +
								 schema_mode.name + "' setting '" + setting.name +
								 "' has no default";
					}
					return false;
				}
			}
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

bool LiveBehaviorHost::StartMode(std::string_view name, std::string *error) {
	return impl_->StartMode(name, error);
}

bool LiveBehaviorHost::TickMode(std::string_view name, int dt_ms, std::string *error) {
	return impl_->TickMode(name, dt_ms, error);
}

bool LiveBehaviorHost::FinishMode(
	std::string_view name,
	std::string_view reason,
	std::string *error
) {
	return impl_->FinishMode(name, reason, error);
}

bool LiveBehaviorHost::HostStartMode(std::string_view name, std::string *error) {
	return impl_->HostStartMode(name, error);
}

bool LiveBehaviorHost::HasMode(std::string_view name) const {
	return impl_->FindMode(name) != nullptr;
}

bool LiveBehaviorHost::ModeFinished(std::string_view name) const {
	const Impl::Mode *mode = impl_->FindMode(name);
	return mode != nullptr && mode->finished;
}

std::string LiveBehaviorHost::ModeFinishReason(std::string_view name) const {
	const Impl::Mode *mode = impl_->FindMode(name);
	return mode != nullptr ? mode->finish_reason : std::string();
}

std::size_t LiveBehaviorHost::ModeCount() const {
	return impl_->modes.size();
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

void LiveBehaviorHost::SetNetworkSink(LiveNetworkSink *sink) noexcept {
	impl_->network_sink = sink;
}

LiveNetworkSink *LiveBehaviorHost::NetworkSink() const noexcept {
	return impl_->network_sink;
}

bool LiveBehaviorHost::TickNetwork(std::string *error) {
	return impl_->TickNetworkObjects(error);
}

bool LiveBehaviorHost::FlushNetwork(std::string *error) {
	return impl_->FlushNetwork(error);
}

bool LiveBehaviorHost::RejectCreation(
	std::uint32_t client_seq,
	std::string code,
	std::string message,
	std::string *error
) {
	return impl_->RejectCreation(client_seq, code, message, error);
}

void LiveBehaviorHost::SetModeIntentCallbacks(CompassIntent compass, SpawnIntent spawn) {
	impl_->compass_intent = std::move(compass);
	impl_->spawn_intent = std::move(spawn);
}

void LiveBehaviorHost::SetModeMessageCallback(MessageIntent message) {
	impl_->message_intent = std::move(message);
}

void LiveBehaviorHost::SetModeSettings(
	std::string_view name,
	const std::vector<LiveNetworkProperty> &settings
) {
	impl_->ApplyModeSettings(name, settings);
}

void LiveBehaviorHost::SetModeContext(
	bool active,
	bool host,
	int world,
	int station,
	std::uint64_t tick,
	std::int64_t now_ms,
	int map_size_x,
	int map_size_y
) noexcept {
	impl_->context_active = active;
	impl_->context_host = host;
	impl_->context_world = world;
	impl_->context_station = station;
	impl_->context_tick = tick;
	impl_->context_now_ms = now_ms;
	impl_->context_map_x = map_size_x;
	impl_->context_map_y = map_size_y;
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

bool BehaviorHost::StartMode(std::string_view name, std::string *error) {
	return live_.StartMode(name, error);
}

bool BehaviorHost::TickMode(std::string_view name, int dt_ms, std::string *error) {
	return live_.TickMode(name, dt_ms, error);
}

bool BehaviorHost::FinishMode(
	std::string_view name,
	std::string_view reason,
	std::string *error
) {
	return live_.FinishMode(name, reason, error);
}

bool BehaviorHost::HostStartMode(std::string_view name, std::string *error) {
	return live_.HostStartMode(name, error);
}

bool BehaviorHost::HasMode(std::string_view name) const {
	return live_.HasMode(name);
}

bool BehaviorHost::ModeFinished(std::string_view name) const {
	return live_.ModeFinished(name);
}

std::string BehaviorHost::ModeFinishReason(std::string_view name) const {
	return live_.ModeFinishReason(name);
}

std::size_t BehaviorHost::ModeCount() const {
	return live_.ModeCount();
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

void BehaviorHost::SetNetworkSink(LiveNetworkSink *sink) noexcept {
	live_.SetNetworkSink(sink);
}

LiveNetworkSink *BehaviorHost::NetworkSink() const noexcept {
	return live_.NetworkSink();
}

bool BehaviorHost::TickNetwork(std::string *error) {
	return live_.TickNetwork(error);
}

bool BehaviorHost::FlushNetwork(std::string *error) {
	return live_.FlushNetwork(error);
}

bool BehaviorHost::RejectCreation(
	std::uint32_t client_seq,
	std::string code,
	std::string message,
	std::string *error
) {
	return live_.RejectCreation(client_seq, std::move(code), std::move(message), error);
}

void BehaviorHost::SetModeIntentCallbacks(
	LiveBehaviorHost::CompassIntent compass,
	LiveBehaviorHost::SpawnIntent spawn
) {
	live_.SetModeIntentCallbacks(std::move(compass), std::move(spawn));
}

void BehaviorHost::SetModeMessageCallback(LiveBehaviorHost::MessageIntent message) {
	live_.SetModeMessageCallback(std::move(message));
}

void BehaviorHost::SetModeSettings(
	std::string_view name,
	const std::vector<LiveNetworkProperty> &settings
) {
	live_.SetModeSettings(name, settings);
}

void BehaviorHost::SetModeContext(
	bool active,
	bool host,
	int world,
	int station,
	std::uint64_t tick,
	std::int64_t now_ms,
	int map_size_x,
	int map_size_y
) noexcept {
	live_.SetModeContext(
		active,
		host,
		world,
		station,
		tick,
		now_ms,
		map_size_x,
		map_size_y
	);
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
	if (!engine_.CallWithBudget(
			arguments,
			0,
			kModObjectCallbackInstructionBudget,
			&call_error
		)) {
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
