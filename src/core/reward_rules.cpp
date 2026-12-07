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

int ApplyTabutaskLuck(int luck, int tabu_luck, bool bad) {
	if (bad) {
		luck -= tabu_luck;
		if (luck < 0) {
			luck = 0;
		}
	} else {
		luck += tabu_luck;
		if (luck > 100) {
			luck = 100;
		}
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

EscaveDeparturePlan PlanEscaveDeparture(
	bool locked,
	bool world_locked,
	bool bunch_slave,
	bool ranger,
	int bunch_color
) {
	EscaveDeparturePlan plan;
	plan.can_leave = !locked && !world_locked;
	if (!plan.can_leave) {
		return plan;
	}
	plan.sell_mech = bunch_slave;
	plan.color = ranger ? 3 : bunch_color;
	return plan;
}

SneakLoss ApplySneakLoss(int sneak, int lost, int current, int previous) {
	SneakLoss result;
	result.sneak = sneak;
	result.lost = lost;
	if (current > previous) {
		result.sneak += current - previous;
	} else {
		result.lost -= current - previous;
	}
	return result;
}

HomeArrivalPlan PlanHomeArrival(int shape) {
	HomeArrivalPlan plan;
	switch (shape) {
	case VangerShapeTabutask:
		plan.finish_cult_game = true;
		plan.list_update = HomeListUpdate::Always;
		plan.free_items = true;
		break;
	case VangerShapeBunchSlave:
		plan.finish_cult_game = true;
		plan.rating_bonus = true;
		plan.list_update = HomeListUpdate::RollTwo;
		plan.free_items = true;
		break;
	case VangerShapeCaravan:
		plan.finish_cult_game = true;
		plan.rating_bonus = true;
		plan.sell_move_roll = true;
		break;
	case VangerShapeRanger:
		plan.finish_cult_game = true;
		plan.rating_bonus = true;
		plan.list_update = HomeListUpdate::Always;
		plan.free_items = true;
		plan.ranger_outcome = true;
		break;
	case VangerShapeThief:
		plan.arrest = true;
		plan.finish_cult_game = true;
		plan.rating_bonus = true;
		plan.sell_treasure_roll = true;
		break;
	default:
		break;
	}
	return plan;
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

GameReward GameResultReward(int game_kind, int result) {
	static const int kGameRating[] = {100, 50, 30, 10, 5, 1, 0};
	static const int kEleech[] = {2000, 1000, 300, 100, 50};
	static const int kPipetka[] = {1500, 1000, 500};
	static const int kKernoboo[] = {3000, 1000, 300};
	static const int kWeezyk[] = {5000};

	GameReward reward;
	if (result < 1) {
		return reward;
	}
	if (result <= kVraceVanger) {
		reward.rating = kGameRating[result - 1];
	}

	switch (game_kind) {
	case GameRewardEleech:
		if (result <= 5) {
			reward.credits = kEleech[result - 1];
		}
		break;
	case GameRewardPipetka:
		if (result <= 3) {
			reward.credits = kPipetka[result - 1];
		}
		break;
	case GameRewardKernoboo:
		if (result <= 3) {
			reward.credits = kKernoboo[result - 1];
		}
		break;
	case GameRewardWeezyk:
		if (result <= 1) {
			reward.credits = kWeezyk[result - 1];
		}
		break;
	default:
		break;
	}
	return reward;
}

} // namespace vangers::core
