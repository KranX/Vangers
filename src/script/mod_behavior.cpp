#include "mod_behavior.h"

#include "mod_diagnostics.h"
#include "mod_limits.h"
#include "mod_sandbox.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <string>
#include <unordered_set>
#include <utility>

namespace vangers::script {
namespace {

constexpr const char *kObjectTypeMetatable = "vangers.mod_behavior.object_type";
constexpr const char *kModeMetatable = "vangers.mod_behavior.multiplayer_mode";
constexpr const char *kDriverMetatable = "vangers.mod_behavior.race";

struct RunState {
	const CompiledModSchema *schema = nullptr;
	CompiledModBehavior *behavior = nullptr;
	std::unordered_set<std::string> registered;
	std::unordered_set<std::string> registered_modes;
	ModDiagnostics diagnostics;
	bool in_start = false;
};

struct ObjectTypeHandle {
	RunState *run = nullptr;
	std::size_t index = 0;
};

struct ModeHandle {
	RunState *run = nullptr;
	std::size_t behavior_index = 0;
	std::size_t schema_index = 0;
};

struct DriverHandle {
	RunState *run = nullptr;
	std::size_t behavior_index = 0;
};

int StubNoop(lua_State *) {
	return 0;
}

int ValidationLog(lua_State *L) {
	// Validation has no output sink, but it must still apply the same argument
	// conversion/truncation contract and raise `__tostring` errors.
	std::size_t total = 0;
	const int top = lua_gettop(L);
	for (int index = 1; index <= top; ++index) {
		std::size_t length = 0;
		const char *text = luaL_tolstring(L, index, &length);
		if (index > 1) {
			++total;
		}
		if (text != nullptr) {
			total += length;
		}
		lua_pop(L, 1);
		if (total > 1024) {
			break;
		}
	}
	return 0;
}

int StubNil(lua_State *L) {
	lua_pushnil(L);
	return 1;
}

int StubEmptyTable(lua_State *L) {
	lua_newtable(L);
	return 1;
}

int StubZero(lua_State *L) {
	lua_pushinteger(L, 0);
	return 1;
}

int StubZeroFloat(lua_State *L) {
	lua_pushnumber(L, 0.0);
	return 1;
}

int StubNotAvailable(lua_State *L) {
	lua_pushnil(L);
	lua_pushliteral(L, "not_available");
	return 2;
}

int StubStatus(lua_State *L) {
	lua_newtable(L);
	lua_pushboolean(L, 0);
	lua_setfield(L, -2, "connected");
	return 1;
}

void SetFunction(lua_State *L, int index, const char *name, lua_CFunction function) {
	index = lua_absindex(L, index);
	lua_pushcfunction(L, function);
	lua_setfield(L, index, name);
}

void SetSubtable(lua_State *L, int index, const char *name) {
	index = lua_absindex(L, index);
	lua_newtable(L);
	lua_setfield(L, index, name);
}

bool HasCapability(const std::vector<std::string> &requires, std::string_view prefix) {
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

const char *HostCapabilityName(std::string_view key, const char *hint) {
	if (key == "content" || key == "world" || key == "net" ||
		key == "multiplayer_mode" || key == "input" || key == "ui" || key == "audio" ||
		key == "fx") {
		return hint;
	}
	return nullptr;
}

int ReadOnlyNewIndex(lua_State *L) {
	return luaL_error(L, "ctx_read_only: ctx is read-only");
}

int ReadOnlyIndex(lua_State *L);

void PushReadOnlyTable(lua_State *L, int index) {
	index = lua_absindex(L, index);
	lua_newtable(L);
	const int proxy = lua_gettop(L);
	lua_newtable(L);
	lua_pushvalue(L, index);
	lua_pushcclosure(L, ReadOnlyIndex, 1);
	lua_setfield(L, -2, "__index");
	lua_pushcfunction(L, ReadOnlyNewIndex);
	lua_setfield(L, -2, "__newindex");
	lua_pushliteral(L, "ctx");
	lua_setfield(L, -2, "__metatable");
	lua_setmetatable(L, proxy);
	lua_remove(L, index);
}

int ReadOnlyIndex(lua_State *L) {
	if (lua_type(L, 2) != LUA_TSTRING) {
		lua_pushnil(L);
		return 1;
	}
	const char *key = lua_tostring(L, 2);
	lua_getfield(L, lua_upvalueindex(1), key);
	if (lua_istable(L, -1)) {
		PushReadOnlyTable(L, lua_gettop(L));
	}
	return 1;
}

int CtxIndex(lua_State *L) {
	const std::string key = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
	lua_getfield(L, lua_upvalueindex(1), key.c_str());
	if (!lua_isnil(L, -1)) {
		auto *run = static_cast<RunState *>(lua_touserdata(L, lua_upvalueindex(2)));
		const char *hint = nullptr;
		std::string_view prefix;
		if (key == "content") {
			hint = "content";
			prefix = "content";
		} else if (key == "world") {
			hint = "world.read";
			prefix = "world";
		} else if (key == "net") {
			hint = "net.objects";
			prefix = "net";
		} else if (key == "multiplayer_mode") {
			hint = "multiplayer_mode";
			prefix = "multiplayer_mode";
		} else if (key == "input" || key == "ui" || key == "audio" || key == "fx") {
			hint = key.c_str();
			prefix = key;
		}
		if (hint != nullptr && run != nullptr &&
			!HasCapability(run->schema->requires, prefix)) {
			return luaL_error(
				L,
				"mod '%s' requires '%s'",
				run->schema->name.c_str(),
				HostCapabilityName(key, hint)
			);
		}
		if (lua_istable(L, -1)) {
			PushReadOnlyTable(L, lua_gettop(L));
		}
		return 1;
	}
	lua_pop(L, 1);
	lua_pushnil(L);
	return 1;
}

int CtxNewIndex(lua_State *L) {
	return luaL_error(L, "ctx_read_only: ctx is read-only");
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

void PushValidationContext(lua_State *L, RunState *run) {
	lua_newtable(L);
	const int ctx = lua_gettop(L);
	lua_pushlstring(L, run->schema->name.data(), run->schema->name.size());
	lua_setfield(L, ctx, "name");
	lua_pushlstring(L, run->schema->version.data(), run->schema->version.size());
	lua_setfield(L, ctx, "version");
	lua_pushinteger(L, run->schema->api);
	lua_setfield(L, ctx, "api");

	SetFunction(L, ctx, "log", ValidationLog);
	PushDiagnosticsTable(L, &run->diagnostics);
	lua_setfield(L, ctx, "diagnostics");

	SetSubtable(L, ctx, "events");
	lua_getfield(L, ctx, "events");
	SetFunction(L, -1, "on", StubNoop);
	SetFunction(L, -1, "once", StubNoop);
	SetFunction(L, -1, "off", StubNoop);
	SetFunction(L, -1, "clear", StubNoop);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "timer");
	lua_getfield(L, ctx, "timer");
	SetFunction(L, -1, "after", StubNoop);
	SetFunction(L, -1, "every", StubNoop);
	SetFunction(L, -1, "cancel", StubNoop);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "rng");
	lua_getfield(L, ctx, "rng");
	SetFunction(L, -1, "int", StubZero);
	SetFunction(L, -1, "float", StubZeroFloat);
	SetFunction(L, -1, "seed", StubNoop);
	SetFunction(L, -1, "stream", StubEmptyTable);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "save");
	lua_getfield(L, ctx, "save");
	SetFunction(L, -1, "get", StubNil);
	SetFunction(L, -1, "set", StubNoop);
	SetFunction(L, -1, "clear", StubNoop);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "world");
	lua_getfield(L, ctx, "world");
	SetFunction(L, -1, "status", StubStatus);
	SetFunction(L, -1, "get", StubNil);
	SetFunction(L, -1, "list", StubEmptyTable);
	SetFunction(L, -1, "find", StubEmptyTable);
	SetFunction(L, -1, "local_player", StubNil);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "net");
	lua_getfield(L, ctx, "net");
	SetFunction(L, -1, "status", StubStatus);
	SetSubtable(L, -1, "objects");
	lua_getfield(L, -1, "objects");
	SetFunction(L, -1, "create", StubNotAvailable);
	SetFunction(L, -1, "get", StubNil);
	SetFunction(L, -1, "find", StubEmptyTable);
	SetFunction(L, -1, "delete", StubNotAvailable);
	SetFunction(L, -1, "on", StubNoop);
	lua_pop(L, 2);

	SetSubtable(L, ctx, "multiplayer_mode");
	lua_getfield(L, ctx, "multiplayer_mode");
	SetFunction(L, -1, "context", StubNil);
	SetFunction(L, -1, "setting", StubNil);
	SetFunction(L, -1, "object_type", StubNil);
	SetFunction(L, -1, "show_message", StubNoop);
	SetFunction(L, -1, "set_compass", StubNoop);
	SetFunction(L, -1, "set_spawn", StubNoop);
	SetFunction(L, -1, "finish", StubNoop);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "mods");
	lua_getfield(L, ctx, "mods");
	for (const std::string &dependency : run->schema->dependencies) {
		const std::size_t space = dependency.find(' ');
		const std::string name =
			space == std::string::npos ? dependency : dependency.substr(0, space);
		if (name.empty()) {
			continue;
		}
		lua_newtable(L);
		lua_setfield(L, -2, name.c_str());
	}
	lua_pop(L, 1);

	SetSubtable(L, ctx, "content");
	lua_getfield(L, ctx, "content");
	SetSubtable(L, -1, "types");
	lua_getfield(L, -1, "types");
	SetFunction(L, -1, "get", StubNil);
	SetFunction(L, -1, "list", StubEmptyTable);
	lua_pop(L, 2);

	SetSubtable(L, ctx, "input");
	lua_getfield(L, ctx, "input");
	SetFunction(L, -1, "pending", StubEmptyTable);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "ui");
	lua_getfield(L, ctx, "ui");
	SetFunction(L, -1, "current", StubNil);
	SetFunction(L, -1, "can_transition", StubNil);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "audio");
	lua_getfield(L, ctx, "audio");
	SetFunction(L, -1, "request", StubNotAvailable);
	lua_pop(L, 1);

	SetSubtable(L, ctx, "fx");
	lua_getfield(L, ctx, "fx");
	SetFunction(L, -1, "request", StubNotAvailable);
	lua_pop(L, 1);

	lua_newtable(L);
	const int proxy = lua_gettop(L);
	lua_newtable(L);
	lua_pushvalue(L, ctx);
	lua_pushlightuserdata(L, run);
	lua_pushcclosure(L, CtxIndex, 2);
	lua_setfield(L, -2, "__index");
	lua_pushcfunction(L, CtxNewIndex);
	lua_setfield(L, -2, "__newindex");
	lua_pushliteral(L, "ctx");
	lua_setfield(L, -2, "__metatable");
	lua_setmetatable(L, proxy);
	lua_remove(L, ctx);
}

