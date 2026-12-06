#include "quest_rules.h"

namespace vangers::core {

int BuildKillMask(
	bool race,
	bool race_hunter,
	int mechos_color,
	int current_world,
	int current_cycle
) {
	int mask = 0;
	if (race) {
		mask |= KronElerec;
	} else if (race_hunter) {
		mask |= KronZeexL;
	} else if (current_world == 1 && current_cycle == 1) {
		mask |= KronPip;
	} else if (current_world == 1 && current_cycle == 2) {
		mask |= KronKern;
	}

	switch (mechos_color) {
	case 0:
		mask |= KronElipod;
		break;
	case 1:
		mask |= KronBeebo;
		break;
	case 2:
		mask |= KronZeex;
		break;
	default:
		break;
	}
	return mask;
}

bool KillFlagsMatch(int need_flags, int kill_mask) {
	constexpr int kMechGroup = 0x000000F0;
	constexpr int kOriginGroup = 0x00000F00;
	if ((need_flags & kMechGroup) != 0 && (kill_mask & kMechGroup) == 0) {
		return false;
	}
	if ((need_flags & kOriginGroup) != 0 && (kill_mask & kOriginGroup) == 0) {
		return false;
	}
	return true;
}

int AdvanceTabuTask(int real_count, int item_count, int delta, bool *completed) {
	if (completed != nullptr) {
		*completed = false;
	}
	const int next = real_count + delta;
	if (next >= item_count) {
		if (completed != nullptr) {
			*completed = true;
		}
		return 0;
	}
	return next;
}

int AdjustTabuTaskLuck(int luck, int task_luck, bool good) {
	if (good) {
		luck += task_luck;
		if (luck > 100) {
			luck = 100;
		}
	} else {
		luck -= task_luck;
		if (luck < 0) {
			luck = 0;
		}
	}
	return luck;
}

int MarkTabuTask(int param2, int status) {
	return param2 | (status << 16);
}

int HarvestGoodsCount(int base_count, int special_count) {
	return base_count + 5 * special_count;
}

int HarvestReward(int count) {
	constexpr int kRaceScore = 10;
	return kRaceScore * count;
}

int RaceCreditsRefund(int count, int sell_price) {
	return (count - 1) * sell_price;
}

} // namespace vangers::core
