#ifndef VANGERS_NETWORK_LIVE_H
#define VANGERS_NETWORK_LIVE_H

#include <cstdint>

namespace vangers::script {
class LiveScriptSession;
}

// Installs the replicated entity bridge on a live script session. No-op when
// the build or runtime has no live scripting. Declared separately so the uvs
// bridge does not need to include the full network header.
void NetworkAttachLiveSession(vangers::script::LiveScriptSession *session);

// Refreshes the active game-mode context before a script tick. The network
// layer owns the mode/config/host state; the script layer only dispatches the
// registered Lua hooks. No-op without live scripting.
void NetworkGameModeSyncLiveSession(
	vangers::script::LiveScriptSession *session,
	std::uint64_t tick
);

#endif // VANGERS_NETWORK_LIVE_H