void PushObjectTypeHandle(lua_State *L, RunState *run, std::size_t index) {
	void *memory = lua_newuserdatauv(L, sizeof(ObjectTypeHandle), 0);
	auto *handle = new (memory) ObjectTypeHandle;
	handle->run = run;
	handle->index = index;
	luaL_setmetatable(L, kObjectTypeMetatable);
}

int HandleIndex(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(
		luaL_testudata(L, 1, kObjectTypeMetatable)
	);
	if (handle == nullptr || handle->run == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	const std::string key = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
	const BehaviorObjectType &type =
		handle->run->behavior->object_types[handle->index];
	if (key == "name") {
		lua_pushlstring(L, type.name.data(), type.name.size());
		return 1;
	}
	lua_pushnil(L);
	return 1;
}

int SetModel(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 2, &length);
	if (length > 64) {
		return luaL_error(L, "behavior_bad_setter: model must be 0..64 bytes");
	}
	handle->run->behavior->object_types[handle->index].model.assign(text, length);
	lua_settop(L, 1);
	return 1;
}

int SetHeight(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	const lua_Integer height = luaL_checkinteger(L, 2);
	if (height < -32768 || height > 32767) {
		return luaL_error(L, "behavior_bad_setter: height must be in -32768..32767");
	}
	handle->run->behavior->object_types[handle->index].height =
		static_cast<int>(height);
	lua_settop(L, 1);
	return 1;
}

