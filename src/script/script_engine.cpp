#include "script_engine.h"

#include "core/rng.h"
#include "mod_limits.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace vangers::script {
namespace {

struct EngineState {
	lua_State *L = nullptr;
	ScriptLimits limits;
	ScriptStats stats;
	bool initialized = false;
	bool executing = false;
	bool wall_clock_active = false;
	std::chrono::steady_clock::time_point call_deadline;
	std::uint64_t current_instructions = 0;
	std::uint64_t active_instruction_budget = 0;
	std::uint64_t tick = 0;

	struct Subscription {
		int reference = LUA_NOREF;
		std::string name;
		std::string owner;
	};

	std::unordered_map<std::string, std::vector<Subscription>> subscriptions;

	struct Timer {
		std::uint64_t next_tick = 0;
		std::uint64_t interval = 0;
		int reference = LUA_NOREF;
		bool repeating = false;
		std::string name;
	};

	struct PendingTimer {
		std::uint64_t next_tick = 0;
		std::uint64_t interval = 0;
		bool repeating = false;
	};

	std::unordered_map<int, Timer> timers;
	// Owners are kept in a side map instead of inside Timer so a Lua error
	// longjmp from pcall never skips a non-trivial member destructor in the
	// timer record (MSVC Release stack corruption).
	std::unordered_map<int, std::string> timer_owners;
	std::unordered_map<std::string, PendingTimer> pending_timers;
	int next_timer_id = 1;

	std::unordered_map<std::string, std::uint32_t> rng_streams;
	std::unordered_map<std::string, std::uint32_t> legacy_rng_streams;
	std::unordered_map<std::string, std::string> rng_stream_owners;
	std::unordered_map<std::string, std::string> legacy_rng_stream_owners;
	std::map<std::string, std::uint64_t> source_files;

	// Current module owner while a module chunk or callback runs. Empty for
	// host scripts loaded with Load()/LoadFile().
	std::string current_owner;
	std::unordered_map<std::string, int> module_envs;
	std::unordered_map<std::string, int> module_values;
	std::vector<EffectRequest> effect_requests;
	std::vector<AudioRequest> audio_requests;
	std::function<void(std::string_view)> log_callback;
};

constexpr std::uint64_t kFnvOffset = 1469598103934665603ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

std::uint64_t HashSource(std::string_view data) {
	std::uint64_t hash = kFnvOffset;
	for (unsigned char byte : data) {
		hash ^= byte;
		hash *= kFnvPrime;
	}
	return hash;
}

void RecordSourceFile(EngineState *state, std::string_view path, std::string_view data) {
	if (state == nullptr) {
		return;
	}
	std::string combined;
	combined.reserve(path.size() + 1 + data.size());
	combined.append(path);
	combined.push_back('\0');
	combined.append(data);
	state->source_files[std::string(path)] = HashSource(combined);
}

EngineState *StateFromLua(lua_State *L) {
	return *static_cast<EngineState **>(lua_getextraspace(L));
}

const char *const SAVE_REGISTRY_KEY = "vangers.save.state";

void PushSaveTable(lua_State *L) {
	luaL_getsubtable(L, LUA_REGISTRYINDEX, SAVE_REGISTRY_KEY);
}

void *ScriptAllocator(void *ud, void *ptr, std::size_t osize, std::size_t nsize) {
	auto *state = static_cast<EngineState *>(ud);
	if (state == nullptr) {
		return nullptr;
	}

	if (nsize == 0) {
		const std::size_t released = std::min(osize, state->stats.memory_used);
		state->stats.memory_used -= released;
		std::free(ptr);
		return nullptr;
	}

	std::size_t base = state->stats.memory_used;
	if (ptr != nullptr) {
		base = (state->stats.memory_used >= osize) ? state->stats.memory_used - osize : 0;
	}

	if (nsize > state->limits.memory_bytes || base > state->limits.memory_bytes - nsize) {
		return nullptr;
	}

	void *next = std::realloc(ptr, nsize);
	if (next == nullptr) {
		return nullptr;
	}

	state->stats.memory_used = base + nsize;
	state->stats.memory_peak = std::max(state->stats.memory_peak, state->stats.memory_used);
	return next;
}

int Traceback(lua_State *L) {
	const char *message = lua_tostring(L, 1);
	if (message == nullptr) {
		if (luaL_callmeta(L, 1, "__tostring") && lua_type(L, -1) == LUA_TSTRING) {
			message = lua_tostring(L, -1);
		} else {
			message = lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
		}
	}
	luaL_traceback(L, L, message, 1);
	return 1;
}

void InstructionHook(lua_State *L, lua_Debug *debug) {
	(void)debug;
	EngineState *state = StateFromLua(L);
	if (state == nullptr || !state->executing) {
		return;
	}
	if (state->wall_clock_active && std::chrono::steady_clock::now() > state->call_deadline) {
		luaL_error(L, "script_budget: script wall-clock budget exceeded");
	}
	const std::uint64_t budget = state->active_instruction_budget > 0
									 ? state->active_instruction_budget
									 : state->limits.instruction_budget;
	if (budget == 0) {
		return;
	}

	const std::uint64_t interval =
		static_cast<std::uint64_t>(std::max(1, state->limits.instruction_check_interval));
	state->current_instructions += interval;
	state->stats.instructions += interval;

	if (state->current_instructions > budget) {
		luaL_error(L, "script_budget: script instruction budget exceeded");
	}
}

int ModuleEnvIndex(lua_State *L) {
	if (lua_type(L, 2) == LUA_TSTRING) {
		const char *key = lua_tostring(L, 2);
		if (key != nullptr && std::strcmp(key, "vangers") == 0) {
			lua_pushnil(L);
			return 1;
		}
	}
	lua_pushvalue(L, lua_upvalueindex(1));
	lua_pushvalue(L, 2);
	lua_gettable(L, -2);
	lua_remove(L, -2);
	return 1;
}

int HostLog(lua_State *L) {
	const int count = lua_gettop(L);
	std::string message;
	for (int i = 1; i <= count; ++i) {
		if (i > 1) {
			message.push_back('\t');
		}
		std::size_t length = 0;
		const char *value = luaL_tolstring(L, i, &length);
		if (value != nullptr) {
			message.append(value, length);
		}
		lua_pop(L, 1);
	}
	auto *state = StateFromLua(L);
	if (state != nullptr && state->log_callback) {
		state->log_callback(message);
	} else {
		std::fprintf(stderr, "[lua] %s\n", message.c_str());
	}
	return 0;
}

int ReadOnlyTableNewIndex(lua_State *L) {
	return luaL_error(L, "ctx_read_only: vangers.mods is read-only");
}

int VangersNewIndex(lua_State *L) {
	return luaL_error(L, "ctx_read_only: vangers is read-only");
}

int HostDiagnostics(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(state->stats.memory_used));
	lua_setfield(L, -2, "memory_used");
	lua_pushinteger(L, static_cast<lua_Integer>(state->stats.memory_peak));
	lua_setfield(L, -2, "memory_peak");
	lua_pushinteger(L, static_cast<lua_Integer>(state->stats.instructions));
	lua_setfield(L, -2, "instructions");
	lua_pushinteger(L, static_cast<lua_Integer>(state->stats.calls));
	lua_setfield(L, -2, "calls");
	lua_pushinteger(L, static_cast<lua_Integer>(state->stats.errors));
	lua_setfield(L, -2, "errors");
	lua_pushinteger(L, static_cast<lua_Integer>(state->limits.memory_bytes));
	lua_setfield(L, -2, "memory_limit");
	lua_pushinteger(L, static_cast<lua_Integer>(state->limits.instruction_budget));
	lua_setfield(L, -2, "instruction_budget");
	return 1;
}

// Development console: evaluates one chunk in the existing sandbox and returns
// its first result. The regular instruction hook still applies.
int HostDiagnosticsEval(lua_State *L) {
	std::size_t length = 0;
	const char *chunk = luaL_checklstring(L, 1, &length);
	if (luaL_loadbuffer(L, chunk, length, "=console") != LUA_OK) {
		return lua_error(L);
	}
	if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
		return lua_error(L);
	}
	return 1;
}

int EventOn(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	luaL_checktype(L, 2, LUA_TFUNCTION);

	const char *raw_subscription_name = nullptr;
	std::size_t subscription_name_length = 0;
	if (lua_gettop(L) >= 3 && !lua_isnil(L, 3)) {
		raw_subscription_name = luaL_checklstring(L, 3, &subscription_name_length);
		if (subscription_name_length == 0 || subscription_name_length > 64 ||
			std::memchr(raw_subscription_name, '\0', subscription_name_length) != nullptr) {
			return luaL_error(L, "subscription name must be 1..64 bytes without NUL");
		}
		bool duplicate = false;
		for (const auto &entry : state->subscriptions) {
			for (const EngineState::Subscription &subscription : entry.second) {
				if (subscription.name.size() == subscription_name_length &&
					std::memcmp(
						subscription.name.data(), raw_subscription_name, subscription_name_length
					) == 0) {
					duplicate = true;
					break;
				}
			}
			if (duplicate) {
				break;
			}
		}
		if (duplicate) {
			return luaL_error(L, "subscription name already exists");
		}
	}

	if (!state->current_owner.empty()) {
		std::size_t owned = 0;
		for (const auto &entry : state->subscriptions) {
			for (const EngineState::Subscription &subscription : entry.second) {
				if (subscription.owner == state->current_owner) {
					++owned;
				}
			}
		}
		if (owned >= kMaxRuntimeSubscriptionsPerMod) {
			return luaL_error(
				L,
				"limit_exceeded: too many event subscriptions for mod (max %d)",
				static_cast<int>(kMaxRuntimeSubscriptionsPerMod)
			);
		}
	}

	lua_pushvalue(L, 2);
	const int reference = luaL_ref(L, LUA_REGISTRYINDEX);

	std::string subscription_name;
	if (raw_subscription_name != nullptr) {
		subscription_name.assign(raw_subscription_name, subscription_name_length);
	}
	state->subscriptions[std::string(name, length)].push_back(
		EngineState::Subscription{reference, std::move(subscription_name), state->current_owner}
	);
	return 0;
}

