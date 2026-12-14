#ifndef VANGERS_SCRIPT_MOD_SANDBOX_H
#define VANGERS_SCRIPT_MOD_SANDBOX_H

#include <cstddef>
#include <cstdint>
#include <string>

struct lua_State;
struct lua_Debug;

namespace vangers::script {

// Allocator and VM budget state for a standalone mod schema/behavior sandbox.
// The state must outlive the Lua state created with it.
struct ModSandboxState {
	std::size_t memory_used = 0;
	std::size_t memory_limit = 64u * 1024u * 1024u;
	std::uint64_t instructions = 0;
	std::uint64_t instruction_budget = 0;
	std::uint64_t instruction_check_interval = 1'000;
};

void *ModSandboxAllocator(void *ud, void *ptr, std::size_t osize, std::size_t nsize);
void ModSandboxHook(lua_State *L, lua_Debug *debug);

// Creates a sandbox Lua state with the custom allocator attached to `state`.
lua_State *NewModSandboxState(ModSandboxState *state);

// Resets the phase instruction counter and enables the count hook.
void BeginModSandboxPhase(
	lua_State *L,
	ModSandboxState *state,
	std::uint64_t instruction_budget
);
void EndModSandboxPhase(lua_State *L);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SANDBOX_H
