#ifndef VANGERS_CORE_REWARD_RULES_H
#define VANGERS_CORE_REWARD_RULES_H

namespace vangers::core {

// Ranger promotion threshold and the legacy shape values touched by rating.
constexpr int kRangerMax = 15;
enum VangerShape : int {
	VangerShapeGamer = 1,
	VangerShapeBunchSlave = 2,
	VangerShapeAssasin = 3,
	VangerShapeRanger = 4,
	VangerShapeThief = 5,
	VangerShapeKiller = 6,
	VangerShapeCaravan = 7,
	VangerShapeGamerSlave = 8,
	VangerShapeTabutask = 9,
	VangerShapeNetwork = 10,
};

struct RatingResult {
	int rating = 0;
	int shape = 0;
};

// Winner luck: when there is at least one previous racer, add the number of
// beaten racers (total - first) and cap at 100.
int ApplyLuckWin(int luck, int total, int first);

// Luck penalties are clamped at zero.
int ApplyLuckPenalty(int luck, int amount);

// Tabutask BAD/GOOD status adjusts luck by the task's luck value, clamped to
// [0, 100].
int ApplyTabutaskLuck(int luck, int tabu_luck, bool bad);

// Adds rating points. Raffa mechs reset rating and become bunch slaves;
// thieves and caravans keep their shape; otherwise rating at or above the
// ranger threshold promotes the vanger and keeps the remainder.
RatingResult AdvanceRating(int rating, int delta, bool is_raffa, int shape);

// Home arrival rating bonus by shape and cargo state.
int HomeArrivalBonus(int shape, bool has_goods);

// Whether the home shop list is refreshed. Bunch slaves use their roll; rangers
// and tabutasks always refresh.
bool HomeArrivalUpdatesList(int shape, bool roll_true);

// Whether a caravan/thief sells one item into the home shop (RND(3) == 0).
bool HomeArrivalSellsItem(int shape, bool roll_true);

enum class RangerHomeOutcome {
	None,
	BunchSlave,
	Fatality,
};

// Ranger home outcome. The caller rolls the second value only when the first
// roll is non-zero, matching the legacy else-if.
RangerHomeOutcome RangerHomeOutcomeForRolls(bool first_zero, bool second_zero);

// First visit to a town adds 2 dominance, capped at 100.
int VisitDominance(int dominance);

// Every 20 delivered goods raise the dialogue bonus level by one.
int NextGoodsBonus(int total, int bonus);
bool GoodsBonusReady(int total, int bonus);

// Legacy GAME_RAITING values for race placements (one-based results).
constexpr int kVraceVanger = 6;

enum GameRewardKind : int {
	GameRewardEleech = 1,
	GameRewardPipetka = 2,
	GameRewardKernoboo = 3,
	GameRewardWeezyk = 4,
};

struct GameReward {
	int rating = 0;
	int credits = 0;
};

// Rating points and prize credits for a finished cult game. Unknown kinds and
// results below one award nothing; placement arrays are bounded like the
// legacy `uvsChangeRaiting`.
GameReward GameResultReward(int game_kind, int result);

// Legacy harvest placement:
//   count = 1;
//   for i < player_index: score[i] >= player_score -> count++
//   for i >= player_index: score[i] > player_score -> count++
// `player_index` is the zero-based slot of the player in `scores`.
int HarvestPlace(const int *scores, int total, int player_index, int player_score);
int HarvestPlace(
	const unsigned char *scores,
	int total,
	int player_index,
	int player_score
);

} // namespace vangers::core

#endif // VANGERS_CORE_REWARD_RULES_H
