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

ElevatorAction TickElevator(
	bool use_flag,
	bool action_flag,
	bool door_has_touch,
	bool door_processing,
	int door_mode
) {
	if (use_flag) {
		if (!door_has_touch) {
			return ElevatorAction::Release;
		}
		if (action_flag && !door_processing && door_mode == kDoorModeOpen) {
			return ElevatorAction::CloseDoor;
		}
		return ElevatorAction::None;
	}
	return door_has_touch ? ElevatorAction::Lock : ElevatorAction::None;
}

ElevatorAction TickEscave(
	bool use_flag,
	bool door_processing,
	int door_mode,
	bool last_open
) {
	if (use_flag) {
		if (door_mode == kDoorModeWait && !door_processing && !last_open) {
			return ElevatorAction::Release;
		}
		return ElevatorAction::None;
	}
	return door_mode != kDoorModeWait ? ElevatorAction::Lock : ElevatorAction::None;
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

TiristorTransition TickTiristor(
	bool frozen,
	bool go_finish,
	int mode,
	int lock_flags,
	int touch_count
) {
	TiristorTransition result;
	result.mode = mode;
	if (frozen) {
		result.deactivate = mode != kDoorModeWait;
		result.mode = kDoorModeWait;
		result.clear_touch = true;
		return result;
	}
	if (!go_finish) {
		return result;
	}
	result.clear_touch = true;
	if (TiristorCanOpen(mode, lock_flags, touch_count)) {
		result.mode = kDoorModeOpen;
		result.process_flag = true;
		result.activate = true;
		result.sound = true;
	}
	return result;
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
