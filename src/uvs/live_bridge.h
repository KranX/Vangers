#ifndef VANGERS_UVS_LIVE_BRIDGE_H
#define VANGERS_UVS_LIVE_BRIDGE_H

#include <cstdint>

// Optional read-only scripting bridge for the live game. It is enabled with
// the VANGERS_LIVE_SCRIPTING environment variable and mirrors the real
// uvsVanger list into vangers.game snapshots. Commands are not applied yet.
void uvsLiveScriptingTick(std::uint64_t tick);

#endif // VANGERS_UVS_LIVE_BRIDGE_H