int EventClear(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	if (lua_gettop(L) == 0) {
		for (auto &entry : state->subscriptions) {
			for (EngineState::Subscription &subscription : entry.second) {
				luaL_unref(L, LUA_REGISTRYINDEX, subscription.reference);
			}
		}
		state->subscriptions.clear();
		return 0;
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const auto found = state->subscriptions.find(std::string(name, length));
	if (found != state->subscriptions.end()) {
		for (EngineState::Subscription &subscription : found->second) {
			luaL_unref(L, LUA_REGISTRYINDEX, subscription.reference);
		}
		state->subscriptions.erase(found);
	}
	return 0;
}

int AddTimer(lua_State *L, bool repeating) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	lua_Integer delay = luaL_checkinteger(L, 1);
	if (delay < 0) {
		return luaL_error(L, "timer delay must not be negative");
	}
	luaL_checktype(L, 2, LUA_TFUNCTION);

	const char *raw_timer_name = nullptr;
	std::size_t timer_name_length = 0;
	if (lua_gettop(L) >= 3 && !lua_isnil(L, 3)) {
		raw_timer_name = luaL_checklstring(L, 3, &timer_name_length);
		if (timer_name_length == 0 || timer_name_length > 64 ||
			std::memchr(raw_timer_name, '\0', timer_name_length) != nullptr) {
			return luaL_error(L, "timer name must be 1..64 bytes without NUL");
		}
		bool duplicate = false;
		for (const auto &entry : state->timers) {
			if (entry.second.name.size() == timer_name_length &&
				std::memcmp(entry.second.name.data(), raw_timer_name, timer_name_length) == 0) {
				duplicate = true;
				break;
			}
		}
		if (duplicate) {
			return luaL_error(L, "timer name already exists");
		}
	}

	if (!state->current_owner.empty()) {
		std::size_t owned = 0;
		for (const auto &entry : state->timer_owners) {
			if (entry.second == state->current_owner) {
				++owned;
			}
		}
		if (owned >= kMaxRuntimeTimersPerMod) {
			return luaL_error(
				L,
				"limit_exceeded: too many timers for mod (max %d)",
				static_cast<int>(kMaxRuntimeTimersPerMod)
			);
		}
	}

	lua_pushvalue(L, 2);
	const int reference = luaL_ref(L, LUA_REGISTRYINDEX);

	int id = state->next_timer_id++;
	if (id < 1) {
		state->next_timer_id = 1;
		id = state->next_timer_id++;
	}

	EngineState::Timer timer;
	timer.next_tick = state->tick + static_cast<std::uint64_t>(delay);
	timer.interval = static_cast<std::uint64_t>(delay);
	timer.reference = reference;
	timer.repeating = repeating;
	if (raw_timer_name != nullptr) {
		timer.name.assign(raw_timer_name, timer_name_length);
	}
	if (!timer.name.empty()) {
		const auto pending = state->pending_timers.find(timer.name);
		if (pending != state->pending_timers.end()) {
			timer.next_tick = pending->second.next_tick;
			timer.interval = pending->second.interval;
			timer.repeating = pending->second.repeating;
			state->pending_timers.erase(pending);
		}
	}
	state->timers.emplace(id, timer);
	if (!state->current_owner.empty()) {
		state->timer_owners[id] = state->current_owner;
	}

	lua_pushinteger(L, id);
	return 1;
}

int TimerAfter(lua_State *L) {
	return AddTimer(L, false);
}

int TimerEvery(lua_State *L) {
	return AddTimer(L, true);
}

int TimerCancel(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	const int id = static_cast<int>(luaL_checkinteger(L, 1));
	const auto found = state->timers.find(id);
	if (found != state->timers.end()) {
		luaL_unref(L, LUA_REGISTRYINDEX, found->second.reference);
		state->timers.erase(found);
		state->timer_owners.erase(id);
	}
	return 0;
}

int PushRequestError(lua_State *L, const char *message) {
	lua_pushnil(L);
	lua_pushstring(L, message);
	return 2;
}

bool IsEffectKind(std::string_view kind) {
	return kind == "effect" || kind == "deform" || kind == "crater";
}

bool IsEffectPlacement(std::string_view placement) {
	return placement.empty() || placement == "none" || placement == "center" || placement == "up" ||
		   placement == "down";
}

int LuaFxRequest(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	constexpr std::size_t kMaxEffectRequests = 64;
	constexpr int kMaxCoordinate = 1000000;
	constexpr int kMaxPower = 0x7fffffff;
	constexpr int kMaxEffectId = 255;

	if (state->effect_requests.size() >= kMaxEffectRequests) {
		return PushRequestError(L, "effect request queue is full");
	}
	if (lua_type(L, 1) != LUA_TSTRING) {
		return PushRequestError(L, "effect kind must be a string");
	}
	std::size_t kind_length = 0;
	const char *kind = lua_tolstring(L, 1, &kind_length);
	const std::string_view kind_view(kind, kind_length);
	if (!IsEffectKind(kind_view)) {
		return PushRequestError(L, "unknown effect kind");
	}
	if (lua_type(L, 2) != LUA_TSTRING) {
		return PushRequestError(L, "effect name must be a string");
	}
	std::size_t name_length = 0;
	const char *name = lua_tolstring(L, 2, &name_length);
	if (name_length == 0 || name_length > 64) {
		return PushRequestError(L, "effect name must be 1..64 bytes");
	}

	EffectRequest request;
	request.kind.assign(kind, kind_length);
	request.name.assign(name, name_length);
	if (!lua_isnoneornil(L, 3)) {
		if (!lua_istable(L, 3)) {
			return PushRequestError(L, "effect options must be a table");
		}
		lua_getfield(L, 3, "x");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TNUMBER || lua_isinteger(L, -1) == 0) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect x must be an integer");
			}
			const lua_Integer x = lua_tointeger(L, -1);
			if (x < -kMaxCoordinate || x > kMaxCoordinate) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect x is out of range");
			}
			request.x = static_cast<int>(x);
		}
		lua_pop(L, 1);

		lua_getfield(L, 3, "y");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TNUMBER || lua_isinteger(L, -1) == 0) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect y must be an integer");
			}
			const lua_Integer y = lua_tointeger(L, -1);
			if (y < -kMaxCoordinate || y > kMaxCoordinate) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect y is out of range");
			}
			request.y = static_cast<int>(y);
		}
		lua_pop(L, 1);

		lua_getfield(L, 3, "power");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TNUMBER || lua_isinteger(L, -1) == 0) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect power must be an integer");
			}
			const lua_Integer power = lua_tointeger(L, -1);
			if (power < 0 || power > kMaxPower) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect power is out of range");
			}
			request.power = static_cast<int>(power);
		}
		lua_pop(L, 1);

		lua_getfield(L, 3, "effect_id");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TNUMBER || lua_isinteger(L, -1) == 0) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect id must be an integer");
			}
			const lua_Integer id = lua_tointeger(L, -1);
			if (id < 0 || id > kMaxEffectId) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect id is out of range");
			}
			request.effect_id = static_cast<int>(id);
		}
		lua_pop(L, 1);

		lua_getfield(L, 3, "placement");
		if (!lua_isnil(L, -1)) {
			if (lua_type(L, -1) != LUA_TSTRING) {
				lua_pop(L, 1);
				return PushRequestError(L, "effect placement must be a string");
			}
			std::size_t placement_length = 0;
			const char *placement = lua_tolstring(L, -1, &placement_length);
			if (!IsEffectPlacement(std::string_view(placement, placement_length))) {
				lua_pop(L, 1);
				return PushRequestError(L, "unknown effect placement");
			}
			request.placement.assign(placement, placement_length);
		}
		lua_pop(L, 1);
	}

	state->effect_requests.push_back(std::move(request));
	lua_pushinteger(L, static_cast<lua_Integer>(state->effect_requests.size()));
	return 1;
}

int LuaFxPending(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	lua_newtable(L);
	lua_Integer position = 1;
	for (const EffectRequest &request : state->effect_requests) {
		lua_newtable(L);
		lua_pushlstring(L, request.kind.data(), request.kind.size());
		lua_setfield(L, -2, "kind");
		lua_pushlstring(L, request.name.data(), request.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, request.x);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, request.y);
		lua_setfield(L, -2, "y");
		lua_pushinteger(L, request.power);
		lua_setfield(L, -2, "power");
		lua_pushinteger(L, request.effect_id);
		lua_setfield(L, -2, "effect_id");
		lua_pushlstring(L, request.placement.data(), request.placement.size());
		lua_setfield(L, -2, "placement");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaFxClear(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	state->effect_requests.clear();
	return 0;
}

int LuaAudioRequest(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	constexpr std::size_t kMaxAudioRequests = 32;
	constexpr int kMaxAudioDistance = 1000000;

	if (state->audio_requests.size() >= kMaxAudioRequests) {
		return PushRequestError(L, "audio request queue is full");
	}
	if (lua_type(L, 1) != LUA_TSTRING) {
		return PushRequestError(L, "audio name must be a string");
	}
	std::size_t name_length = 0;
	const char *name = lua_tolstring(L, 1, &name_length);
	if (name_length == 0 || name_length > 64) {
		return PushRequestError(L, "audio name must be 1..64 bytes");
	}
	const lua_Integer distance = lua_gettop(L) >= 2 ? luaL_checkinteger(L, 2) : 0;
	if (distance < 0 || distance > kMaxAudioDistance) {
		return PushRequestError(L, "audio distance is out of range");
	}

	AudioRequest request;
	request.name.assign(name, name_length);
	request.distance = static_cast<int>(distance);
	request.kind = AudioRequestKind::Effect;
	state->audio_requests.push_back(std::move(request));
	lua_pushinteger(L, static_cast<lua_Integer>(state->audio_requests.size()));
	return 1;
}

int LuaAudioMusic(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	constexpr std::size_t kMaxAudioRequests = 32;

	if (state->audio_requests.size() >= kMaxAudioRequests) {
		return PushRequestError(L, "audio request queue is full");
	}
	if (lua_type(L, 1) != LUA_TSTRING) {
		return PushRequestError(L, "music name must be a string");
	}
	std::size_t name_length = 0;
	const char *name = lua_tolstring(L, 1, &name_length);
	if (name_length == 0 || name_length > 64) {
		return PushRequestError(L, "music name must be 1..64 bytes");
	}
	AudioRequest request;
	request.name.assign(name, name_length);
	request.kind = AudioRequestKind::Music;
	state->audio_requests.push_back(std::move(request));
	lua_pushinteger(L, static_cast<lua_Integer>(state->audio_requests.size()));
	return 1;
}

int LuaAudioPending(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	lua_newtable(L);
	lua_Integer position = 1;
	for (const AudioRequest &request : state->audio_requests) {
		lua_newtable(L);
		lua_pushlstring(L, request.name.data(), request.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, request.distance);
		lua_setfield(L, -2, "distance");
		lua_pushstring(L, request.kind == AudioRequestKind::Music ? "music" : "effect");
		lua_setfield(L, -2, "kind");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaAudioClear(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	state->audio_requests.clear();
	return 0;
}

std::uint32_t &RandomStream(
	lua_State *L,
	EngineState *state,
	const char *name,
	std::size_t length
) {
	const std::string key(name, length);
	auto found = state->rng_streams.find(key);
	if (found == state->rng_streams.end()) {
		if (!state->current_owner.empty()) {
			std::size_t owned = 0;
			for (const auto &entry : state->rng_stream_owners) {
				if (entry.second == state->current_owner) {
					++owned;
				}
			}
			for (const auto &entry : state->legacy_rng_stream_owners) {
				if (entry.second == state->current_owner) {
					++owned;
				}
			}
			if (owned >= kMaxRuntimeRngStreamsPerMod) {
				luaL_error(
					L,
					"limit_exceeded: too many rng streams for mod (max %d)",
					static_cast<int>(kMaxRuntimeRngStreamsPerMod)
				);
			}
		}
		const auto inserted =
			state->rng_streams.emplace(key, vangers::core::RandomSeedForName(key));
		found = inserted.first;
		state->rng_stream_owners[key] = state->current_owner;
	}
	return found->second;
}

int RngInt(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const lua_Integer limit = luaL_checkinteger(L, 2);
	if (limit <= 0) {
		return luaL_error(L, "rng.int limit must be positive");
	}

	std::uint32_t &stream = RandomStream(L, state, name, length);
	const std::uint32_t value = vangers::core::NextRandom(stream);
	lua_pushinteger(L, static_cast<lua_Integer>(value) % limit);
	return 1;
}

int RngFloat(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	std::uint32_t &stream = RandomStream(L, state, name, length);
	const std::uint32_t value = vangers::core::NextRandom(stream);
	lua_pushnumber(L, static_cast<lua_Number>(value) / 4294967296.0);
	return 1;
}

int RngSeed(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const lua_Integer seed = luaL_checkinteger(L, 2);
	std::uint32_t &stream = RandomStream(L, state, name, length);
	stream = static_cast<std::uint32_t>(seed);
	if (stream == 0) {
		stream = 0x9E3779B9u;
	}
	return 0;
}

int RngGetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	std::uint32_t &stream = RandomStream(L, state, name, length);
	lua_pushinteger(L, static_cast<lua_Integer>(stream));
	return 1;
}

int RngSetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const lua_Integer value = luaL_checkinteger(L, 2);
	std::uint32_t &stream = RandomStream(L, state, name, length);
	stream = static_cast<std::uint32_t>(value);
	if (stream == 0) {
		stream = 0x9E3779B9u;
	}
	return 0;
}

std::uint32_t &StreamFromUpvalue(lua_State *L, EngineState *state) {
	std::size_t length = 0;
	const char *name = lua_tolstring(L, lua_upvalueindex(1), &length);
	if (name == nullptr) {
		luaL_error(L, "rng stream name is unavailable");
	}
	return RandomStream(L, state, name, length);
}

int RngStreamInt(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	const lua_Integer limit = luaL_checkinteger(L, 2);
	if (limit <= 0) {
		return luaL_error(L, "rng.int limit must be positive");
	}
	std::uint32_t &stream = StreamFromUpvalue(L, state);
	const std::uint32_t value = vangers::core::NextRandom(stream);
	lua_pushinteger(L, static_cast<lua_Integer>(value) % limit);
	return 1;
}

int RngStreamFloat(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::uint32_t &stream = StreamFromUpvalue(L, state);
	const std::uint32_t value = vangers::core::NextRandom(stream);
	lua_pushnumber(L, static_cast<lua_Number>(value) / 4294967296.0);
	return 1;
}

int RngStreamSeed(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	const lua_Integer seed = luaL_checkinteger(L, 2);
	std::uint32_t &stream = StreamFromUpvalue(L, state);
	stream = static_cast<std::uint32_t>(seed);
	if (stream == 0) {
		stream = 0x9E3779B9u;
	}
	return 0;
}

int RngStreamGetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::uint32_t &stream = StreamFromUpvalue(L, state);
	lua_pushinteger(L, static_cast<lua_Integer>(stream));
	return 1;
}

int RngStreamSetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	const lua_Integer value = luaL_checkinteger(L, 2);
	std::uint32_t &stream = StreamFromUpvalue(L, state);
	stream = static_cast<std::uint32_t>(value);
	if (stream == 0) {
		stream = 0x9E3779B9u;
	}
	return 0;
}

int RngStream(lua_State *L) {
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);

	lua_newtable(L);

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngStreamInt, 1);
	lua_setfield(L, -2, "int");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngStreamFloat, 1);
	lua_setfield(L, -2, "float");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngStreamSeed, 1);
	lua_setfield(L, -2, "seed");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngStreamGetState, 1);
	lua_setfield(L, -2, "get_state");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngStreamSetState, 1);
	lua_setfield(L, -2, "set_state");

	return 1;
}

std::uint32_t &LegacyRandomStream(
	lua_State *L,
	EngineState *state,
	const char *name,
	std::size_t length
) {
	const std::string key(name, length);
	auto found = state->legacy_rng_streams.find(key);
	if (found == state->legacy_rng_streams.end()) {
		if (!state->current_owner.empty()) {
			std::size_t owned = 0;
			for (const auto &entry : state->rng_stream_owners) {
				if (entry.second == state->current_owner) {
					++owned;
				}
			}
			for (const auto &entry : state->legacy_rng_stream_owners) {
				if (entry.second == state->current_owner) {
					++owned;
				}
			}
			if (owned >= kMaxRuntimeRngStreamsPerMod) {
				luaL_error(
					L,
					"limit_exceeded: too many rng streams for mod (max %d)",
					static_cast<int>(kMaxRuntimeRngStreamsPerMod)
				);
			}
		}
		const auto inserted =
			state->legacy_rng_streams.emplace(key, vangers::core::LegacySeedForName(key));
		found = inserted.first;
		state->legacy_rng_stream_owners[key] = state->current_owner;
	}
	return found->second;
}

std::uint32_t &LegacyStreamFromUpvalue(lua_State *L, EngineState *state) {
	std::size_t length = 0;
	const char *name = lua_tolstring(L, lua_upvalueindex(1), &length);
	if (name == nullptr) {
		luaL_error(L, "legacy rng stream name is unavailable");
	}
	return LegacyRandomStream(L, state, name, length);
}

int RngLegacyInt(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const lua_Integer raw_limit = luaL_checkinteger(L, 2);
	if (raw_limit < 0 || raw_limit > 0xffffffffLL) {
		return luaL_error(L, "legacy rng limit must be 0..2^32-1");
	}
	std::uint32_t &stream = LegacyRandomStream(L, state, name, length);
	lua_pushinteger(
		L,
		static_cast<lua_Integer>(
			vangers::core::LegacyRandom(stream, static_cast<std::uint32_t>(raw_limit))
		)
	);
	return 1;
}

int RngLegacyFloat(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	std::uint32_t &stream = LegacyRandomStream(L, state, name, length);
	const std::uint32_t value = vangers::core::LegacyNextRandom(stream);
	lua_pushnumber(L, static_cast<lua_Number>(value) / 2147483648.0);
	return 1;
}

int RngLegacyGetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	std::uint32_t &stream = LegacyRandomStream(L, state, name, length);
	lua_pushinteger(L, static_cast<lua_Integer>(stream));
	return 1;
}

int RngLegacySetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 0 || value > 0xffffffffLL) {
		return luaL_error(L, "legacy rng state must be 0..2^32-1");
	}
	std::uint32_t &stream = LegacyRandomStream(L, state, name, length);
	stream = static_cast<std::uint32_t>(value);
	return 0;
}

int RngLegacyStreamInt(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	const lua_Integer raw_limit = luaL_checkinteger(L, 2);
	if (raw_limit < 0 || raw_limit > 0xffffffffLL) {
		return luaL_error(L, "legacy rng limit must be 0..2^32-1");
	}
	std::uint32_t &stream = LegacyStreamFromUpvalue(L, state);
	lua_pushinteger(
		L,
		static_cast<lua_Integer>(
			vangers::core::LegacyRandom(stream, static_cast<std::uint32_t>(raw_limit))
		)
	);
	return 1;
}

int RngLegacyStreamFloat(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::uint32_t &stream = LegacyStreamFromUpvalue(L, state);
	const std::uint32_t value = vangers::core::LegacyNextRandom(stream);
	lua_pushnumber(L, static_cast<lua_Number>(value) / 2147483648.0);
	return 1;
}

int RngLegacyStreamGetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	std::uint32_t &stream = LegacyStreamFromUpvalue(L, state);
	lua_pushinteger(L, static_cast<lua_Integer>(stream));
	return 1;
}

int RngLegacyStreamSetState(lua_State *L) {
	auto *state = StateFromLua(L);
	if (state == nullptr) {
		return luaL_error(L, "script state is unavailable");
	}
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 0 || value > 0xffffffffLL) {
		return luaL_error(L, "legacy rng state must be 0..2^32-1");
	}
	std::uint32_t &stream = LegacyStreamFromUpvalue(L, state);
	stream = static_cast<std::uint32_t>(value);
	return 0;
}

int RngLegacyStream(lua_State *L) {
	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);

	lua_newtable(L);

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngLegacyStreamInt, 1);
	lua_setfield(L, -2, "int");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngLegacyStreamFloat, 1);
	lua_setfield(L, -2, "float");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngLegacyStreamGetState, 1);
	lua_setfield(L, -2, "get_state");

	lua_pushlstring(L, name, length);
	lua_pushcclosure(L, RngLegacyStreamSetState, 1);
	lua_setfield(L, -2, "set_state");

	return 1;
}

int LuaSaveSet(lua_State *L) {
	std::size_t length = 0;
	const char *key = luaL_checklstring(L, 1, &length);
	luaL_checkany(L, 2);

	PushSaveTable(L);
	lua_pushlstring(L, key, length);
	lua_rawget(L, -2);
	const bool exists = !lua_isnil(L, -1);
	lua_pop(L, 1);
	if (!exists) {
		std::size_t count = 0;
		lua_pushnil(L);
		while (lua_next(L, -2) != 0) {
			lua_pop(L, 1);
			++count;
			if (count >= kMaxRuntimeSaveKeys) {
				lua_pop(L, 2);
				return luaL_error(
					L,
					"limit_exceeded: too many save keys (max %d)",
					static_cast<int>(kMaxRuntimeSaveKeys)
				);
			}
		}
	}
	lua_pushlstring(L, key, length);
	lua_pushvalue(L, 2);
	lua_settable(L, -3);
	lua_pop(L, 1);
	return 0;
}

int LuaSaveGet(lua_State *L) {
	std::size_t length = 0;
	const char *key = luaL_checklstring(L, 1, &length);

	PushSaveTable(L);
	lua_pushlstring(L, key, length);
	lua_gettable(L, -2);
	lua_remove(L, -2);
	return 1;
}

int LuaSaveClear(lua_State *L) {
	lua_newtable(L);
	lua_setfield(L, LUA_REGISTRYINDEX, SAVE_REGISTRY_KEY);
	return 0;
}

bool ReadTextFile(const std::string &path, std::string *data, std::string *error) {
	std::ifstream input(path, std::ios::binary);
	if (!input) {
		if (error != nullptr) {
			*error = "cannot open script file: " + path;
		}
		return false;
	}

	std::ostringstream buffer;
	buffer << input.rdbuf();
	if (input.bad()) {
		if (error != nullptr) {
			*error = "cannot read script file: " + path;
		}
		return false;
	}

	*data = buffer.str();

	// Scripts are authored as UTF-8; tolerate a BOM from Windows editors.
	if (data->size() >= 3 && static_cast<unsigned char>((*data)[0]) == 0xEF &&
		static_cast<unsigned char>((*data)[1]) == 0xBB &&
		static_cast<unsigned char>((*data)[2]) == 0xBF) {
		data->erase(0, 3);
	}
	return true;
}

