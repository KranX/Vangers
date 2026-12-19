#include "legacy_state.h"
#include <iostream>
#include "../uvs/univang.h"

namespace vangers::legacy {

LegacyRuntime &runtime() {
	static LegacyRuntime state;
	return state;
}

uvsGamerResult &gamer_result() {
	static uvsGamerResult result;
	return result;
}

uvsContimer &con_timer() {
	static uvsContimer timer;
	return timer;
}

} // namespace vangers::legacy

// Small bridge for libraries (for example xgraph) that cannot include the
// legacy state header. Replaced by a proper render/world context later.
int getCurWorldId() {
	return vangers::legacy::current_world();
}
