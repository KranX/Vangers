#include "clock_rules.h"

namespace vangers::core {

ClockStep AdvanceClock(const ClockState &state) {
	ClockStep step;
	step.state = state;
	step.state.counter++;
	step.state.sec++;

	if (step.state.sec == 60) {
		step.state.sec = 0;
		step.events.cirt_tick = true;
		step.state.min++;

		if (step.state.min == 60) {
			step.state.min = 0;
			step.events.minute = true;
			step.events.dominance_decay = (step.state.hour & 1) != 0;
			step.events.update_resources = true;
			step.events.mech_change = true;
			step.events.mech_change_hour = step.state.hour;

			step.state.hour++;
			if (step.state.hour == 24) {
				step.state.hour = 0;
				step.state.day++;
				if (step.state.day == 1000) {
					step.state.day = 0;
				}
				step.events.day_change = true;
				step.events.restore_tabutasks = (step.state.day & 3) == 0;
			}
		}
	}

	return step;
}

} // namespace vangers::core
