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

DoorTransition TickDoor(
	bool frozen,
	bool go_finish,
	int mode,
	int lock_flags,
	int time,
	bool process_flag,
	int touch_count,
	bool hold_open
) {
	DoorTransition result;
	result.mode = mode;
	result.time = time;
	result.process_flag = process_flag;
	result.num_touch_objects = touch_count;
	if (frozen) {
		result.reset = mode != kDoorModeWait;
		result.mode = kDoorModeWait;
		result.time = 0;
		result.process_flag = false;
		result.num_touch_objects = 0;
		result.hide = true;
		return result;
	}
	if (!go_finish) {
		return result;
	}
	result.process_flag = false;
	if (time > 0) {
		result.time = time - 1;
		result.clear_touch = true;
		return result;
	}
	if (touch_count != 0) {
		if (DoorCanOpen(mode, lock_flags)) {
			result.mode = kDoorModeOpen;
			result.activate = true;
			result.process_flag = true;
			result.sound = true;
		}
		result.clear_touch = true;
		return result;
	}
	if (!hold_open && DoorCanClose(mode, lock_flags)) {
		result.mode = kDoorModeWait;
		result.deactivate = true;
		result.process_flag = true;
		result.sound = true;
	}
	return result;
}

ImpulseTransition TickImpulseEscave(
	bool frozen,
	int use_flag,
	bool action_flag,
	bool door_processing,
	int door_mode
) {
	ImpulseTransition result;
	result.use_flag = use_flag;
	result.action_flag = action_flag;
	if (frozen) {
		if (use_flag != 0) {
			result.release = true;
			result.use_flag = 0;
			result.disable_impulse = true;
			result.action_flag = false;
		}
		return result;
	}
	switch (use_flag) {
	case 0:
		if (door_mode != kDoorModeWait) {
			result.lock = true;
			result.use_flag = 1;
		}
		break;
	case 1:
		if (door_mode == kDoorModeWait && !door_processing) {
			result.release = true;
			result.use_flag = 0;
			result.disable_impulse = true;
		} else if (action_flag && !door_processing && door_mode == kDoorModeOpen) {
			result.close_door = true;
		}
		result.action_flag = false;
		break;
	case 2:
		if (door_mode == kDoorModeWait && !door_processing) {
			result.release = true;
			result.use_flag = 0;
			result.disable_impulse = true;
		}
		result.action_flag = false;
		break;
	default:
		break;
	}
	return result;
}

ImpulseTransition TickImpulseSpot(
	bool frozen,
	int use_flag,
	bool door_processing,
	int door_mode
) {
	ImpulseTransition result;
	result.use_flag = use_flag;
	if (frozen) {
		if (use_flag != 0) {
			result.release = true;
			result.use_flag = 0;
			result.disable_impulse = true;
			result.enable_action = true;
		}
		return result;
	}
	switch (use_flag) {
	case 0:
		if (door_mode != kDoorModeWait) {
			result.lock = true;
			result.use_flag = 1;
			result.disable_action = true;
		}
		break;
	case 1:
		if (door_mode == kDoorModeWait && !door_processing) {
			result.release = true;
			result.use_flag = 0;
			result.enable_action = true;
		}
		break;
	case 2:
		if (door_mode == kDoorModeWait && !door_processing) {
			result.release = true;
			result.use_flag = 0;
			result.disable_impulse = true;
			result.enable_action = true;
		}
		break;
	default:
		break;
	}
	return result;
}

SignPlayTransition TickSignPlay(
	bool frozen,
	bool go_finish,
	int mode,
	int time,
	int replay_count,
	int num_replay,
	int active_ticks,
	int deactive_ticks
) {
	SignPlayTransition result;
	result.mode = mode;
	result.time = time;
	result.replay_count = replay_count;
	if (frozen) {
		result.reset = mode != kDoorModeWait;
		result.mode = kDoorModeWait;
		result.time = 0;
		return result;
	}
	if (mode != kDoorModeOpen || !go_finish) {
		return result;
	}
	if (replay_count >= num_replay) {
		result.mode = kDoorModeWait;
		return result;
	}
	if (time > 0) {
		result.time = time - 1;
		return result;
	}
	if (replay_count & 1) {
		result.activate = true;
		result.time = active_ticks;
	} else {
		result.deactivate = true;
		result.time = deactive_ticks;
	}
	++result.replay_count;
	result.sound = true;
	return result;
}

SensorRandomizeAction PlanSensorRandomize(int roll6) {
	switch (roll6) {
	case 0:
		return SensorRandomizeAction::ChargeWeapons;
	case 1:
		return SensorRandomizeAction::DischargeWeapons;
	case 2:
		return SensorRandomizeAction::FillEnergy;
	case 3:
		return SensorRandomizeAction::EmptyEnergy;
	case 4:
		return SensorRandomizeAction::ChargeRigs;
	case 5:
	default:
		return SensorRandomizeAction::DischargeRigs;
	}
}

SensorLuckOutcome PlanSensorLuck(
	bool tiristor,
	int luck,
	int roll,
	int ai_cut_luck,
	bool door_open
) {
	if (luck > 0) {
		if (roll <= ai_cut_luck) {
			return tiristor ? SensorLuckOutcome::OpenTiristor
							: SensorLuckOutcome::ToggleDoor;
		}
		return SensorLuckOutcome::DisableSensors;
	}
	if (luck >= -ai_cut_luck) {
		if (tiristor) {
			return door_open ? SensorLuckOutcome::None
							 : SensorLuckOutcome::OpenTiristor;
		}
		return SensorLuckOutcome::ToggleDoor;
	}
	return SensorLuckOutcome::None;
}

bool OxygenCheckpointReady(int checkpoint_data, int checkpoint_count) {
	return checkpoint_data == checkpoint_count;
}

bool ArmorSensorRestoreNeeded(int armor, int max_armor) {
	return armor < max_armor;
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
