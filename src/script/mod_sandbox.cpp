#include "mod_sandbox.h"

#include <algorithm>
#include <cstdlib>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {

void *ModSandboxAllocator(void *ud, void *ptr, std::size_t osize, std::size_t nsize) {
	auto *state = static_cast<ModSandboxState *>(ud);
	if (state == nullptr) {
		return nullptr;
	}
	if (nsize == 0) {
		const std::size_t released = std::min(osize, state->memory_used);
		state->memory_used -= released;
		std::free(ptr);
		return nullptr;
	}

	std::size_t base = state->memory_used;
	if (ptr != nullptr) {
		base = state->memory_used >= osize ? state->memory_used - osize : 0;
	}
	if (nsize > state->memory_limit || base > state->memory_limit - nsize) {
		return nullptr;
	}
	void *next = std::realloc(ptr, nsize);
	if (next == nullptr) {
		return nullptr;
	}
	state->memory_used = base + nsize;
	return next;
}

void ModSandboxHook(lua_State *L, lua_Debug *debug) {
	(void)debug;
	void *ud = nullptr;
	lua_getallocf(L, &ud);
	auto *state = static_cast<ModSandboxState *>(ud);
	if (state == nullptr) {
		return;
	}
	state->instructions += state->instruction_check_interval;
	if (state->instruction_budget > 0 &&
		state->instructions > state->instruction_budget) {
		luaL_error(L, "script_budget: instruction budget exceeded");
	}
}

lua_State *NewModSandboxState(ModSandboxState *state) {
	if (state == nullptr) {
		return nullptr;
	}
	state->memory_used = 0;
	state->instructions = 0;
	state->instruction_budget = 0;
	return lua_newstate(ModSandboxAllocator, state);
}

void BeginModSandboxPhase(
	lua_State *L,
	ModSandboxState *state,
	std::uint64_t instruction_budget
) {
	if (L == nullptr || state == nullptr) {
		return;
	}
	state->instructions = 0;
	state->instruction_budget = instruction_budget;
	const int interval = static_cast<int>(
		std::max<std::uint64_t>(1, state->instruction_check_interval)
	);
	lua_sethook(L, ModSandboxHook, LUA_MASKCOUNT, interval);
}

void EndModSandboxPhase(lua_State *L) {
	if (L != nullptr) {
		lua_sethook(L, nullptr, 0, 0);
	}
}

} // namespace vangers::script
