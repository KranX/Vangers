#ifndef VANGERS_CORE_CLOCK_RULES_H
#define VANGERS_CORE_CLOCK_RULES_H

namespace vangers::core {

struct ClockState {
	int counter = 0;
	int sec = 0;
	int min = 0;
	int hour = 0;
	int day = 0;
};

struct ClockEvents {
	bool cirt_tick = false;
	bool minute = false;
	bool dominance_decay = false;
	bool update_resources = false;
	bool mech_change = false;
	int mech_change_hour = 0;
	bool day_change = false;
	bool restore_tabutasks = false;
};

struct ClockStep {
	ClockState state;
	ClockEvents events;
};

// uvsContimer::Quant. The caller applies the engine callbacks indicated by
// ClockEvents; `mech_change_hour` is the pre-increment hour.
ClockStep AdvanceClock(const ClockState &state);

} // namespace vangers::core

#endif // VANGERS_CORE_CLOCK_RULES_H
