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
) {	BunchCycleTransition result;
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

int BunchCirtDecay(int cirt_q, bool current_stage, int counter, int cycle_time) {
	if (!current_stage && cycle_time > 0 && counter % cycle_time == 0) {
		return cirt_q >> 1;
	}
	return cirt_q;
}

bool CanStartCultGame(
	bool has_game,
	int goods_end,
	int goods_beg,
	int total,
	bool is_race,
	bool town_match
) {
	if (!has_game || goods_end == 0 || goods_beg == 0) {
		return false;
	}
	if (total > kRaceVangerLimit) {
		return false;
	}
	return is_race && town_match;
}

RealHunterDecision DecideRealHunter(
	bool dolly_unavailable,
	bool has_game,
	bool is_race,
	bool started,
	bool has_start_goods
) {
	RealHunterDecision decision;
	if (dolly_unavailable || !has_game) {
		return decision;
	}
	if (is_race && started) {
		decision.active = true;
		decision.give_start_goods = has_start_goods;
	}
	return decision;
}

} // namespace vangers::core
