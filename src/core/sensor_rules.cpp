#include "sensor_rules.h"

namespace vangers::core {

bool TrapTriggers(int distance, int radius) {
	return distance > 0 && distance < radius;
}

int TrapImpulse(int distance, int radius, int base_impulse) {
	if (!TrapTriggers(distance, radius)) {
		return 0;
	}
	return base_impulse * (radius - distance) / distance;
}

} // namespace vangers::core
