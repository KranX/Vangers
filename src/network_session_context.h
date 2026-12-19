#ifndef VANGERS_NETWORK_SESSION_CONTEXT_H
#define VANGERS_NETWORK_SESSION_CONTEXT_H

#include "network_object_store.h"

namespace vangers::network {

// Per-session network state. The store is injected into network processing
// and presentation adapters instead of being a process-wide object.
struct NetworkSessionContext {
	NetworkObjectStore objects;
};

} // namespace vangers::network

#endif // VANGERS_NETWORK_SESSION_CONTEXT_H