int SetScale(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	const lua_Number scale = luaL_checknumber(L, 2);
	if (!std::isfinite(static_cast<double>(scale)) || scale < 0.01 || scale > 100.0) {
		return luaL_error(L, "behavior_bad_setter: scale must be in 0.01..100.0");
	}
	handle->run->behavior->object_types[handle->index].scale =
		static_cast<double>(scale);
	lua_settop(L, 1);
	return 1;
}

int SetLabel(lua_State *L) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 2, &length);
	if (length > 64) {
		return luaL_error(L, "behavior_bad_setter: label must be 0..64 bytes");
	}
	handle->run->behavior->object_types[handle->index].label.assign(text, length);
	lua_settop(L, 1);
	return 1;
}

int SetCallback(lua_State *L, bool BehaviorObjectType::*flag, const char *name) {
	auto *handle = static_cast<ObjectTypeHandle *>(luaL_checkudata(L, 1, kObjectTypeMetatable));
	if (!lua_isfunction(L, 2)) {
		return luaL_error(L, "behavior_bad_setter: %s callback must be a function", name);
	}
	BehaviorObjectType &type = handle->run->behavior->object_types[handle->index];
	if (type.*flag) {
		return luaL_error(
			L,
			"behavior_duplicate_callback: object type '%s' already has %s",
			type.name.c_str(),
			name
		);
	}
	type.*flag = true;
	return 0;
}

