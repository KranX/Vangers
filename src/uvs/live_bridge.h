#ifndef VANGERS_UVS_LIVE_BRIDGE_H
#define VANGERS_UVS_LIVE_BRIDGE_H

#include <cstdint>

struct uvsVanger;

// Optional scripting bridge for the live game. It is enabled with the
// VANGERS_LIVE_SCRIPTING environment variable, mirrors the real uvsVanger list
// into vangers.game snapshots and applies validated item commands.
void uvsLiveScriptingTick(std::uint64_t tick);

// Reads current/max armor from the active ActionDispatcher unit that owns the
// uvsVanger. Returns zero when the actor has no live unit.
void uvsLiveGetArmor(const uvsVanger *vanger, int *armor, int *max_armor);

#endif // VANGERS_UVS_LIVE_BRIDGE_H