void SetErrorFromStack(lua_State *L, std::string *error) {
	const char *message = lua_tostring(L, -1);
	if (error != nullptr) {
		*error = message != nullptr ? message : "unknown Lua error";
	}
	lua_pop(L, 1);
}

constexpr std::size_t MAX_STATE_STRING = 16u * 1024u * 1024u;
constexpr std::size_t MAX_STATE_TABLE_ENTRIES = 100000u;
constexpr int MAX_STATE_DEPTH = 32;

void AppendByte(std::string &data, std::uint8_t value) {
	data.push_back(static_cast<char>(value));
}

void AppendU32(std::string &data, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		AppendByte(data, static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFu));
	}
}

void AppendU64(std::string &data, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		AppendByte(data, static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFu));
	}
}

void AppendDouble(std::string &data, double value) {
	std::uint64_t bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	AppendU64(data, bits);
}

bool SerializeKey(lua_State *L, int index, std::string *data, std::string *error) {
	const int type = lua_type(L, index);
	if (type == LUA_TSTRING) {
		std::size_t length = 0;
		const char *value = lua_tolstring(L, index, &length);
		if (length > MAX_STATE_STRING) {
			if (error != nullptr) {
				*error = "script state string is too large";
			}
			return false;
		}
		AppendByte(*data, 'S');
		AppendU32(*data, static_cast<std::uint32_t>(length));
		data->append(value, length);
		return true;
	}
	if (type == LUA_TNUMBER && lua_isinteger(L, index)) {
		AppendByte(*data, 'I');
		AppendU64(*data, static_cast<std::uint64_t>(lua_tointeger(L, index)));
		return true;
	}

	if (error != nullptr) {
		*error = "script state tables may only use string or integer keys";
	}
	return false;
}

bool SerializeValue(
	lua_State *L,
	int index,
	std::string *data,
	int depth,
	std::unordered_set<const void *> *stack,
	std::string *error
) {
	if (depth > MAX_STATE_DEPTH) {
		if (error != nullptr) {
			*error = "script state is nested too deeply";
		}
		return false;
	}

	index = lua_absindex(L, index);
	switch (lua_type(L, index)) {
	case LUA_TNIL:
		AppendByte(*data, 'N');
		return true;
	case LUA_TBOOLEAN:
		AppendByte(*data, 'B');
		AppendByte(*data, static_cast<std::uint8_t>(lua_toboolean(L, index) ? 1 : 0));
		return true;
	case LUA_TNUMBER:
		if (lua_isinteger(L, index)) {
			AppendByte(*data, 'I');
			AppendU64(*data, static_cast<std::uint64_t>(lua_tointeger(L, index)));
		} else {
			AppendByte(*data, 'D');
			AppendDouble(*data, static_cast<double>(lua_tonumber(L, index)));
		}
		return true;
	case LUA_TSTRING: {
		std::size_t length = 0;
		const char *value = lua_tolstring(L, index, &length);
		if (length > MAX_STATE_STRING) {
			if (error != nullptr) {
				*error = "script state string is too large";
			}
			return false;
		}
		AppendByte(*data, 'S');
		AppendU32(*data, static_cast<std::uint32_t>(length));
		data->append(value, length);
		return true;
	}
	case LUA_TTABLE: {
		const void *pointer = lua_topointer(L, index);
		if (pointer == nullptr || stack->find(pointer) != stack->end()) {
			if (error != nullptr) {
				*error = "script state contains a table cycle";
			}
			return false;
		}
		stack->insert(pointer);

		std::vector<std::pair<std::string, std::string>> entries;
		lua_pushnil(L);
		while (lua_next(L, index) != 0) {
			if (entries.size() >= MAX_STATE_TABLE_ENTRIES) {
				if (error != nullptr) {
					*error = "script state table has too many entries";
				}
				lua_pop(L, 2);
				stack->erase(pointer);
				return false;
			}

			std::string key_data;
			std::string value_data;
			if (!SerializeKey(L, -2, &key_data, error) ||
				!SerializeValue(L, -1, &value_data, depth + 1, stack, error)) {
				lua_pop(L, 2);
				stack->erase(pointer);
				return false;
			}
			entries.emplace_back(std::move(key_data), std::move(value_data));
			lua_pop(L, 1);
		}

		// Store table entries in key order so equal Lua tables produce equal
		// bytes across runs and platforms.
		std::sort(entries.begin(), entries.end(), [](const auto &left, const auto &right) {
			return left.first < right.first;
		});
		AppendByte(*data, 'T');
		for (const auto &entry : entries) {
			data->append(entry.first);
			data->append(entry.second);
		}
		AppendByte(*data, 'E');
		stack->erase(pointer);
		return true;
	}
	default:
		if (error != nullptr) {
			*error = "script state supports only nil, booleans, numbers, strings and tables";
		}
		return false;
	}
}

struct StateReader {
	const char *data = nullptr;
	std::size_t size = 0;
	std::size_t offset = 0;

	bool ReadByte(std::uint8_t *value) {
		if (offset >= size) {
			return false;
		}
		*value = static_cast<std::uint8_t>(data[offset++]);
		return true;
	}

	bool ReadU32(std::uint32_t *value) {
		std::uint32_t result = 0;
		for (int i = 0; i < 4; ++i) {
			std::uint8_t byte = 0;
			if (!ReadByte(&byte)) {
				return false;
			}
			result |= static_cast<std::uint32_t>(byte) << (8 * i);
		}
		*value = result;
		return true;
	}

	bool ReadU64(std::uint64_t *value) {
		std::uint64_t result = 0;
		for (int i = 0; i < 8; ++i) {
			std::uint8_t byte = 0;
			if (!ReadByte(&byte)) {
				return false;
			}
			result |= static_cast<std::uint64_t>(byte) << (8 * i);
		}
		*value = result;
		return true;
	}

	bool ReadDouble(double *value) {
		std::uint64_t bits = 0;
		if (!ReadU64(&bits)) {
			return false;
		}
		std::memcpy(value, &bits, sizeof(bits));
		return true;
	}

	bool ReadString(std::string *value) {
		std::uint32_t length = 0;
		if (!ReadU32(&length) || length > MAX_STATE_STRING || length > size - offset) {
			return false;
		}
		value->assign(data + offset, length);
		offset += length;
		return true;
	}
};

bool DeserializeKey(lua_State *L, std::uint8_t tag, StateReader &reader, std::string *error) {
	if (tag == 'S') {
		std::string value;
		if (!reader.ReadString(&value)) {
			if (error != nullptr) {
				*error = "truncated script state key";
			}
			return false;
		}
		lua_pushlstring(L, value.data(), value.size());
		return true;
	}
	if (tag == 'I') {
		std::uint64_t value = 0;
		if (!reader.ReadU64(&value)) {
			if (error != nullptr) {
				*error = "truncated script state key";
			}
			return false;
		}
		lua_pushinteger(L, static_cast<lua_Integer>(value));
		return true;
	}

	if (error != nullptr) {
		*error = "invalid script state key type";
	}
	return false;
}

bool DeserializeValue(lua_State *L, StateReader &reader, int depth, std::string *error) {
	if (depth > MAX_STATE_DEPTH) {
		if (error != nullptr) {
			*error = "script state is nested too deeply";
		}
		return false;
	}

	std::uint8_t tag = 0;
	if (!reader.ReadByte(&tag)) {
		if (error != nullptr) {
			*error = "truncated script state";
		}
		return false;
	}

	switch (tag) {
	case 'N':
		lua_pushnil(L);
		return true;
	case 'B': {
		std::uint8_t value = 0;
		if (!reader.ReadByte(&value)) {
			if (error != nullptr) {
				*error = "truncated script state boolean";
			}
			return false;
		}
		lua_pushboolean(L, value != 0);
		return true;
	}
	case 'I': {
		std::uint64_t value = 0;
		if (!reader.ReadU64(&value)) {
			if (error != nullptr) {
				*error = "truncated script state integer";
			}
			return false;
		}
		lua_pushinteger(L, static_cast<lua_Integer>(value));
		return true;
	}
	case 'D': {
		double value = 0;
		if (!reader.ReadDouble(&value)) {
			if (error != nullptr) {
				*error = "truncated script state number";
			}
			return false;
		}
		lua_pushnumber(L, value);
		return true;
	}
	case 'S': {
		std::string value;
		if (!reader.ReadString(&value)) {
			if (error != nullptr) {
				*error = "truncated script state string";
			}
			return false;
		}
		lua_pushlstring(L, value.data(), value.size());
		return true;
	}
	case 'T': {
		lua_newtable(L);
		const int table_index = lua_gettop(L);
		std::size_t entries = 0;
		while (true) {
			std::uint8_t entry_tag = 0;
			if (!reader.ReadByte(&entry_tag)) {
				if (error != nullptr) {
					*error = "truncated script state table";
				}
				lua_settop(L, table_index - 1);
				return false;
			}
			if (entry_tag == 'E') {
				return true;
			}
			if (++entries > MAX_STATE_TABLE_ENTRIES) {
				if (error != nullptr) {
					*error = "script state table has too many entries";
				}
				lua_settop(L, table_index - 1);
				return false;
			}
			if (!DeserializeKey(L, entry_tag, reader, error) ||
				!DeserializeValue(L, reader, depth + 1, error)) {
				lua_settop(L, table_index - 1);
				return false;
			}
			lua_settable(L, table_index);
		}
	}
	default:
		if (error != nullptr) {
			*error = "invalid script state value type";
		}
		return false;
	}
}

} // namespace

struct ScriptEngine::Impl: EngineState {
	Impl() = default;
};

bool ScriptEngine::CallWithBudget(int nargs, int nresults, std::string *error) {
	return ProtectedCall(nargs, nresults, error);
}

bool ScriptEngine::CallWithBudget(
	int nargs,
	int nresults,
	std::uint64_t instruction_budget,
	std::string *error
) {
	return ProtectedCall(nargs, nresults, error, instruction_budget);
}

ScriptEngine::ScriptEngine(ScriptLimits limits): impl_(std::make_unique<Impl>()) {
	impl_->limits = limits;
	impl_->limits.instruction_check_interval =
		std::max(1, impl_->limits.instruction_check_interval);
}

ScriptEngine::~ScriptEngine() {
	Shutdown();
}

