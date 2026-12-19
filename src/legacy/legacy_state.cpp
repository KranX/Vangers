#include "legacy_state.h"

namespace vangers::legacy {

LegacyRuntime &runtime() {
	static LegacyRuntime state;
	return state;
}

} // namespace vangers::legacy

// Small bridge for libraries (for example xgraph) that cannot include the
// legacy state header. Replaced by a proper render/world context later.
int getCurWorldId() {
	return vangers::legacy::current_world();
}