int OnCreate(lua_State *L) {
	return SetCallback(L, &BehaviorObjectType::has_create, "on_create");
}

int OnTick(lua_State *L) {
	return SetCallback(L, &BehaviorObjectType::has_tick, "on_tick");
}

int OnDamage(lua_State *L) {
	return SetCallback(L, &BehaviorObjectType::has_damage, "on_damage");
}

int OnDestroy(lua_State *L) {
	return SetCallback(L, &BehaviorObjectType::has_destroy, "on_destroy");
}

int RegisterObjectType(lua_State *L) {
	auto *run = static_cast<RunState *>(lua_touserdata(L, lua_upvalueindex(1)));
	if (run == nullptr || !run->in_start) {
		return luaL_error(
			L,
			"behavior_outside_start: register_object_type is only available in mod:start"
		);
	}
	std::size_t length = 0;
	const char *raw_name = luaL_checklstring(L, 2, &length);
	const std::string name(raw_name, length);
	const auto object = std::find_if(
		run->schema->object_types.begin(),
		run->schema->object_types.end(),
		[&](const ObjectTypeSchema &candidate) { return candidate.name == name; }
	);
	if (object == run->schema->object_types.end()) {
		return luaL_error(
			L,
			"behavior_unknown_object_type: '%s' is not declared by mod:init",
			name.c_str()
		);
	}
	if (!run->registered.insert(name).second) {
		return luaL_error(
			L,
			"behavior_duplicate_registration: object type '%s' is already registered",
			name.c_str()
		);
	}
	BehaviorObjectType type;
	type.name = name;
	run->behavior->object_types.push_back(std::move(type));
	PushObjectTypeHandle(L, run, run->behavior->object_types.size() - 1);
	return 1;
}

ModeHandle *CheckMode(lua_State *L, int index = 1) {
	return static_cast<ModeHandle *>(luaL_checkudata(L, index, kModeMetatable));
}

int SetTitle(lua_State *L) {
	auto *handle = CheckMode(L);
	std::size_t length = 0;
	const char *title = luaL_checklstring(L, 2, &length);
	if (length < 1 || length > 64) {
		return luaL_error(L, "behavior_bad_setter: title must be 1..64 bytes");
	}
	handle->run->behavior->modes[handle->behavior_index].title.assign(title, length);
	lua_settop(L, 1);
	return 1;
}

int SetSettingDefault(lua_State *L) {
	auto *handle = CheckMode(L);
	std::size_t name_length = 0;
	const char *raw_name = luaL_checklstring(L, 2, &name_length);
	const std::string name(raw_name, name_length);
	const MultiplayerModeSchema &schema_mode =
		handle->run->schema->modes[handle->schema_index];
	const auto setting = std::find_if(
		schema_mode.settings.begin(),
		schema_mode.settings.end(),
		[&](const SettingSchema &candidate) { return candidate.name == name; }
	);
	if (setting == schema_mode.settings.end()) {
		return luaL_error(
			L,
			"behavior_unknown_setting: '%s' is not declared by mod:init",
			name.c_str()
		);
	}
	BehaviorMultiplayerMode &mode =
		handle->run->behavior->modes[handle->behavior_index];
	const auto existing = std::find_if(
		mode.setting_defaults.begin(),
		mode.setting_defaults.end(),
		[&](const BehaviorSettingDefault &candidate) { return candidate.name == name; }
	);
	if (existing != mode.setting_defaults.end() && existing->is_set) {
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
	if (existing != mode.setting_defaults.end()) {
		*existing = std::move(value);
	} else {
		mode.setting_defaults.push_back(std::move(value));
	}
	return 0;
}

int SetModeCallback(lua_State *L, bool BehaviorMultiplayerMode::*flag, const char *name) {
	auto *handle = CheckMode(L);
	BehaviorMultiplayerMode &mode =
		handle->run->behavior->modes[handle->behavior_index];
	if (!lua_isfunction(L, 2)) {
		return luaL_error(L, "behavior_bad_setter: %s callback must be a function", name);
	}
	if (mode.*flag) {
		return luaL_error(
			L,
			"behavior_duplicate_callback: multiplayer mode '%s' already has %s",
			mode.name.c_str(),
			name
		);
	}
	mode.*flag = true;
	return 0;
}

int ModeOnStart(lua_State *L) {
	return SetModeCallback(L, &BehaviorMultiplayerMode::has_start, "on_start");
}
int ModeOnTick(lua_State *L) {
	return SetModeCallback(L, &BehaviorMultiplayerMode::has_tick, "on_tick");
}
int ModeOnFinish(lua_State *L) {
	return SetModeCallback(L, &BehaviorMultiplayerMode::has_finish, "on_finish");
}
int ModeOnHostStart(lua_State *L) {
	return SetModeCallback(
		L,
		&BehaviorMultiplayerMode::has_host_start,
		"on_host_start"
	);
}

int ModeFinish(lua_State *L) {
	CheckMode(L);
	std::size_t length = 0;
	luaL_checklstring(L, 2, &length);
	if (length < 1 || length > 64) {
		return luaL_error(L, "behavior_bad_setter: finish reason must be 1..64 bytes");
	}
	return 0;
}

DriverHandle *CheckDriver(lua_State *L) {
	return static_cast<DriverHandle *>(luaL_checkudata(L, 1, kDriverMetatable));
}

BehaviorMultiplayerMode &DriverMode(DriverHandle *driver) {
	return driver->run->behavior->modes[driver->behavior_index];
}

int DriverSetPassRadius(lua_State *L) {
	auto *driver = CheckDriver(L);
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 1 || value > 10000) {
		return luaL_error(L, "behavior_bad_setter: pass radius must be in 1..10000");
	}
	DriverMode(driver).pass_radius = static_cast<int>(value);
	lua_settop(L, 1);
	return 1;
}