bool ScriptEngine::Initialize(std::string *error) {
	if (impl_->initialized) {
		return true;
	}

	impl_->pending_timers.clear();
	impl_->source_files.clear();
	impl_->effect_requests.clear();
	impl_->audio_requests.clear();
	impl_->timer_owners.clear();
	impl_->L = lua_newstate(&ScriptAllocator, impl_.get());
	if (impl_->L == nullptr) {
		if (error != nullptr) {
			*error = "cannot create Lua state";
		}
		return false;
	}

	*static_cast<EngineState **>(lua_getextraspace(impl_->L)) = impl_.get();

	static const luaL_Reg safe_libraries[] = {
		{"_G", luaopen_base},
		{LUA_TABLIBNAME, luaopen_table},
		{LUA_STRLIBNAME, luaopen_string},
		{LUA_MATHLIBNAME, luaopen_math},
		{LUA_UTF8LIBNAME, luaopen_utf8},
		{LUA_COLIBNAME, luaopen_coroutine},
		{nullptr, nullptr},
	};

	for (const luaL_Reg *library = safe_libraries; library->name != nullptr; ++library) {
		luaL_requiref(impl_->L, library->name, library->func, 1);
		lua_pop(impl_->L, 1);
	}

	// File/process access is a host responsibility. Keep the VM sandboxed even
	// if a future Lua version adds another helper to the base library.
	static const char *const blocked_globals[] = {
		"dofile",
		"loadfile",
		"load",
		"collectgarbage",
		"print",
		"warn",
	};
	for (const char *name : blocked_globals) {
		lua_pushnil(impl_->L);
		lua_setglobal(impl_->L, name);
	}

	lua_getglobal(impl_->L, "math");
	if (lua_istable(impl_->L, -1)) {
		lua_pushnil(impl_->L);
		lua_setfield(impl_->L, -2, "random");
		lua_pushnil(impl_->L);
		lua_setfield(impl_->L, -2, "randomseed");
	}
	lua_pop(impl_->L, 1);

	lua_newtable(impl_->L);

	lua_newtable(impl_->L);
	lua_pushinteger(impl_->L, ScriptEngine::kApiVersion);
	lua_setfield(impl_->L, -2, "version");
	lua_pushstring(impl_->L, "0.2.0");
	lua_setfield(impl_->L, -2, "engine_version");
	lua_newtable(impl_->L);
	for (const char *feature :
		 {"content", "world", "net", "multiplayer_mode", "input", "ui", "audio", "fx"}) {
		lua_pushboolean(impl_->L, 1);
		lua_setfield(impl_->L, -2, feature);
	}
	lua_setfield(impl_->L, -2, "features");
	lua_setfield(impl_->L, -2, "api");

	lua_pushcfunction(impl_->L, HostLog);
	lua_setfield(impl_->L, -2, "log");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, HostDiagnostics);
	lua_setfield(impl_->L, -2, "stats");
	lua_pushcfunction(impl_->L, HostDiagnosticsEval);
	lua_setfield(impl_->L, -2, "eval");
	lua_setfield(impl_->L, -2, "diagnostics");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, EventOn);
	lua_setfield(impl_->L, -2, "on");
	lua_pushcfunction(impl_->L, EventClear);
	lua_setfield(impl_->L, -2, "clear");
	lua_setfield(impl_->L, -2, "events");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, TimerAfter);
	lua_setfield(impl_->L, -2, "after");
	lua_pushcfunction(impl_->L, TimerEvery);
	lua_setfield(impl_->L, -2, "every");
	lua_pushcfunction(impl_->L, TimerCancel);
	lua_setfield(impl_->L, -2, "cancel");
	lua_setfield(impl_->L, -2, "timer");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, RngInt);
	lua_setfield(impl_->L, -2, "int");
	lua_pushcfunction(impl_->L, RngFloat);
	lua_setfield(impl_->L, -2, "float");
	lua_pushcfunction(impl_->L, RngSeed);
	lua_setfield(impl_->L, -2, "seed");
	lua_pushcfunction(impl_->L, RngGetState);
	lua_setfield(impl_->L, -2, "get_state");
	lua_pushcfunction(impl_->L, RngSetState);
	lua_setfield(impl_->L, -2, "set_state");
	lua_pushcfunction(impl_->L, RngStream);
	lua_setfield(impl_->L, -2, "stream");
	lua_pushcfunction(impl_->L, RngLegacyInt);
	lua_setfield(impl_->L, -2, "legacy_int");
	lua_pushcfunction(impl_->L, RngLegacyFloat);
	lua_setfield(impl_->L, -2, "legacy_float");
	lua_pushcfunction(impl_->L, RngLegacyGetState);
	lua_setfield(impl_->L, -2, "legacy_get_state");
	lua_pushcfunction(impl_->L, RngLegacySetState);
	lua_setfield(impl_->L, -2, "legacy_set_state");
	lua_pushcfunction(impl_->L, RngLegacyStream);
	lua_setfield(impl_->L, -2, "legacy");
	lua_setfield(impl_->L, -2, "rng");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, LuaSaveSet);
	lua_setfield(impl_->L, -2, "set");
	lua_pushcfunction(impl_->L, LuaSaveGet);
	lua_setfield(impl_->L, -2, "get");
	lua_pushcfunction(impl_->L, LuaSaveClear);
	lua_setfield(impl_->L, -2, "clear");
	lua_setfield(impl_->L, -2, "save");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, LuaFxRequest);
	lua_setfield(impl_->L, -2, "request");
	lua_pushcfunction(impl_->L, LuaFxPending);
	lua_setfield(impl_->L, -2, "pending");
	lua_pushcfunction(impl_->L, LuaFxClear);
	lua_setfield(impl_->L, -2, "clear");
	lua_setfield(impl_->L, -2, "fx");

	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, LuaAudioRequest);
	lua_setfield(impl_->L, -2, "request");
	lua_pushcfunction(impl_->L, LuaAudioMusic);
	lua_setfield(impl_->L, -2, "play_music");
	lua_pushcfunction(impl_->L, LuaAudioPending);
	lua_setfield(impl_->L, -2, "pending");
	lua_pushcfunction(impl_->L, LuaAudioClear);
	lua_setfield(impl_->L, -2, "clear");
	lua_setfield(impl_->L, -2, "audio");

	// Host and core-script namespaces are created by the host. The `vangers`
	// table itself rejects new fields from Lua (`ctx_read_only`), and each
	// namespace table is populated by the host or trusted core modules.
	for (const char *name :
		 {"world", "worlds", "net", "input", "multiplayer_mode", "tabutask", "content",
		  "ui", "rules", "universe", "ai", "dialogs", "session", "legacy", "live",
		  "domains", "commands", "deprecated", "mods", "mod_probe", "module_probe",
		  "module_trace", "behavior_log"}) {
		lua_newtable(impl_->L);
		lua_setfield(impl_->L, -2, name);
	}
	lua_newtable(impl_->L);
	lua_pushcfunction(impl_->L, VangersNewIndex);
	lua_setfield(impl_->L, -2, "__newindex");
	lua_pushliteral(impl_->L, "vangers");
	lua_setfield(impl_->L, -2, "__metatable");
	lua_setmetatable(impl_->L, -2);

	lua_setglobal(impl_->L, "vangers");

	impl_->initialized = true;
	return true;
}

void ScriptEngine::Shutdown() {
	if (impl_->L != nullptr) {
		ClearTimers();
		ClearEventSubscriptions();
		lua_close(impl_->L);
		impl_->L = nullptr;
	}
	impl_->initialized = false;
	impl_->executing = false;
	impl_->current_instructions = 0;
	impl_->tick = 0;
	impl_->pending_timers.clear();
	impl_->source_files.clear();
	impl_->rng_streams.clear();
	impl_->legacy_rng_streams.clear();
	impl_->rng_stream_owners.clear();
	impl_->legacy_rng_stream_owners.clear();
	impl_->timer_owners.clear();
	impl_->module_envs.clear();
	impl_->module_values.clear();
	impl_->effect_requests.clear();
	impl_->audio_requests.clear();
	impl_->current_owner.clear();
	impl_->stats.memory_used = 0;
	impl_->log_callback = nullptr;
}

bool ScriptEngine::IsInitialized() const noexcept {
	return impl_->initialized;
}

bool ScriptEngine::LoadString(
	std::string_view chunk,
	std::string_view chunk_name,
	std::string *error
) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	const std::string name = chunk_name.empty() ? "=(script)" : std::string(chunk_name);
	const char *data = chunk.empty() ? "" : chunk.data();
	const int status = luaL_loadbufferx(impl_->L, data, chunk.size(), name.c_str(), "t");
	if (status != LUA_OK) {
		SetErrorFromStack(impl_->L, error);
		impl_->stats.errors++;
		return false;
	}

	return ProtectedCall(0, 0, error);
}

bool ScriptEngine::LoadFile(const std::string &path, std::string *error) {
	std::string data;
	if (!ReadTextFile(path, &data, error)) {
		impl_->stats.errors++;
		return false;
	}

	RecordSourceFile(impl_.get(), path, data);
	return LoadString(data, "@" + path, error);
}

bool ScriptEngine::ExecuteFileNested(const std::string &path, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	std::string data;
	if (!ReadTextFile(path, &data, error)) {
		impl_->stats.errors++;
		return false;
	}

	RecordSourceFile(impl_.get(), path, data);
	const std::string name = "@" + path;
	if (luaL_loadbufferx(impl_->L, data.data(), data.size(), name.c_str(), "t") != LUA_OK) {
		SetErrorFromStack(impl_->L, error);
		impl_->stats.errors++;
		return false;
	}

	if (!ProtectedCall(0, 0, error)) {
		return false;
	}
	return true;
}

bool ScriptEngine::ReloadFile(const std::string &path, std::string *error) {
	return LoadFile(path, error);
}

bool ScriptEngine::ExecuteFileIsolated(
	const std::string &path,
	std::string_view module_name,
	std::string *error,
	bool hide_vangers
) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}
	if (module_name.empty()) {
		if (error != nullptr) {
			*error = "module name is empty";
		}
		return false;
	}

	std::string data;
	if (!ReadTextFile(path, &data, error)) {
		impl_->stats.errors++;
		return false;
	}

	RecordSourceFile(impl_.get(), path, data);
	lua_State *L = impl_->L;
	const std::string name = "@" + path;
	if (luaL_loadbufferx(L, data.data(), data.size(), name.c_str(), "t") != LUA_OK) {
		SetErrorFromStack(L, error);
		impl_->stats.errors++;
		return false;
	}

	// Replacing a module drops its previous runtime registrations and exports.
	ClearModuleRuntime(module_name);

	lua_newtable(L);
	lua_newtable(L);
	lua_pushglobaltable(L);
	if (hide_vangers) {
		lua_pushcclosure(L, ModuleEnvIndex, 1);
	}
	lua_setfield(L, -2, "__index");
	lua_setmetatable(L, -2);
	const int env_reference = luaL_ref(L, LUA_REGISTRYINDEX);
	lua_rawgeti(L, LUA_REGISTRYINDEX, env_reference);
	if (lua_setupvalue(L, -2, 1) == nullptr) {
		luaL_unref(L, LUA_REGISTRYINDEX, env_reference);
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "module chunk has no environment upvalue";
		}
		impl_->stats.errors++;
		return false;
	}

	impl_->module_envs[std::string(module_name)] = env_reference;

	const std::string previous_owner = impl_->current_owner;
	impl_->current_owner = std::string(module_name);
	// Modules receive a table as `...`, matching `local mod = ...` in the
	// target `main.lua` contract. Existing modules simply ignore the argument.
	lua_newtable(L);
	const bool executed = ProtectedCall(1, 1, error);
	impl_->current_owner = previous_owner;
	if (!executed) {
		ClearModuleRuntime(module_name);
		return false;
	}

	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		lua_pushboolean(L, 1);
	}
	impl_->module_values[std::string(module_name)] = luaL_ref(L, LUA_REGISTRYINDEX);
	return true;
}

