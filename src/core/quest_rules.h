#ifndef VANGERS_CORE_QUEST_RULES_H
#define VANGERS_CORE_QUEST_RULES_H

namespace vangers::core {

// UVS_KRON_FLAG values used by tabutask KILL matching. The 0x000000F0 group
// is the mech origin; the 0x00000F00 group is the race/cycle origin.
enum KronFlag : int {
	KronSpetle = 0x00000001,
	KronFly = 0x00000002,
	KronRitual = 0x00000004,
	KronRaffa = 0x00000008,
	KronElipod = 0x00000010,
	KronBeebo = 0x00000020,
	KronZeex = 0x00000040,
	KronAlien = 0x00000080,
	KronElerec = 0x00000100,
	KronPip = 0x00000200,
	KronKern = 0x00000400,
	KronZeexL = 0x00000800,
};

// Mask built when a vanger is killed. Race status wins over the world/cycle
// origin; the mech color then adds the origin flag.
int BuildKillMask(
	bool race,
	bool race_hunter,
	int mechos_color,
	int current_world,
	int current_cycle
);

// KILL tabutasks compare only the 0x000000F0 and 0x00000F00 groups. A zero
// group in the requirement matches every kill.
bool KillFlagsMatch(int need_flags, int kill_mask);

// Adds `delta` to a tabutask counter. Returns the new value, or zero and sets
// `completed` when the counter reaches `item_count`.
int AdvanceTabuTask(int real_count, int item_count, int delta, bool *completed);

// Good/bad tabutask completion moves luck by the task value, clamped to
// 0..100.
int AdjustTabuTaskLuck(int luck, int task_luck, bool good);

// Packs the tabutask status into the high word of the ActInt parameter.
int MarkTabuTask(int param2, int status);

// Harvest delivery counts the base goods plus five points per matching
// special item.
int HarvestGoodsCount(int base_count, int special_count);

// Rating/score award for a harvest delivery.
int HarvestReward(int count);

// Race delivery refund for redundant goods: (count - 1) * sell_price.
int RaceCreditsRefund(int count, int sell_price);

} // namespace vangers::core

#endif // VANGERS_CORE_QUEST_RULES_H