int DriverSetSpawnRadius(lua_State *L) {
	auto *driver = CheckDriver(L);
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 0 || value > 10000) {
		return luaL_error(L, "behavior_bad_setter: spawn radius must be in 0..10000");
	}
	DriverMode(driver).spawn_radius = static_cast<int>(value);
	lua_settop(L, 1);
	return 1;
}

int DriverSetSpawnRingSlots(lua_State *L) {
	auto *driver = CheckDriver(L);
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 1 || value > 64) {
		return luaL_error(L, "behavior_bad_setter: spawn ring slots must be in 1..64");
	}
	DriverMode(driver).spawn_ring_slots = static_cast<int>(value);
	lua_settop(L, 1);
	return 1;
}

int DriverSetField(
	lua_State *L,
	bool BehaviorMultiplayerMode::*flag,
	std::string BehaviorMultiplayerMode::*field,
	const char *name
) {
	auto *driver = CheckDriver(L);
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 2, &length);
	if (length < 1 || length > 64) {
		return luaL_error(L, "behavior_bad_setter: %s must be 1..64 bytes", name);
	}
	BehaviorMultiplayerMode &mode = DriverMode(driver);
	mode.*flag = true;
	mode.*field = std::string(text, length);
	lua_settop(L, 1);
	return 1;
}

int DriverSetProgressField(lua_State *L) {
	return DriverSetField(
		L,
		&BehaviorMultiplayerMode::has_progress_field,
		&BehaviorMultiplayerMode::progress_field,
		"progress field name"
	);
}

int DriverSetTimerField(lua_State *L) {
	return DriverSetField(
		L,
		&BehaviorMultiplayerMode::has_timer_field,
		&BehaviorMultiplayerMode::timer_field,
		"timer field name"
	);
}

int DriverSetModel(lua_State *L) {
	auto *driver = CheckDriver(L);
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 2, &length);
	if (length < 1 || length > 64) {
		return luaL_error(L, "behavior_bad_setter: model must be 1..64 bytes");
	}
	DriverMode(driver).checkpoint_model.assign(text, length);
	lua_settop(L, 1);
	return 1;
}

int DriverSetScale(lua_State *L) {
	auto *driver = CheckDriver(L);
	const lua_Number value = luaL_checknumber(L, 2);
	if (!std::isfinite(static_cast<double>(value)) || value < 0.01 || value > 100.0) {
		return luaL_error(L, "behavior_bad_setter: scale must be in 0.01..100.0");
	}
	DriverMode(driver).checkpoint_scale = static_cast<double>(value);
	lua_settop(L, 1);
	return 1;
}

int DriverSetMessage(lua_State *L) {
	auto *driver = CheckDriver(L);
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 2, &length);
	if (length > 256) {
		return luaL_error(L, "behavior_bad_setter: message must be 0..256 bytes");
	}
	DriverMode(driver).start_message.assign(text, length);
	lua_settop(L, 1);
	return 1;
}

