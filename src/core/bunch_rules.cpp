#include "bunch_rules.h"

namespace vangers::core {

BunchCycleTransition TickBunchCycle(
	bool unable,
	int resource,
	int cirt_q,
	int cirt_max,
	bool dolly_unavailable,
	bool has_game,
	bool network
) {
	BunchCycleTransition result;
	result.resource = resource;
	result.cirt_q = cirt_q;
	if (unable) {
		return result;
	}

	result.resource = resource - 1;
	result.reroll_resource = result.resource < 0;

	int cv = cirt_q;
	if (dolly_unavailable) {
		cv = cirt_max + 1;
	}
	if (cv >= cirt_max) {
		result.cycle_complete = true;
		result.update_resource = true;
		result.end_game = has_game && !network;
		cv -= cirt_max;
	}
	result.cirt_q = cv;
	return result;
}

} // namespace vangers::core
