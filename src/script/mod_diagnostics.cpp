#include "mod_diagnostics.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

#include <cmath>
#include <string>

namespace vangers::script {
namespace {

constexpr std::size_t kMaxDiagnosticsNameBytes = 64;

bool ValidName(const char *text, std::size_t length) {
	if (text == nullptr || length == 0 || length > kMaxDiagnosticsNameBytes) {
		return false;
	}
	if (text[0] < 'a' || text[0] > 'z') {
		return false;
	}
	for (std::size_t index = 1; index < length; ++index) {
		const char character = text[index];
		if ((character >= 'a' && character <= 'z') ||
			(character >= '0' && character <= '9') || character == '_' || character == '.') {
			continue;
		}
		return false;
	}
	return true;
}

ModDiagnostics *DiagnosticsFromUpvalue(lua_State *L) {
	return static_cast<ModDiagnostics *>(lua_touserdata(L, lua_upvalueindex(1)));
}

std::string CheckName(lua_State *L, int index) {
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, index, &length);
	if (!ValidName(text, length)) {
		luaL_error(
			L,
			"invalid_argument: diagnostics name must match [a-z][a-z0-9_.]* and be at most 64 bytes"
		);
	}
	return std::string(text, length);
}

void PushDiagnosticsNumber(lua_State *L, double value) {
	if (std::isfinite(value) && value >= -9.0e18 && value <= 9.0e18 &&
		std::trunc(value) == value) {
		lua_pushinteger(L, static_cast<lua_Integer>(value));
		return;
	}
	lua_pushnumber(L, value);
}

int LuaCounter(lua_State *L) {
	ModDiagnostics *diagnostics = DiagnosticsFromUpvalue(L);
	const std::string name = CheckName(L, 1);
	double delta = 1.0;
	if (!lua_isnoneornil(L, 2)) {
		if (lua_type(L, 2) != LUA_TNUMBER) {
			return luaL_error(L, "invalid_argument: diagnostics counter delta must be a number");
		}
		delta = lua_tonumber(L, 2);
		if (!std::isfinite(delta)) {
			return luaL_error(
				L, "invalid_argument: diagnostics counter delta must be finite"
			);
		}
	}
	if (diagnostics != nullptr) {
		diagnostics->counters[name] += delta;
	}
	return 0;
}

int LuaMetric(lua_State *L) {
	ModDiagnostics *diagnostics = DiagnosticsFromUpvalue(L);
	const std::string name = CheckName(L, 1);
	if (lua_type(L, 2) != LUA_TNUMBER) {
		return luaL_error(L, "invalid_argument: diagnostics metric value must be a number");
	}
	const double value = lua_tonumber(L, 2);
	if (!std::isfinite(value)) {
		return luaL_error(L, "invalid_argument: diagnostics metric value must be finite");
	}
	if (diagnostics != nullptr) {
		diagnostics->metrics[name] = value;
	}
	return 0;
}

int LuaReport(lua_State *L) {
	ModDiagnostics *diagnostics = DiagnosticsFromUpvalue(L);
	lua_newtable(L);
	lua_newtable(L);
	if (diagnostics != nullptr) {
		for (const auto &entry : diagnostics->counters) {
			lua_pushlstring(L, entry.first.data(), entry.first.size());
			PushDiagnosticsNumber(L, entry.second);
			lua_settable(L, -3);
		}
	}
	lua_setfield(L, -2, "counters");
	lua_newtable(L);
	if (diagnostics != nullptr) {
		for (const auto &entry : diagnostics->metrics) {
			lua_pushlstring(L, entry.first.data(), entry.first.size());
			PushDiagnosticsNumber(L, entry.second);
			lua_settable(L, -3);
		}
	}
	lua_setfield(L, -2, "metrics");
	lua_pushinteger(
		L,
		static_cast<lua_Integer>(diagnostics != nullptr ? diagnostics->events_dropped : 0)
	);
	lua_setfield(L, -2, "events_dropped");
	lua_pushinteger(
		L,
		static_cast<lua_Integer>(diagnostics != nullptr ? diagnostics->callbacks_disabled : 0)
	);
	lua_setfield(L, -2, "callbacks_disabled");
	return 1;
}

int LuaReset(lua_State *L) {
	ModDiagnostics *diagnostics = DiagnosticsFromUpvalue(L);
	if (diagnostics != nullptr) {
		diagnostics->Reset();
	}
	return 0;
}

} // namespace

void ModDiagnostics::Reset() {
	counters.clear();
	metrics.clear();
	events_dropped = 0;
	callbacks_disabled = 0;
}

void PushDiagnosticsTable(lua_State *L, ModDiagnostics *diagnostics) {
	lua_newtable(L);
	lua_pushlightuserdata(L, diagnostics);
	lua_pushcclosure(L, LuaCounter, 1);
	lua_setfield(L, -2, "counter");
	lua_pushlightuserdata(L, diagnostics);
	lua_pushcclosure(L, LuaMetric, 1);
	lua_setfield(L, -2, "metric");
	lua_pushlightuserdata(L, diagnostics);
	lua_pushcclosure(L, LuaReport, 1);
	lua_setfield(L, -2, "report");
	lua_pushlightuserdata(L, diagnostics);
	lua_pushcclosure(L, LuaReport, 1);
	lua_setfield(L, -2, "snapshot");
	lua_pushlightuserdata(L, diagnostics);
	lua_pushcclosure(L, LuaReset, 1);
	lua_setfield(L, -2, "reset");
}

} // namespace vangers::script