int DriverOnCheckpoint(lua_State *L) {
	auto *driver = CheckDriver(L);
	if (!lua_isfunction(L, 2)) {
		return luaL_error(L, "behavior_bad_setter: driver callback must be a function");
	}
	BehaviorMultiplayerMode &mode = DriverMode(driver);
	if (mode.has_checkpoint_callback) {
		return luaL_error(
			L,
			"behavior_duplicate_callback: multiplayer mode '%s' already has checkpoint callback",
			mode.name.c_str()
		);
	}
	mode.has_checkpoint_callback = true;
	return 0;
}

int DriverOnFinish(lua_State *L) {
	auto *driver = CheckDriver(L);
	if (!lua_isfunction(L, 2)) {
		return luaL_error(L, "behavior_bad_setter: driver callback must be a function");
	}
	BehaviorMultiplayerMode &mode = DriverMode(driver);
	if (mode.has_finish_callback) {
		return luaL_error(
			L,
			"behavior_duplicate_callback: multiplayer mode '%s' already has driver finish callback",
			mode.name.c_str()
		);
	}
	mode.has_finish_callback = true;
	return 0;
}

int UseDriver(lua_State *L, const char *driver_name) {
	auto *handle = CheckMode(L);
	BehaviorMultiplayerMode &mode =
		handle->run->behavior->modes[handle->behavior_index];
	if (!mode.driver.empty() || mode.has_tick) {
		return luaL_error(
			L,
			"behavior_driver_conflict: multiplayer mode '%s' already has a driver or on_tick",
			mode.name.c_str()
		);
	}
	mode.driver = driver_name;
	void *memory = lua_newuserdatauv(L, sizeof(DriverHandle), 0);
	auto *driver = new (memory) DriverHandle;
	driver->run = handle->run;
	driver->behavior_index = handle->behavior_index;
	luaL_setmetatable(L, kDriverMetatable);
	return 1;
}

int UseCheckpointRace(lua_State *L) {
	return UseDriver(L, "checkpoint_race");
}

int UseTimedRace(lua_State *L) {
	return UseDriver(L, "timed_race");
}

int RegisterMultiplayerMode(lua_State *L) {
	auto *run = static_cast<RunState *>(lua_touserdata(L, lua_upvalueindex(1)));
	if (run == nullptr || !run->in_start) {
		return luaL_error(
			L,
			"behavior_outside_start: register_multiplayer_mode is only available in mod:start"
		);
	}
	std::size_t length = 0;
	const char *raw_name = luaL_checklstring(L, 2, &length);
	const std::string name(raw_name, length);
	const auto mode = std::find_if(
		run->schema->modes.begin(),
		run->schema->modes.end(),
		[&](const MultiplayerModeSchema &candidate) { return candidate.name == name; }
	);
	if (mode == run->schema->modes.end()) {
		return luaL_error(
			L,
			"behavior_unknown_multiplayer_mode: '%s' is not declared by mod:init",
			name.c_str()
		);
	}
	if (!run->registered_modes.insert(name).second) {
		return luaL_error(
			L,
			"behavior_duplicate_registration: multiplayer mode '%s' is already registered",
			name.c_str()
		);
	}
	BehaviorMultiplayerMode behavior_mode;
	behavior_mode.name = name;
	run->behavior->modes.push_back(std::move(behavior_mode));
	void *memory = lua_newuserdatauv(L, sizeof(ModeHandle), 0);
	auto *handle = new (memory) ModeHandle;
	handle->run = run;
	handle->behavior_index = run->behavior->modes.size() - 1;
	handle->schema_index =
		static_cast<std::size_t>(mode - run->schema->modes.begin());
	luaL_setmetatable(L, kModeMetatable);
	return 1;
}