bool ScriptEngine::PushModuleValue(std::string_view module_name) {
	const auto found = impl_->module_values.find(std::string(module_name));
	if (found == impl_->module_values.end() || impl_->L == nullptr) {
		return false;
	}
	lua_rawgeti(impl_->L, LUA_REGISTRYINDEX, found->second);
	return true;
}

bool ScriptEngine::PublishMods(
	const std::vector<std::string> &module_names,
	std::string *error
) {
	lua_State *L = impl_->L;
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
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
	const int values_index = lua_gettop(L);
	for (const std::string &name : module_names) {
		if (name.empty() || !PushModuleValue(name)) {
			continue;
		}
		lua_setfield(L, values_index, name.c_str());
	}
	lua_newtable(L);
	const int mods_index = lua_gettop(L);
	lua_newtable(L);
	lua_pushvalue(L, values_index);
	lua_setfield(L, -2, "__index");
	lua_pushcfunction(L, ReadOnlyTableNewIndex);
	lua_setfield(L, -2, "__newindex");
	lua_pushliteral(L, "vangers.mods");
	lua_setfield(L, -2, "__metatable");
	lua_setmetatable(L, mods_index);
	lua_setfield(L, vangers_index, "mods");
	lua_pop(L, 2);
	return true;
}

void ScriptEngine::ClearModuleRuntime(std::string_view module_name) {
	if (module_name.empty()) {
		return;
	}
	const std::string name(module_name);
	lua_State *L = impl_->L;
	if (L != nullptr) {
		for (auto entry = impl_->subscriptions.begin(); entry != impl_->subscriptions.end();) {
			std::vector<EngineState::Subscription> &subscriptions = entry->second;
			subscriptions.erase(
				std::remove_if(
					subscriptions.begin(),
					subscriptions.end(),
					[&](const EngineState::Subscription &subscription) {
						if (subscription.owner != name) {
							return false;
						}
						luaL_unref(L, LUA_REGISTRYINDEX, subscription.reference);
						return true;
					}
				),
				subscriptions.end()
			);
			if (subscriptions.empty()) {
				entry = impl_->subscriptions.erase(entry);
			} else {
				++entry;
			}
		}

		for (auto entry = impl_->timers.begin(); entry != impl_->timers.end();) {
			const auto owner = impl_->timer_owners.find(entry->first);
			if (owner == impl_->timer_owners.end() || owner->second != name) {
				++entry;
				continue;
			}
			luaL_unref(L, LUA_REGISTRYINDEX, entry->second.reference);
			impl_->timer_owners.erase(owner);
			entry = impl_->timers.erase(entry);
		}

		const auto env = impl_->module_envs.find(name);
		if (env != impl_->module_envs.end()) {
			luaL_unref(L, LUA_REGISTRYINDEX, env->second);
			impl_->module_envs.erase(env);
		}
		const auto value = impl_->module_values.find(name);
		if (value != impl_->module_values.end()) {
			luaL_unref(L, LUA_REGISTRYINDEX, value->second);
			impl_->module_values.erase(value);
		}
		return;
	}

	impl_->subscriptions.clear();
	impl_->timers.clear();
	impl_->timer_owners.clear();
	impl_->module_envs.erase(name);
	impl_->module_values.erase(name);
}

bool ScriptEngine::Call(std::string_view function_name, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	const std::string name(function_name);
	lua_getglobal(impl_->L, name.c_str());
	if (!lua_isfunction(impl_->L, -1)) {
		if (error != nullptr) {
			*error = "Lua global is not a function: " + name;
		}
		lua_pop(impl_->L, 1);
		impl_->stats.errors++;
		return false;
	}

	return ProtectedCall(0, 0, error);
}

bool ScriptEngine::Emit(std::string_view event_name, std::uint64_t tick, std::string *error) {
	return EmitImpl(event_name, tick, nullptr, error);
}

bool ScriptEngine::Emit(
	std::string_view event_name,
	std::uint64_t tick,
	ObjectHandle entity,
	std::string *error
) {
	return EmitImpl(event_name, tick, &entity, error);
}

bool ScriptEngine::Emit(
	std::string_view event_name,
	std::uint64_t tick,
	const std::vector<EventField> &fields,
	std::string *error
) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	lua_State *L = impl_->L;
	lua_newtable(L);
	for (const EventField &field : fields) {
		switch (field.type) {
		case EventFieldType::String:
			lua_pushlstring(L, field.string_value.data(), field.string_value.size());
			break;
		case EventFieldType::Integer:
			lua_pushinteger(L, static_cast<lua_Integer>(field.integer_value));
			break;
		case EventFieldType::Boolean:
			lua_pushboolean(L, field.boolean_value ? 1 : 0);
			break;
		}
		lua_setfield(L, -2, field.name.c_str());
	}
	lua_pushlstring(L, event_name.data(), event_name.size());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, static_cast<lua_Integer>(tick));
	lua_setfield(L, -2, "tick");
	return DispatchEvent(event_name, error);
}

bool ScriptEngine::EmitImpl(
	std::string_view event_name,
	std::uint64_t tick,
	const ObjectHandle *entity,
	std::string *error
) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	lua_State *L = impl_->L;
	lua_newtable(L);
	lua_pushlstring(L, event_name.data(), event_name.size());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, static_cast<lua_Integer>(tick));
	lua_setfield(L, -2, "tick");

	if (entity != nullptr) {
		lua_newtable(L);
		lua_pushinteger(L, static_cast<lua_Integer>(entity->index));
		lua_setfield(L, -2, "index");
		lua_pushinteger(L, static_cast<lua_Integer>(entity->generation));
		lua_setfield(L, -2, "generation");
		lua_setfield(L, -2, "entity");
	}

	return DispatchEvent(event_name, error);
}

bool ScriptEngine::DispatchEvent(std::string_view event_name, std::string *error) {
	const auto found = impl_->subscriptions.find(std::string(event_name));
	if (found == impl_->subscriptions.end() || found->second.empty()) {
		lua_pop(impl_->L, 1);
		return true;
	}

	lua_State *L = impl_->L;
	const int event_index = lua_gettop(L);

	bool all_ok = true;
	std::string first_error;
	for (const EngineState::Subscription &subscription : found->second) {
		lua_rawgeti(L, LUA_REGISTRYINDEX, subscription.reference);
		if (!lua_isfunction(L, -1)) {
			lua_pop(L, 1);
			continue;
		}

		lua_pushvalue(L, event_index);
		const std::string previous_owner = impl_->current_owner;
		impl_->current_owner = subscription.owner;
		std::string callback_error;
		const bool callback_ok = ProtectedCall(1, 0, &callback_error);
		impl_->current_owner = previous_owner;
		if (!callback_ok) {
			all_ok = false;
			if (first_error.empty()) {
				first_error = callback_error;
			}
		}
	}

	lua_pop(L, 1);
	if (!all_ok && error != nullptr) {
		*error = first_error;
	}
	return all_ok;
}

void ScriptEngine::ClearEventSubscriptions() {
	if (impl_->L != nullptr) {
		for (auto &entry : impl_->subscriptions) {
			for (EngineState::Subscription &subscription : entry.second) {
				luaL_unref(impl_->L, LUA_REGISTRYINDEX, subscription.reference);
			}
		}
	}
	impl_->subscriptions.clear();
}

bool ScriptEngine::UpdateTimers(std::uint64_t tick, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}

	impl_->tick = tick;

	std::vector<std::pair<std::uint64_t, int>> due;
	due.reserve(impl_->timers.size());
	for (const auto &entry : impl_->timers) {
		if (entry.second.next_tick <= tick) {
			due.emplace_back(entry.second.next_tick, entry.first);
		}
	}
	std::sort(due.begin(), due.end());

	bool all_ok = true;
	std::string first_error;
	for (const auto &item : due) {
		auto found = impl_->timers.find(item.second);
		if (found == impl_->timers.end()) {
			continue;
		}

		lua_State *L = impl_->L;
		lua_rawgeti(L, LUA_REGISTRYINDEX, found->second.reference);
		if (!lua_isfunction(L, -1)) {
			lua_pop(L, 1);
			luaL_unref(L, LUA_REGISTRYINDEX, found->second.reference);
			impl_->timer_owners.erase(item.second);
			impl_->timers.erase(found);
			continue;
		}

		std::string timer_error;
		const std::string previous_owner = impl_->current_owner;
		const auto timer_owner = impl_->timer_owners.find(item.second);
		if (timer_owner != impl_->timer_owners.end()) {
			impl_->current_owner = timer_owner->second;
		}
		const bool timer_ok = ProtectedCall(0, 0, &timer_error);
		impl_->current_owner = previous_owner;
		if (!timer_ok) {
			all_ok = false;
			if (first_error.empty()) {
				first_error = timer_error;
			}
		}

		// The callback may have cancelled or cleared timers.
		found = impl_->timers.find(item.second);
		if (found == impl_->timers.end()) {
			continue;
		}

		if (found->second.repeating) {
			const std::uint64_t interval = std::max<std::uint64_t>(1, found->second.interval);
			found->second.next_tick = tick + interval;
		} else {
			luaL_unref(L, LUA_REGISTRYINDEX, found->second.reference);
			impl_->timer_owners.erase(item.second);
			impl_->timers.erase(found);
		}
	}

	if (!all_ok && error != nullptr) {
		*error = first_error;
	}
	return all_ok;
}

void ScriptEngine::ClearTimers() {
	if (impl_->L != nullptr) {
		for (auto &entry : impl_->timers) {
			luaL_unref(impl_->L, LUA_REGISTRYINDEX, entry.second.reference);
		}
	}
	impl_->timers.clear();
	impl_->timer_owners.clear();
}

void ScriptEngine::ResetRandomStreams() {
	impl_->rng_streams.clear();
	impl_->legacy_rng_streams.clear();
	impl_->rng_stream_owners.clear();
	impl_->legacy_rng_stream_owners.clear();
}

const std::vector<EffectRequest> &ScriptEngine::EffectRequests() const noexcept {
	return impl_->effect_requests;
}

const std::vector<AudioRequest> &ScriptEngine::AudioRequests() const noexcept {
	return impl_->audio_requests;
}

void ScriptEngine::ClearEffectRequests() {
	impl_->effect_requests.clear();
}

void ScriptEngine::ClearAudioRequests() {
	impl_->audio_requests.clear();
}

