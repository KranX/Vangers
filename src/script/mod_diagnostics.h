#ifndef VANGERS_SCRIPT_MOD_DIAGNOSTICS_H
#define VANGERS_SCRIPT_MOD_DIAGNOSTICS_H

#include <cstdint>
#include <map>
#include <string>

struct lua_State;

namespace vangers::script {

// Per-mod runtime diagnostics exposed as `ctx.diagnostics`. Diagnostics are
// development data: they are not hashed, saved or replicated.
struct ModDiagnostics {
	std::map<std::string, double> counters;
	std::map<std::string, double> metrics;
	std::uint64_t events_dropped = 0;
	std::uint64_t callbacks_disabled = 0;

	void Reset();
};

// Pushes the read/write diagnostics table for `diagnostics` (the table itself
// is exposed through the read-only `ctx` proxy). The pointer must outlive the
// Lua state or remain stable for the lifetime of the table (std::map nodes are
// stable).
void PushDiagnosticsTable(lua_State *L, ModDiagnostics *diagnostics);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_DIAGNOSTICS_H
