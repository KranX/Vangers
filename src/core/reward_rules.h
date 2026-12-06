#ifndef VANGERS_CORE_REWARD_RULES_H
#define VANGERS_CORE_REWARD_RULES_H

namespace vangers::core {

// Winner luck: when there is at least one previous racer, add the number of
// beaten racers (total - first) and cap at 100.
int ApplyLuckWin(int luck, int total, int first);

// Luck penalties are clamped at zero.
int ApplyLuckPenalty(int luck, int amount);

// Every 20 delivered goods raise the dialogue bonus level by one.
int NextGoodsBonus(int total, int bonus);
bool GoodsBonusReady(int total, int bonus);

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