std::vector<std::pair<std::string, std::uint32_t>> ScriptEngine::RandomStreams() const {
	std::vector<std::pair<std::string, std::uint32_t>> streams;
	if (!impl_->initialized) {
		return streams;
	}
	streams.reserve(impl_->rng_streams.size() + impl_->legacy_rng_streams.size());
	for (const auto &entry : impl_->rng_streams) {
		streams.emplace_back(entry.first, entry.second);
	}
	for (const auto &entry : impl_->legacy_rng_streams) {
		streams.emplace_back("legacy:" + entry.first, entry.second);
	}
	std::sort(streams.begin(), streams.end(), [](const auto &left, const auto &right) {
		return left.first < right.first;
	});
	return streams;
}

namespace {
constexpr std::uint32_t MAX_RNG_STREAMS = 4096;
constexpr std::size_t MAX_RNG_NAME = 256;
} // namespace

bool ScriptEngine::SaveRandomStreams(std::string *data, std::string *error) const {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "rng state output is null";
		}
		return false;
	}

	std::vector<std::pair<std::string, std::uint32_t>> modern;
	std::vector<std::pair<std::string, std::uint32_t>> legacy;
	modern.reserve(impl_->rng_streams.size());
	legacy.reserve(impl_->legacy_rng_streams.size());
	for (const auto &entry : impl_->rng_streams) {
		modern.push_back(entry);
	}
	for (const auto &entry : impl_->legacy_rng_streams) {
		legacy.push_back(entry);
	}
	auto by_name = [](const auto &left, const auto &right) { return left.first < right.first; };
	std::sort(modern.begin(), modern.end(), by_name);
	std::sort(legacy.begin(), legacy.end(), by_name);

	data->append("VRS1", 4);
	AppendU32(*data, 1);
	AppendU32(*data, static_cast<std::uint32_t>(modern.size()));
	for (const auto &entry : modern) {
		AppendU32(*data, static_cast<std::uint32_t>(entry.first.size()));
		data->append(entry.first);
		AppendU32(*data, entry.second);
	}
	AppendU32(*data, static_cast<std::uint32_t>(legacy.size()));
	for (const auto &entry : legacy) {
		AppendU32(*data, static_cast<std::uint32_t>(entry.first.size()));
		data->append(entry.first);
		AppendU32(*data, entry.second);
	}
	return true;
}

bool ScriptEngine::LoadRandomStreams(std::string_view data, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data.size() < 12) {
		if (error != nullptr) {
			*error = "rng state is truncated";
		}
		return false;
	}
	if (std::memcmp(data.data(), "VRS1", 4) != 0) {
		if (error != nullptr) {
			*error = "rng state has an unknown magic";
		}
		return false;
	}

	StateReader reader{data.data(), data.size()};
	reader.offset = 4;
	std::uint32_t version = 0;
	if (!reader.ReadU32(&version) || version != 1) {
		if (error != nullptr) {
			*error = "rng state has an unsupported version";
		}
		return false;
	}

	std::unordered_map<std::string, std::uint32_t> modern;
	std::unordered_map<std::string, std::uint32_t> legacy;
	auto read_streams = [&](std::unordered_map<std::string, std::uint32_t> *target) {
		std::uint32_t count = 0;
		if (!reader.ReadU32(&count) || count > MAX_RNG_STREAMS) {
			return false;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			std::string name;
			std::uint32_t state = 0;
			if (!reader.ReadString(&name) || name.size() > MAX_RNG_NAME ||
				!reader.ReadU32(&state)) {
				return false;
			}
			if (!target->emplace(std::move(name), state).second) {
				return false;
			}
		}
		return true;
	};

	if (!read_streams(&modern) || !read_streams(&legacy) || reader.offset != data.size()) {
		if (error != nullptr) {
			*error = "rng state is malformed";
		}
		return false;
	}

	impl_->rng_streams = std::move(modern);
	impl_->legacy_rng_streams = std::move(legacy);
	impl_->rng_stream_owners.clear();
	impl_->legacy_rng_stream_owners.clear();
	return true;
}

bool ScriptEngine::SaveRuntimeState(std::string *data, std::string *error) const {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "runtime state output is null";
		}
		return false;
	}

	std::vector<const EngineState::Timer *> timers;
	timers.reserve(impl_->timers.size());
	for (const auto &entry : impl_->timers) {
		if (!entry.second.name.empty()) {
			timers.push_back(&entry.second);
		}
	}
	std::sort(
		timers.begin(),
		timers.end(),
		[](const EngineState::Timer *left, const EngineState::Timer *right) {
			return left->name < right->name;
		}
	);

	struct NamedSubscription {
		std::string event;
		std::string name;
	};
	std::vector<NamedSubscription> subscriptions;
	for (const auto &entry : impl_->subscriptions) {
		for (const EngineState::Subscription &subscription : entry.second) {
			if (!subscription.name.empty()) {
				subscriptions.push_back({entry.first, subscription.name});
			}
		}
	}
	std::sort(
		subscriptions.begin(),
		subscriptions.end(),
		[](const NamedSubscription &left, const NamedSubscription &right) {
			return left.name == right.name ? left.event < right.event : left.name < right.name;
		}
	);

	data->clear();
	data->append("VTS1", 4);
	AppendU32(*data, 1);
	AppendU64(*data, impl_->tick);
	AppendU32(*data, static_cast<std::uint32_t>(timers.size()));
	for (const EngineState::Timer *timer : timers) {
		AppendU32(*data, static_cast<std::uint32_t>(timer->name.size()));
		data->append(timer->name);
		AppendByte(*data, timer->repeating ? 1 : 0);
		AppendU64(*data, timer->interval);
		const std::uint64_t remaining =
			timer->next_tick > impl_->tick ? timer->next_tick - impl_->tick : 0;
		AppendU64(*data, remaining);
	}
	AppendU32(*data, static_cast<std::uint32_t>(subscriptions.size()));
	for (const NamedSubscription &subscription : subscriptions) {
		AppendU32(*data, static_cast<std::uint32_t>(subscription.event.size()));
		data->append(subscription.event);
		AppendU32(*data, static_cast<std::uint32_t>(subscription.name.size()));
		data->append(subscription.name);
	}
	return true;
}

bool ScriptEngine::LoadRuntimeState(std::string_view data, std::string *error) {
	constexpr std::uint32_t kMaxRuntimeRecords = 100000;

	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data.size() < 20) {
		if (error != nullptr) {
			*error = "runtime state is truncated";
		}
		return false;
	}
	if (std::memcmp(data.data(), "VTS1", 4) != 0) {
		if (error != nullptr) {
			*error = "runtime state has an unknown magic";
		}
		return false;
	}

	StateReader reader{data.data(), data.size()};
	reader.offset = 4;
	std::uint32_t version = 0;
	std::uint64_t base_tick = 0;
	if (!reader.ReadU32(&version) || version != 1 || !reader.ReadU64(&base_tick)) {
		if (error != nullptr) {
			*error = "runtime state has an unsupported version";
		}
		return false;
	}
	impl_->tick = base_tick;

	std::uint32_t timer_count = 0;
	if (!reader.ReadU32(&timer_count) || timer_count > kMaxRuntimeRecords) {
		if (error != nullptr) {
			*error = "runtime state is malformed";
		}
		return false;
	}
	std::unordered_set<std::string> timer_names;
	for (std::uint32_t i = 0; i < timer_count; ++i) {
		std::string name;
		std::uint8_t repeating = 0;
		std::uint64_t interval = 0;
		std::uint64_t remaining = 0;
		if (!reader.ReadString(&name) || name.empty() || name.size() > 64 ||
			!reader.ReadByte(&repeating) || repeating > 1 || !reader.ReadU64(&interval) ||
			!reader.ReadU64(&remaining) || !timer_names.insert(name).second) {
			if (error != nullptr) {
				*error = "runtime state is malformed";
			}
			return false;
		}
		if (remaining > UINT64_MAX - impl_->tick) {
			if (error != nullptr) {
				*error = "runtime timer state is out of range";
			}
			return false;
		}
		bool matched = false;
		for (auto &entry : impl_->timers) {
			if (entry.second.name == name) {
				entry.second.next_tick = impl_->tick + remaining;
				entry.second.interval = interval;
				entry.second.repeating = repeating != 0;
				matched = true;
				break;
			}
		}
		if (!matched) {
			impl_->pending_timers[name] = EngineState::PendingTimer{
				impl_->tick + remaining,
				interval,
				repeating != 0,
			};
		}
	}

	std::uint32_t subscription_count = 0;
	if (!reader.ReadU32(&subscription_count) || subscription_count > kMaxRuntimeRecords) {
		if (error != nullptr) {
			*error = "runtime state is malformed";
		}
		return false;
	}
	std::unordered_set<std::string> subscription_names;
	for (std::uint32_t i = 0; i < subscription_count; ++i) {
		std::string event;
		std::string name;
		if (!reader.ReadString(&event) || event.empty() || !reader.ReadString(&name) ||
			name.empty() || name.size() > 64 || !subscription_names.insert(name).second) {
			if (error != nullptr) {
				*error = "runtime state is malformed";
			}
			return false;
		}
		// Callback functions cannot be serialized. A matching named
		// subscription registered during script initialization is kept as-is;
		// missing records are intentionally ignored.
	}
	if (reader.offset != data.size()) {
		if (error != nullptr) {
			*error = "runtime state has trailing data";
		}
		return false;
	}
	return true;
}

ReplayMetadata ScriptEngine::CurrentReplayMetadata() const noexcept {
	ReplayMetadata metadata;
	metadata.format_version = 2;
	metadata.api_version = kApiVersion;
	metadata.engine_version = "0.2.0";
	metadata.tick = impl_->tick;
	std::uint64_t hash = kFnvOffset;
	for (const auto &entry : impl_->source_files) {
		hash ^= HashSource(entry.first);
		hash *= kFnvPrime;
		hash ^= entry.second;
		hash *= kFnvPrime;
	}
	metadata.source_hash = hash;
	return metadata;
}

bool ScriptEngine::SaveReplayMetadata(std::string *data, std::string *error) const {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "replay metadata output is null";
		}
		return false;
	}

	const ReplayMetadata metadata = CurrentReplayMetadata();
	data->clear();
	data->append("VRM1", 4);
	AppendU32(*data, metadata.format_version);
	AppendU32(*data, static_cast<std::uint32_t>(metadata.api_version));
	AppendU64(*data, metadata.source_hash);
	AppendU64(*data, metadata.tick);
	AppendU32(*data, static_cast<std::uint32_t>(metadata.engine_version.size()));
	data->append(metadata.engine_version);
	return true;
}

