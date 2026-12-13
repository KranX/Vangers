#ifndef VANGERS_NETWORK_LIVE_H
#define VANGERS_NETWORK_LIVE_H

namespace vangers::script {
class LiveScriptSession;
}

// Installs the replicated entity bridge on a live script session. No-op when
// the build or runtime has no live scripting. Declared separately so the uvs
// bridge does not need to include the full network header.
void NetworkAttachLiveSession(vangers::script::LiveScriptSession *session);

#endif // VANGERS_NETWORK_LIVE_H
