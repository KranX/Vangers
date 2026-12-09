#ifndef VANGERS_CORE_SENSOR_RULES_H
#define VANGERS_CORE_SENSOR_RULES_H

namespace vangers::core {

// EngineModeList values used by door/tiristor helpers.
constexpr int kDoorModeWait = 6;
constexpr int kDoorModeOpen = 7;
constexpr int kDoorOpenLock = 1;
constexpr int kDoorCloseLock = 2;

// CyclicEngine modes.
constexpr int kCyclicAcceptProcess = 0;
constexpr int kCyclicAcceptDelay = 1;
constexpr int kCyclicAcceptProcessEnd = 2;
constexpr int kCyclicSendProcess = 3;

struct CyclicTransition {
	int mode = kCyclicSendProcess;
	int time = 0;
	bool activate = false;
	bool deactivate = false;
	bool sound = false;
};

// Advances the cyclic sensor mode machine by one finished-animation tick.
// Geometry/frozen checks stay in the caller.
CyclicTransition TickCyclic(
	int mode,
	int time,
	int deactive_time,
	int active_time,
	double time_coefficient
);

enum class ElevatorAction {
	None,
	Release,
	Lock,
	CloseDoor,
};

// Elevator center logic. `door_has_touch` is DoorLink->NumTouchObject != 0,
// `door_processing` is DoorLink->ProcessFlag != 0.
ElevatorAction TickElevator(
	bool use_flag,
	bool action_flag,
	bool door_has_touch,
	bool door_processing,
	int door_mode
);

// Escave center logic. `last_open` is the Active() latch cleared each tick.
ElevatorAction TickEscave(
	bool use_flag,
	bool door_processing,
	int door_mode,
	bool last_open
);

// Legacy cyclic sensor delay in game ticks: round((delay + 1) * coefficient),
// at least one tick.
int CyclicDelayTicks(int legacy_delay, double time_coefficient);

// Door opens when the current phase is not open and the open-lock bit is clear.
bool DoorCanOpen(int mode, int lock_flags);

// Door closes when the current phase is not waiting and the close-lock bit is
// clear.
bool DoorCanClose(int mode, int lock_flags);

// Tiristor opens on a touch under the same open-lock condition as a door.
bool TiristorCanOpen(int mode, int lock_flags, int touch_count);

struct TiristorTransition {
	int mode = kDoorModeWait;
	bool process_flag = false;
	bool activate = false;
	bool deactivate = false;
	bool sound = false;
	bool clear_touch = false;
};

// Advances the tiristor latch. `go_finish` is MLLink->isGoFinish(); network
// synchronization stays in the caller.
TiristorTransition TickTiristor(
	bool frozen,
	bool go_finish,
	int mode,
	int lock_flags,
	int touch_count
);

struct DoorTransition {
	int mode = kDoorModeWait;
	int time = 0;
	bool process_flag = false;
	int num_touch_objects = 0;
	bool hide = false;
	bool activate = false;
	bool deactivate = false;
	bool reset = false;
	bool sound = false;
	bool clear_touch = false;
};

// Advances the door latch. `go_finish` is MLLink->isGoFinish(); network
// synchronization stays in the caller. `reset` means a frozen latch was
// forced back to wait without a close animation sound.
DoorTransition TickDoor(
	bool frozen,
	bool go_finish,
	int mode,
	int lock_flags,
	int time,
	bool process_flag,
	int touch_count,
	bool hold_open = false
);

struct ImpulseTransition {
	int use_flag = 0;
	bool action_flag = false;
	bool release = false;
	bool lock = false;
	bool close_door = false;
	bool disable_impulse = false;
	bool enable_action = false;
	bool disable_action = false;
};

// Impulse escave/spot latch. `door_processing` is DoorLink->ProcessFlag != 0.
ImpulseTransition TickImpulseEscave(
	bool frozen,
	int use_flag,
	bool action_flag,
	bool door_processing,
	int door_mode
);

ImpulseTransition TickImpulseSpot(
	bool frozen,
	int use_flag,
	bool door_processing,
	int door_mode
);

struct SignPlayTransition {
	int mode = kDoorModeWait;
	int time = 0;
	int replay_count = 0;
	bool activate = false;
	bool deactivate = false;
	bool reset = false;
	bool sound = false;
};

// Advances the sign-play sequencer. Delays are already converted to ticks by
// the caller.
SignPlayTransition TickSignPlay(
	bool frozen,
	bool go_finish,
	int mode,
	int time,
	int replay_count,
	int num_replay,
	int active_ticks,
	int deactive_ticks
);

enum class SensorRandomizeAction {
	ChargeWeapons,
	DischargeWeapons,
	FillEnergy,
	EmptyEnergy,
	ChargeRigs,
	DischargeRigs,
};

// RANDOMIZE_UPDATE station roll: RND(6) selects the parameter it changes.
SensorRandomizeAction PlanSensorRandomize(int roll6);

enum class SensorLuckOutcome {
	None,
	ToggleDoor,
	DisableSensors,
	OpenTiristor,
};

// Door/tiristor luck check used by the SENSOR touch branch. `roll` is RND(luck)
// when luck is positive and zero otherwise; `door_open` is the current mode.
SensorLuckOutcome PlanSensorLuck(
	bool tiristor,
	int luck,
	int roll,
	int ai_cut_luck,
	bool door_open
);

// OXIGEN_UPDATE checkpoint gate.
bool OxygenCheckpointReady(int checkpoint_data, int checkpoint_count);

// ARMOR_UPDATE station restores only when armor is below max.
bool ArmorSensorRestoreNeeded(int armor, int max_armor);

// Legacy trap/explosion area: only positive distances strictly inside the
// radius are affected.
bool TrapTriggers(int distance, int radius);

// Impulse falls off as base * (radius - distance) / distance. Callers must
// check TrapTriggers first; out-of-range distances return zero.
int TrapImpulse(int distance, int radius, int base_impulse);

} // namespace vangers::core

#endif // VANGERS_CORE_SENSOR_RULES_H