bool ScriptEngine::LoadReplayMetadata(
	std::string_view data,
	ReplayMetadata *metadata,
	std::string *error
) const {
	if (data.size() < 28) {
		if (error != nullptr) {
			*error = "replay metadata is truncated";
		}
		return false;
	}
	if (std::memcmp(data.data(), "VRM1", 4) != 0) {
		if (error != nullptr) {
			*error = "replay metadata has an unknown magic";
		}
		return false;
	}

	StateReader reader{data.data(), data.size()};
	reader.offset = 4;
	std::uint32_t version = 0;
	std::uint32_t api_version = 0;
	std::uint64_t source_hash = 0;
	std::uint64_t tick = 0;
	if (!reader.ReadU32(&version) || (version != 1 && version != 2) ||
		!reader.ReadU32(&api_version) || !reader.ReadU64(&source_hash) ||
		!reader.ReadU64(&tick)) {
		if (error != nullptr) {
			*error = "replay metadata is malformed";
		}
		return false;
	}
	std::string engine_version;
	if (version >= 2) {
		if (!reader.ReadString(&engine_version) || engine_version.size() > 32) {
			if (error != nullptr) {
				*error = "replay metadata engine version is malformed";
			}
			return false;
		}
	}
	if (reader.offset != data.size()) {
		if (error != nullptr) {
			*error = "replay metadata is malformed";
		}
		return false;
	}

	if (metadata != nullptr) {
		metadata->format_version = version;
		metadata->api_version = static_cast<int>(api_version);
		metadata->source_hash = source_hash;
		metadata->tick = tick;
		metadata->engine_version = std::move(engine_version);
	}
	return true;
}

bool ScriptEngine::SaveState(std::string *data, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "script state output is null";
		}
		return false;
	}

	lua_State *L = impl_->L;
	const int top = lua_gettop(L);
	PushSaveTable(L);
	const int table_index = lua_gettop(L);

	std::string buffer;
	buffer.append("VSS1", 4);
	AppendU32(buffer, 1);

	std::unordered_set<const void *> stack;
	if (!SerializeValue(L, table_index, &buffer, 0, &stack, error)) {
		lua_settop(L, top);
		return false;
	}

	lua_settop(L, top);
	*data = std::move(buffer);
	return true;
}

bool ScriptEngine::LoadState(std::string_view data, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (data.size() < 8) {
		if (error != nullptr) {
			*error = "script state is truncated";
		}
		return false;
	}

	StateReader reader{data.data(), data.size()};
	char magic[4] = {};
	for (int i = 0; i < 4; ++i) {
		std::uint8_t byte = 0;
		if (!reader.ReadByte(&byte)) {
			if (error != nullptr) {
				*error = "script state is truncated";
			}
			return false;
		}
		magic[i] = static_cast<char>(byte);
	}
	if (std::memcmp(magic, "VSS1", 4) != 0) {
		if (error != nullptr) {
			*error = "bad script state signature";
		}
		return false;
	}

	std::uint32_t version = 0;
	if (!reader.ReadU32(&version) || version != 1) {
		if (error != nullptr) {
			*error = "unsupported script state version";
		}
		return false;
	}

	lua_State *L = impl_->L;
	const int top = lua_gettop(L);
	if (!DeserializeValue(L, reader, 0, error)) {
		lua_settop(L, top);
		return false;
	}
	if (!lua_istable(L, -1)) {
		if (error != nullptr) {
			*error = "script state root must be a table";
		}
		lua_settop(L, top);
		return false;
	}

	lua_pushvalue(L, -1);
	lua_setfield(L, LUA_REGISTRYINDEX, SAVE_REGISTRY_KEY);
	lua_settop(L, top);
	return true;
}

void ScriptEngine::SetLogCallback(LogCallback callback) {
	impl_->log_callback = std::move(callback);
}

void ScriptEngine::ClearState() {
	if (!impl_->initialized) {
		return;
	}
	lua_newtable(impl_->L);
	lua_setfield(impl_->L, LUA_REGISTRYINDEX, SAVE_REGISTRY_KEY);
}

DecisionValue DecisionValue::Number(double value) {
	DecisionValue result;
	result.kind = DecisionValueKind::Number;
	result.number = value;
	return result;
}

DecisionValue DecisionValue::Boolean(bool value) {
	DecisionValue result;
	result.kind = DecisionValueKind::Boolean;
	result.boolean = value;
	return result;
}

DecisionValue DecisionValue::String(std::string value) {
	DecisionValue result;
	result.kind = DecisionValueKind::String;
	result.text = std::move(value);
	return result;
}

int DecisionValue::AsInt() const {
	if (kind == DecisionValueKind::Boolean) {
		return boolean ? 1 : 0;
	}
	if (kind == DecisionValueKind::Number) {
		return static_cast<int>(number);
	}
	return 0;
}

bool DecisionValue::AsBool() const {
	if (kind == DecisionValueKind::Boolean) {
		return boolean;
	}
	if (kind == DecisionValueKind::Number) {
		return number != 0.0;
	}
	return !text.empty();
}

bool ScriptEngine::CallDecision(
	std::string_view function_name,
	const std::vector<DecisionValue> &arguments,
	std::vector<DecisionValue> *results,
	std::string *error
) {
	if (results != nullptr) {
		results->clear();
	}
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}
	lua_State *L = impl_->L;
	const int top = lua_gettop(L);
	auto fail = [&](std::string message) {
		if (error != nullptr) {
			*error = std::move(message);
		}
		lua_settop(L, top);
		impl_->stats.errors++;
		return false;
	};

	std::vector<std::string> parts;
	std::size_t start = 0;
	while (start <= function_name.size()) {
		const std::size_t dot = function_name.find('.', start);
		const std::size_t end = dot == std::string_view::npos ? function_name.size() : dot;
		if (end == start) {
			return fail("decision function name has an empty segment");
		}
		parts.emplace_back(function_name.substr(start, end - start));
		if (dot == std::string_view::npos) {
			break;
		}
		start = dot + 1;
	}
	if (parts.empty()) {
		return fail("decision function name is empty");
	}

	lua_getglobal(L, parts.front().c_str());
	for (std::size_t i = 1; i < parts.size(); ++i) {
		if (!lua_istable(L, -1)) {
			return fail("decision function path is not a table: " + parts[i - 1]);
		}
		lua_getfield(L, -1, parts[i].c_str());
		lua_remove(L, -2);
	}
	if (!lua_isfunction(L, -1)) {
		return fail("decision function is missing: " + std::string(function_name));
	}

	for (const DecisionValue &argument : arguments) {
		switch (argument.kind) {
		case DecisionValueKind::Number: {
			const double value = argument.number;
			if (value >= static_cast<double>(LUA_MININTEGER) &&
				value <= static_cast<double>(LUA_MAXINTEGER) && std::floor(value) == value) {
				lua_pushinteger(L, static_cast<lua_Integer>(value));
			} else {
				lua_pushnumber(L, value);
			}
			break;
		}
		case DecisionValueKind::Boolean:
			lua_pushboolean(L, argument.boolean ? 1 : 0);
			break;
		case DecisionValueKind::String:
			lua_pushlstring(L, argument.text.data(), argument.text.size());
			break;
		}
	}

	if (!ProtectedCall(static_cast<int>(arguments.size()), LUA_MULTRET, error)) {
		lua_settop(L, top);
		return false;
	}

	const int result_count = lua_gettop(L) - top;
	constexpr int kMaxDecisionResults = 32;
	if (result_count > kMaxDecisionResults) {
		return fail("decision function returned too many values");
	}
	if (results != nullptr) {
		results->reserve(static_cast<std::size_t>(result_count));
	}
	for (int i = 1; i <= result_count; ++i) {
		const int index = top + i;
		DecisionValue value;
		if (lua_isboolean(L, index)) {
			value = DecisionValue::Boolean(lua_toboolean(L, index) != 0);
		} else if (lua_isinteger(L, index)) {
			value = DecisionValue::Number(static_cast<double>(lua_tointeger(L, index)));
		} else if (lua_isnumber(L, index)) {
			value = DecisionValue::Number(lua_tonumber(L, index));
		} else if (lua_isstring(L, index)) {
			std::size_t length = 0;
			const char *text = lua_tolstring(L, index, &length);
			value = DecisionValue::String(std::string(text, length));
		} else {
			return fail("decision function returned an unsupported value");
		}
		if (results != nullptr) {
			results->push_back(std::move(value));
		}
	}

	lua_settop(L, top);
	return true;
}

bool ScriptEngine::EvaluateNumber(std::string_view expression, double *result, std::string *error) {
	if (!impl_->initialized) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		impl_->stats.errors++;
		return false;
	}
	if (result == nullptr) {
		if (error != nullptr) {
			*error = "result pointer is null";
		}
		return false;
	}

	const std::string chunk = "return " + std::string(expression);
	const int status = luaL_loadbufferx(impl_->L, chunk.data(), chunk.size(), "=(eval)", "t");
	if (status != LUA_OK) {
		SetErrorFromStack(impl_->L, error);
		impl_->stats.errors++;
		return false;
	}

	if (!ProtectedCall(0, 1, error)) {
		return false;
	}

	if (!lua_isnumber(impl_->L, -1)) {
		if (error != nullptr) {
			*error = "expression did not return a number";
		}
		lua_pop(impl_->L, 1);
		impl_->stats.errors++;
		return false;
	}

	*result = lua_tonumber(impl_->L, -1);
	lua_pop(impl_->L, 1);
	return true;
}

ScriptStats ScriptEngine::Stats() const noexcept {
	return impl_->stats;
}

const ScriptLimits &ScriptEngine::Limits() const noexcept {
	return impl_->limits;
}

lua_State *ScriptEngine::LuaState() noexcept {
	return impl_->L;
}

bool ScriptEngine::ProtectedCall(
	int nargs,
	int nresults,
	std::string *error,
	std::uint64_t instruction_budget
) {
	if (impl_->L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	lua_State *L = impl_->L;
	const int function_index = lua_gettop(L) - nargs;
	lua_pushcfunction(L, Traceback);
	lua_insert(L, function_index);

	// A host callback may already be running inside a protected call. In that
	// case keep the outer budget and hook instead of resetting them.
	const bool nested = impl_->executing;
	if (!nested) {
		impl_->current_instructions = 0;
		impl_->executing = true;
		impl_->active_instruction_budget = instruction_budget;
		impl_->wall_clock_active = impl_->limits.wall_clock_budget_ms > 0;
		if (impl_->wall_clock_active) {
			impl_->call_deadline = std::chrono::steady_clock::now() +
								   std::chrono::milliseconds(impl_->limits.wall_clock_budget_ms);
		}
		lua_sethook(
			L, InstructionHook, LUA_MASKCOUNT, std::max(1, impl_->limits.instruction_check_interval)
		);
	}

	const int status = lua_pcall(L, nargs, nresults, function_index);

	if (!nested) {
		lua_sethook(L, nullptr, 0, 0);
		impl_->executing = false;
		impl_->active_instruction_budget = 0;
		impl_->wall_clock_active = false;
	}
	impl_->stats.calls++;

	if (status != LUA_OK) {
		const char *message = lua_tostring(L, -1);
		if (error != nullptr) {
			*error = message != nullptr ? message : "unknown Lua error";
		}
		impl_->stats.errors++;
		lua_settop(L, function_index - 1);
		return false;
	}

	lua_remove(L, function_index);
	return true;
}

} // namespace vangers::script