void CreateMetatables(lua_State *L) {
	luaL_newmetatable(L, kObjectTypeMetatable);
	lua_newtable(L);
	SetFunction(L, -1, "set_model", SetModel);
	SetFunction(L, -1, "set_height", SetHeight);
	SetFunction(L, -1, "set_scale", SetScale);
	SetFunction(L, -1, "set_label", SetLabel);
	SetFunction(L, -1, "on_create", OnCreate);
	SetFunction(L, -1, "on_tick", OnTick);
	SetFunction(L, -1, "on_damage", OnDamage);
	SetFunction(L, -1, "on_destroy", OnDestroy);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);

	luaL_newmetatable(L, kModeMetatable);
	lua_newtable(L);
	SetFunction(L, -1, "set_title", SetTitle);
	SetFunction(L, -1, "set_setting_default", SetSettingDefault);
	SetFunction(L, -1, "on_start", ModeOnStart);
	SetFunction(L, -1, "on_tick", ModeOnTick);
	SetFunction(L, -1, "on_finish", ModeOnFinish);
	SetFunction(L, -1, "on_host_start", ModeOnHostStart);
	SetFunction(L, -1, "finish", ModeFinish);
	SetFunction(L, -1, "use_checkpoint_race", UseCheckpointRace);
	SetFunction(L, -1, "use_timed_race", UseTimedRace);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);

	luaL_newmetatable(L, kDriverMetatable);
	lua_newtable(L);
	SetFunction(L, -1, "set_pass_radius", DriverSetPassRadius);
	SetFunction(L, -1, "set_spawn_radius", DriverSetSpawnRadius);
	SetFunction(L, -1, "set_spawn_ring_slots", DriverSetSpawnRingSlots);
	SetFunction(L, -1, "set_progress_field", DriverSetProgressField);
	SetFunction(L, -1, "set_timer_field", DriverSetTimerField);
	SetFunction(L, -1, "set_checkpoint_model", DriverSetModel);
	SetFunction(L, -1, "set_checkpoint_scale", DriverSetScale);
	SetFunction(L, -1, "set_start_message", DriverSetMessage);
	SetFunction(L, -1, "on_checkpoint", DriverOnCheckpoint);
	SetFunction(L, -1, "on_finish", DriverOnFinish);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);
}

bool Fail(const std::string &message, std::string *error) {
	if (error != nullptr) {
		*error = message;
	}
	return false;
}

bool ModeHasSlot(const MultiplayerModeSchema &mode, std::string_view slot) {
	return std::any_of(
		mode.slots.begin(),
		mode.slots.end(),
		[&](const ObjectTypeSlot &candidate) { return candidate.slot == slot; }
	);
}

bool ModeHasSetting(const MultiplayerModeSchema &mode, std::string_view setting) {
	return std::any_of(
		mode.settings.begin(),
		mode.settings.end(),
		[&](const SettingSchema &candidate) { return candidate.name == setting; }
	);
}

bool ValidateDriverRequirements(
	const MultiplayerModeSchema &schema_mode,
	const BehaviorMultiplayerMode &behavior_mode,
	std::string *error
) {
	if (behavior_mode.driver.empty()) {
		return true;
	}
	const std::string prefix =
		"behavior_missing";
	if (behavior_mode.driver == "checkpoint_race") {
		if (!ModeHasSlot(schema_mode, "checkpoint") || !ModeHasSlot(schema_mode, "progress")) {
			return Fail(
				prefix + "_slot: '" + schema_mode.name +
					"' driver checkpoint_race requires checkpoint and progress slots",
				error
			);
		}
		if (!ModeHasSetting(schema_mode, "checkpoints_number")) {
			return Fail(
				prefix + "_setting: '" + schema_mode.name +
					"' driver checkpoint_race requires checkpoints_number",
				error
			);
		}
		if (!behavior_mode.has_progress_field) {
			return Fail(
				prefix + "_setter: '" + schema_mode.name +
					"' driver checkpoint_race requires set_progress_field",
				error
			);
		}
		return true;
	}
	if (behavior_mode.driver == "timed_race") {
		if (!ModeHasSlot(schema_mode, "checkpoint") || !ModeHasSlot(schema_mode, "timer")) {
			return Fail(
				prefix + "_slot: '" + schema_mode.name +
					"' driver timed_race requires checkpoint and timer slots",
				error
			);
		}
		if (!ModeHasSetting(schema_mode, "time_limit_seconds")) {
			return Fail(
				prefix + "_setting: '" + schema_mode.name +
					"' driver timed_race requires time_limit_seconds",
				error
			);
		}
		if (!behavior_mode.has_timer_field) {
			return Fail(
				prefix + "_setter: '" + schema_mode.name +
					"' driver timed_race requires set_timer_field",
				error
			);
		}
		return true;
	}
	return Fail(
		"behavior_bad_setter: unknown driver '" + behavior_mode.driver + "'",
		error
	);
}

} // namespace

