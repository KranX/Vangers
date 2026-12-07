#ifndef VANGERS_CORE_QUEST_RULES_H
#define VANGERS_CORE_QUEST_RULES_H

#include "reward_rules.h"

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

// uvsBunch::end_harvest applies the placement update only for a scored gamer
// result of the pipetka/kernoboo types.
bool ShouldApplyHarvestFinish(
	int result,
	int game_result,
	bool pipetka,
	bool kernoboo
);

// uvsVanger::get_list_from_ActInt treasure import: rubox entries are dropped
// from the treasure list and decrement the global rubox counter.
enum class TreasureImportItemAction {
	Keep,
	RemoveRubox,
};

TreasureImportItemAction PlanTreasureImportItem(bool rubox);

struct TreasureImportFinalizePlan {
	bool clear_import = false;
	bool stolen_penalty = false;
	bool reset_to_gamer = false;
};

// After the rubox pass any remaining treasure clears the stored treasure
// parameter. Without treasure, a stolen escave/spot item triggers the bunch
// kill flag and the dominance penalty, then points back at the gamer.
TreasureImportFinalizePlan PlanTreasureImportFinalize(
	bool has_treasure,
	bool has_item,
	bool treasure_was_stolen
);

// uvsBunch::end_harvest removes fly-farmer world objects and resets farmer AI
// units to their main order.
bool HarvestEndRemovesFlyFarmer(int object_type, int fly_farmer_type);
bool HarvestEndResetsFarmer(int ai_action, int farmer_action);

// uvsBunch::end_race removes the race start item when its type matches.
bool RaceEndClearsStartItem(int item_type, int goods_type);

struct RaceEndPenaltyPlan {
	bool apply = false;
	int luck = 0;
	int luck_message = 0;
	bool count_all = false;
	bool count_sucks = false;
	bool dead_eleech = false;
	bool dead_weezyk = false;
};

// uvsBunch::end_race destroyed-goods / gamer-eleech penalty: -10 luck clamped
// at zero, one all/sucks count, and the dead eleech/weezyk flag.
RaceEndPenaltyPlan PlanRaceEndPenalty(
	bool destroyed,
	bool get_eleech,
	bool eleech_goods,
	int luck
);

// uvsEscave::arrest moves every non-matching treasure into the shop.
bool ArrestTreasureToShop(int treasure_type, int escave_type);

enum class PassengerBountyKind {
	None,
	Eleepod,
	Beeboorat,
	Zeex,
};

struct PassengerBountyPlan {
	bool delivered = false;
	int credits = 0;
};

// ActInt passenger export: a matching undelivered passenger is removed for a
// fixed bounty (6000 eleepod, 2000 beeboorat, 5000 zeex).
PassengerBountyPlan PlanPassengerBounty(
	PassengerBountyKind kind,
	bool abort,
	int task_id,
	int param_high
);

// ActInt goods export: eleech/weezyk sell price scales by min(param1 low
// word + 1, 3); a matching GOOD tabutask sells for its task cash.
int GoodPriceCoefficient(int param_low);

bool TabutaskCashEligible(
	int id,
	int task_id,
	int task_count,
	int actint_type,
	int good_type
);

struct TabutaskItemScan {
	bool activate = false;
	bool pending = false;
};

// ActInt inventory import: a TABUTASK item with an empty status word activates
// its task; only an unstarted task becomes the pending map marker.
TabutaskItemScan PlanTabutaskItemScan(
	bool is_tabutask,
	bool high_word_zero,
	bool status_zero
);

struct HarvestDeliveryPlan {
	bool accept = false;
	int reward = 0;
};

// uvsBunch::bring_harvest_GOODS: matching end town with at least one goods
// item appends the score and awards the harvest reward.
HarvestDeliveryPlan PlanHarvestDelivery(bool town_matches, int goods_count);

struct RaceDeliveryPlan {
	bool counted = false;
	bool refund = false;
	int reward = 0;
};

// uvsBunch::bring_race_GOODS: every accepted delivery increments the result;
// the refund branch additionally needs a remaining end-goods item.
RaceDeliveryPlan PlanRaceDelivery(
	bool town_matches,
	bool has_goods,
	int goods_end_count,
	bool item_after_scan
);

// Harvest delivery counts the base goods plus five points per matching
// special item.
int HarvestGoodsCount(int base_count, int special_count);

// Rating/score award for a harvest delivery.
int HarvestReward(int count);

// Race delivery refund for redundant goods: (count - 1) * sell_price.
int RaceCreditsRefund(int count, int sell_price);

// End-of-harvest placement update. `place` is the result of HarvestPlace;
// `is_lampasso`/`is_ogorod` map the end town to the late-game type override.
struct HarvestFinishUpdate {
	int total = 0;
	int first = 0;
	int luck = 0;
	int all = 0;
	bool counted_total = false;
	int last_game_type = 0;
	int luck_message = 0;
};

HarvestFinishUpdate ApplyHarvestFinish(
	int place,
	int total,
	int first,
	int luck,
	int all,
	bool is_lampasso,
	bool is_ogorod
);

