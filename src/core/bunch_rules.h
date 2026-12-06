#ifndef VANGERS_CORE_BUNCH_RULES_H
#define VANGERS_CORE_BUNCH_RULES_H

namespace vangers::core {

// One tick of the bunch resource/cirt timers. `dolly_unavailable` forces the
// cirt counter to complete immediately, matching the legacy `cv = mv + 1`
// shortcut. Stage selection and world callbacks stay in the caller.
struct BunchCycleTransition {
	int resource = 0;
	bool reroll_resource = false;
	int cirt_q = 0;
	bool cycle_complete = false;
	bool update_resource = false;
	bool end_game = false;
};

BunchCycleTransition TickBunchCycle(
	bool unable,
	int resource,
	int cirt_q,
	int cirt_max,
	bool dolly_unavailable,
	bool has_game,
	bool network
);

// Legacy bunch stage advance: start after the current stage, wrap at
// `cycle_count`, skip unavailable dollying stages, and report -1 when every
// stage is unavailable (after one extra probe, matching the original loop).
template <typename IsUnavailable>
int NextAvailableStage(int current_stage, int cycle_count, IsUnavailable is_unavailable) {
	if (cycle_count <= 0) {
		return -1;
	}

	int stage = current_stage % cycle_count;
	if (stage < 0) {
		stage += cycle_count;
	}
	int next = stage + 1;
	if (next == cycle_count) {
		next = 0;
	}

	int steps = 0;
	while (is_unavailable(next)) {
		++next;
		if (next == cycle_count) {
			next = 0;
		}
		++steps;
		if (steps > cycle_count) {
			return -1;
		}
	}
	return next;
}

} // namespace vangers::core

#endif // VANGERS_CORE_BUNCH_RULES_H