bool RunModBehaviorSandbox(
	const std::filesystem::path &main_lua,
	const CompiledModSchema &schema,
	CompiledModBehavior *behavior,
	std::string *error
) {
	if (behavior == nullptr) {
		return Fail("mod_behavior: behavior output is null", error);
	}
	*behavior = CompiledModBehavior{};
	if (error != nullptr) {
		error->clear();
	}

	ModSandboxState sandbox;
	lua_State *L = NewModSandboxState(&sandbox);
	if (L == nullptr) {
		return Fail("mod_behavior: cannot create Lua state", error);
	}
	OpenSandbox(L);
	CreateMetatables(L);

	RunState run;
	run.schema = &schema;
	run.behavior = behavior;

	lua_newtable(L);
	const int mod_arg = lua_gettop(L);
	if (luaL_loadfile(L, main_lua.string().c_str()) != LUA_OK) {
		const std::string message = lua_tostring(L, -1);
		lua_close(L);
		return Fail("mod_behavior: " + message, error);
	}
	lua_pushvalue(L, mod_arg);
	BeginModSandboxPhase(L, &sandbox, kModChunkInstructionBudget);
	if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
		const std::string message = lua_tostring(L, -1);
		lua_close(L);
		return Fail("mod_behavior: " + message, error);
	}
	if (!lua_istable(L, -1)) {
		lua_close(L);
		return Fail("manifest_bad_module: main.lua must return a table", error);
	}
	const int module = lua_gettop(L);

	lua_getfield(L, module, "on_stop");
	if (lua_isnil(L, -1)) {
		behavior->has_stop = false;
	} else if (!lua_isfunction(L, -1)) {
		lua_close(L);
		return Fail("mod_behavior: mod:on_stop must be a function", error);
	} else {
		behavior->has_stop = true;
	}
	lua_pop(L, 1);

	lua_getfield(L, module, "start");
	if (lua_isnil(L, -1)) {
		lua_close(L);
		return true;
	}
	if (!lua_isfunction(L, -1)) {
		lua_close(L);
		return Fail("mod_behavior: mod:start must be a function", error);
	}
	behavior->has_start = true;
	const int start = lua_gettop(L);
	int start_line = 1;
	{
		lua_Debug frame;
		lua_pushvalue(L, start);
		if (lua_getinfo(L, ">S", &frame) != 0 && frame.linedefined > 0) {
			start_line = frame.linedefined;
		}
	}
	const auto at_start = [&](const std::string &message) {
		return main_lua.generic_string() + ":" + std::to_string(start_line) + ": " + message;
	};

	// `mod:start` refers to the module's own local `mod` table, not to `self`.
	// Install registration functions on that table only for the duration of the
	// call, using rawset so a module metatable cannot intercept them.
	lua_pushliteral(L, "register_object_type");
	lua_pushlightuserdata(L, &run);
	lua_pushcclosure(L, RegisterObjectType, 1);
	lua_rawset(L, module);
	lua_pushliteral(L, "register_multiplayer_mode");
	lua_pushlightuserdata(L, &run);
	lua_pushcclosure(L, RegisterMultiplayerMode, 1);
	lua_rawset(L, module);

	PushValidationContext(L, &run);
	const int ctx = lua_gettop(L);

	run.in_start = true;
	lua_pushvalue(L, start);
	lua_pushvalue(L, module);
	lua_pushvalue(L, ctx);
	BeginModSandboxPhase(L, &sandbox, kModStartInstructionBudget);
	if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
		const std::string message = lua_tostring(L, -1);
		lua_close(L);
		return Fail("mod_behavior: " + message, error);
	}
	run.in_start = false;

	lua_pushliteral(L, "register_object_type");
	lua_pushnil(L);
	lua_rawset(L, module);
	lua_pushliteral(L, "register_multiplayer_mode");
	lua_pushnil(L);
	lua_rawset(L, module);

	for (const MultiplayerModeSchema &schema_mode : schema.modes) {
		const auto mode = std::find_if(
			behavior->modes.begin(),
			behavior->modes.end(),
			[&](const BehaviorMultiplayerMode &candidate) {
				return candidate.name == schema_mode.name;
			}
		);
		if (mode == behavior->modes.end()) {
			lua_close(L);
			return Fail(
				at_start(
					"behavior_unregistered_multiplayer_mode: '" + schema_mode.name +
					"' is not registered in mod:start"
				),
				error
			);
		}
		for (const SettingSchema &setting : schema_mode.settings) {
			const auto value = std::find_if(
				mode->setting_defaults.begin(),
				mode->setting_defaults.end(),
				[&](const BehaviorSettingDefault &candidate) {
					return candidate.name == setting.name && candidate.is_set;
				}
			);
			if (value == mode->setting_defaults.end()) {
				lua_close(L);
				return Fail(
					at_start(
						"behavior_missing_setting_default: '" + schema_mode.name +
						"' setting '" + setting.name + "' has no default"
					),
					error
				);
			}
		}
		std::string driver_error;
		if (!ValidateDriverRequirements(schema_mode, *mode, &driver_error)) {
			lua_close(L);
			return Fail(at_start(driver_error), error);
		}
	}

	lua_close(L);
	return true;
}

} // namespace vangers::script