// End-of-race placement update. `has_goods` is the accepted delivery branch;
// `bzone_no_goods` is the legacy B-Zone flag-only branch. Town checks are
// passed as booleans so core stays renderer/data-free.
struct RaceFinishUpdate {
	int result = 0;
	int total = 0;
	int first = 0;
	int luck = 0;
	int all = 0;
	bool accepted = false;
	bool counted_total = false;
	int last_game_type = 0;
	bool clear_get_eleech = false;
	int luck_message = 0;
};

RaceFinishUpdate ApplyRaceFinish(
	bool has_goods,
	bool bzone_no_goods,
	bool is_podish,
	bool is_bzone,
	bool get_eleech,
	int result,
	int total,
	int first,
	int luck,
	int all
);

// DELIVER/DELIVER_ONE need every required count; DELIVER_OR needs any one.
enum class TabuDeliveryMode {
	All,
	Any,
};

bool TabuDeliveryComplete(
	TabuDeliveryMode mode,
	const int *real_counts,
	const int *required_counts,
	int count
);

// Selling a tabutask item erases the task and clamps luck at zero.
int TabuTaskSaleLuck(int luck);

// Legacy UVS_TABUTASK_WORK values used by the VANGER target branch.
enum class TabutaskVangerWork {
	Kill = 0,
	Defense = 1,
	GoOut = 2,
};

// Legacy uvsVANGER_* reason values.
enum class TabutaskHow {
	Arrival = 0,
	Failed = 1,
	Killed = 2,
};

struct TabutaskVangerDecision {
	bool matched = false;
	bool bad = false;
	bool sleep = false;
	bool good = false;
	bool ok = false;
	bool update_town = false;
	bool bunch_slave = false;
};

TabutaskVangerDecision DecideTabutaskVangerWork(
	TabutaskVangerWork work,
	TabutaskHow how,
	bool target_matches
);

enum class TabutaskEraseTarget {
	Passage,
	Race,
	Vangers,
	Escave,
	Spot,
	Dolly,
	Vanger,
	Item,
	FlyFarmer,
	Sheild,
	Swamp,
	Whirlpool,
	Beeb,
	Grib,
	Hive,
	Crypt,
	Raffa,
	None,
};

enum class TabutaskEraseWork {
	GoOut,
	Kill,
	Defense,
	Deliver,
	DeliverOne,
	DeliverOr,
	EndCycleInWater,
	ChangeCycle,
	None,
};

enum class TabutaskResolution {
	None,
	Bad,
	Good,
};

struct TabutaskErasePlan {
	bool active = false;
	TabutaskResolution resolution = TabutaskResolution::None;
	bool demote_target = false;
};

// uvsTabuTaskType::Erase: active tasks resolve GOOD/BAD by target/work; the
// VANGER good branch demotes a tabutask target to a bunch slave.
TabutaskErasePlan PlanTabutaskErase(
	bool active,
	TabutaskEraseTarget target,
	TabutaskEraseWork work
);

struct TabutaskCyclePlan {
	bool triggers = false;
	TabutaskResolution resolution = TabutaskResolution::None;
	bool demote_target = false;
};

enum class TabutaskActivationTarget {
	None,
	FirstSpot,
	FirstEscave,
	CurrentTown,
};

enum class TabutaskActivationPosition {
	None,
	CurrentTown,
	FirstPassage,
};

struct TabutaskActivationPlan {
	bool go_new_escave = false;
	TabutaskActivationTarget target = TabutaskActivationTarget::None;
	TabutaskActivationPosition position = TabutaskActivationPosition::None;
	bool add_inventory = false;
	bool free_movement = false;
};

// uvsTabuTaskType::activateVANGER for GO_OUT/KILL/DEFENSE. `in_escave` selects
// the current town side for KILL.
TabutaskActivationPlan PlanTabutaskActivation(
	TabutaskEraseWork work,
	bool in_escave
);

// uvsTabuTaskType::checkCycleEvent: an active task past its cycle resolves
// GOOD/BAD by target/work; in-water dolly completion is the only good dolly
// branch.
TabutaskCyclePlan PlanTabutaskCycle(
	int param1,
	int cycle,
	bool active,
	TabutaskEraseTarget target,
	TabutaskEraseWork work,
	bool in_water
);

// SHOT tabutask matching. The low nibble is the weapon/ammo group and must// match exactly; zero mech/origin groups in the requirement accept any value.
bool ShotFlagsMatch(int need_flags, int kron_flags);

// RACE END_RACE tabutask matching before the mech/raffa parameter check.
bool RaceTaskMatches(
	int kron_count,
	int item_count,
	int my_result,
	int real_count,
	int my_item,
	int item
);

// RACE END_RACE parameter check. Non-raffa tasks accept param -1 or the exact
// mech type; raffa tasks require the gamer's mech to be a raffa.
bool RaceTaskMechAllowed(
	bool raffa_required,
	int task_param,
	int gamer_mech_type,
	bool gamer_is_raffa
);

} // namespace vangers::core

#endif // VANGERS_CORE_QUEST_RULES_H
