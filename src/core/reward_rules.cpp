#include "reward_rules.h"

namespace vangers::core {

int ApplyLuckWin(int luck, int total, int first) {
	if (total > 0 && total - first > 0) {
		luck += total - first;
		if (luck > 100) {
			luck = 100;
		}
	}
	return luck;
}

int ApplyLuckPenalty(int luck, int amount) {
	luck -= amount;
	if (luck < 0) {
		luck = 0;
	}
	return luck;
}

RatingResult AdvanceRating(int rating, int delta, bool is_raffa, int shape) {
	rating += delta;
	if (is_raffa) {
		return RatingResult{0, VangerShapeBunchSlave};
	}
	if (shape == VangerShapeThief || shape == VangerShapeCaravan) {
		return RatingResult{rating, shape};
	}
	if (rating >= kRangerMax) {
		rating -= kRangerMax;
		shape = VangerShapeRanger;
	}
	return RatingResult{rating, shape};
}

int HomeArrivalBonus(int shape, bool has_goods) {
	switch (shape) {
	case VangerShapeBunchSlave:
		return has_goods ? 10 : 2;
	case VangerShapeCaravan:
	case VangerShapeRanger:
	case VangerShapeThief:
		return has_goods ? 5 : 0;
	default:
		return 0;
	}
}

bool HomeArrivalUpdatesList(int shape, bool roll_true) {
	switch (shape) {
	case VangerShapeBunchSlave:
		return roll_true;
	case VangerShapeRanger:
		return true;
	default:
		return false;
	}
}

bool HomeArrivalSellsItem(int shape, bool roll_true) {
	if (shape == VangerShapeCaravan || shape == VangerShapeThief) {
		return roll_true;
	}
	return false;
}

RangerHomeOutcome RangerHomeOutcomeForRolls(bool first_zero, bool second_zero) {
	if (first_zero) {
		return RangerHomeOutcome::BunchSlave;
	}
	if (second_zero) {
		return RangerHomeOutcome::Fatality;
	}
	return RangerHomeOutcome::None;
}

int VisitDominance(int dominance) {
	dominance += 2;
	if (dominance > 100) {
		dominance = 100;
	}
	return dominance;
}

int NextGoodsBonus(int total, int bonus) {
	if (total >= bonus * 20) {
		return bonus + 1;
	}
	return bonus;
}

bool GoodsBonusReady(int total, int bonus) {
	return total >= bonus * 20;
}

int HarvestPlace(const int *scores, int total, int player_index, int player_score) {
	if (scores == nullptr || total <= 0) {
		return 1;
	}
	if (player_index < 0) {
		player_index = 0;
	}
	if (player_index >= total) {
		player_index = total - 1;
	}

	int count = 1;
	for (int i = 0; i < player_index; ++i) {
		if (scores[i] >= player_score) {
			++count;
		}
	}
	for (int i = player_index; i < total; ++i) {
		if (scores[i] > player_score) {
			++count;
		}
	}
	return count;
}

int HarvestPlace(
	const unsigned char *scores,
	int total,
	int player_index,
	int player_score
) {
	if (scores == nullptr || total <= 0) {
		return 1;
	}
	if (player_index < 0) {
		player_index = 0;
	}
	if (player_index >= total) {
		player_index = total - 1;
	}

	int count = 1;
	for (int i = 0; i < player_index; ++i) {
		if (scores[i] >= player_score) {
			++count;
		}
	}
	for (int i = player_index; i < total; ++i) {
		if (scores[i] > player_score) {
			++count;
		}
	}
	return count;
}

} // namespace vangers::core
