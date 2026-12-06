#include "sensor_rules.h"

#include <cmath>

namespace vangers::core {

int CyclicDelayTicks(int legacy_delay, double time_coefficient) {
	const int ticks = static_cast<int>(std::round((legacy_delay + 1) * time_coefficient));
	return ticks > 0 ? ticks : 1;
}

CyclicTransition TickCyclic(
	int mode,
	int time,
	int deactive_time,
	int active_time,
	double time_coefficient
) {
	CyclicTransition result;
	result.mode = mode;
	result.time = time;
	switch (mode) {
	case kCyclicAcceptProcess:
		result.time = time + 1;
		if (result.time >= CyclicDelayTicks(deactive_time, time_coefficient)) {
			result.mode = kCyclicAcceptDelay;
			result.time = 0;
			result.activate = true;
			result.sound = true;
		}
		break;
	case kCyclicAcceptDelay:
		result.mode = kCyclicAcceptProcessEnd;
		break;
	case kCyclicAcceptProcessEnd:
		result.time = time + 1;
		if (result.time >= CyclicDelayTicks(active_time, time_coefficient)) {
			result.mode = kCyclicSendProcess;
			result.time = 0;
			result.deactivate = true;
			result.sound = true;
		}
		break;
	case kCyclicSendProcess:
		result.mode = kCyclicAcceptProcess;
		break;
	default:
		break;
	}
	return result;
}

bool DoorCanOpen(int mode, int lock_flags) {
	return mode != kDoorModeOpen && (lock_flags & kDoorOpenLock) == 0;
}

bool DoorCanClose(int mode, int lock_flags) {
	return mode != kDoorModeWait && (lock_flags & kDoorCloseLock) == 0;
}

bool TiristorCanOpen(int mode, int lock_flags, int touch_count) {
	return touch_count != 0 && DoorCanOpen(mode, lock_flags);
}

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
