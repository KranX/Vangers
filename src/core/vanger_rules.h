#ifndef VANGERS_CORE_VANGER_RULES_H
#define VANGERS_CORE_VANGER_RULES_H

#include "reward_rules.h"

namespace vangers::core {

// Mirrors the legacy UVS_EVENT codes handled by uvsVanger::Event.
enum class VangerEvent {
	Death = 1,
	GoSpot,
	GoEscave,
	GoPassage,
	GoFromEscave,
	GoFromSpot,
	GoAim,
	GoCirt,
	GoKill,
	GoCorn,
	GoNewEscave,
	SpotArrival,
	EscaveArrival,
	PassageArrival,
	AimArrival,
	Thief,
	ThiefFromShop,
	GoNewWorld,
	Fatality,
};

enum class VangerEventAction {
	None,
	ThiefEscave,
	ThiefShop,
	GoFromEscave,
	GoFromSpot,
	GoCirt,
	GoNewEscave,
	SpotArrival,
	EscaveArrival,
	AimArrival,
	Destroy,
};

// Only the statuses reachable from uvsVanger::Event.
enum class VangerEventStatus {
	Unchanged,
	GoNewEscave,
	SpotSleeping,
	Shopping,
	EscaveSleeping,
	PassageGap,
	GoNewWorld,
};

enum class VangerEventTimer {
	Unchanged,
	Loc,
	One,
	PassageGap,
};

struct VangerEventDecision {
	VangerEventAction action;
	VangerEventStatus status;
	VangerEventTimer timer;
	bool shift_orders;
};

// Event table for uvsVanger::Event. The gamer branch only differs for
// GO_NEW_ESCAVE, SPOT_ARRIVAL, ESCAVE_ARRIVAL and PASSAGE_ARRIVAL.
VangerEventDecision DecideVangerEvent(VangerEvent event, bool is_gamer);

// Bunch-slave sleeping decisions. The caller keeps the isBunchReady/may_go
// guard and evaluates each RND only when the corresponding flag is set.
enum class BunchSlaveEscaveAction {
	None,
	GoToGamer,
	Wait,
	AddToGame,
	GoFromEscave,
	GoCirt,
};

BunchSlaveEscaveAction DecideBunchSlaveEscave(
	bool killer_ready,
	bool game_soon,
	bool game_soon_roll_nonzero,
	bool game_now,
	bool go_out_roll_zero
);

enum class BunchSlaveSpotAction {
	None,
	Wait,
	AddToGame,
	GoFromSpot,
};

BunchSlaveSpotAction DecideBunchSlaveSpot(bool game_soon, bool wait_roll_zero, bool game_now);

// Caravan/ranger/thief sleeping decisions. Thieves skip the two thief-event
// rolls; callers only evaluate each RND when the preceding branch is not taken.
enum class CaravanEscaveAction {
	None,
	Wait,
	AddToGame,
	Thief,
	ThiefShop,
	GoFromEscave,
	GoNewEscave,
};

CaravanEscaveAction DecideCaravanEscave(
	bool thief_shape,
	bool game_soon,
	bool game_now,
	bool thief_roll_zero,
	bool shop_roll_zero,
	bool go_out_roll_zero
);

enum class CaravanSpotAction {
	None,
	Wait,
	AddToGame,
	ThiefFromSpot,
	GoFromSpot,
};

CaravanSpotAction DecideCaravanSpot(
	bool thief_shape,
	bool game_soon,
	bool game_now,
	bool thief_roll_zero
);

// Tabutask sleeping: spots always leave, escaves pick GO_FROM_ESCAVE on
// RND(2)==0 and GO_NEW_ESCAVE otherwise.
enum class TabutaskSleepAction {
	None,
	GoFromSpot,
	GoFromEscave,
	GoNewEscave,
};

TabutaskSleepAction DecideTabutaskSleep(bool at_spot, bool roll_zero);

// Spot arrival plan for uvsVanger::spotArrival. The caller keeps the legacy
// branch order and evaluates only the rolls flagged by the plan:
// bunch slaves roll RND(2) for the list refresh, caravans and thieves roll
// RND(10) before selling.
enum class SpotArrivalAction {
	None,
	FreeItems,
	BringGoods,
	Gamer,
};

struct SpotArrivalPlan {
	SpotArrivalAction action = SpotArrivalAction::None;
	bool bring_goods = false;
	bool free_items = false;
	bool update_list_always = false;
	bool roll_update_list = false;
	bool roll_sell_move = false;
	bool roll_sell_treasure = false;
	bool gamer_first_visit = false;
};

SpotArrivalPlan PlanSpotArrival(int shape, bool first_visit);

// uvsVanger::goNewEscave preparation branches. Thieves and tabutasks only add
// their inventory; other shapes try the killer role and fall back to a caravan
// on RND(10)==0. The caller keeps the exact roll order and the final killer
// early return.
struct NewEscavePlan {
	bool add_inventory = false;
	bool try_killer = false;
	bool try_caravan_on_killer_failure = false;
};

NewEscavePlan PlanNewEscave(int shape);

// uvsVanger::go_to_GAMER approach. Same world uses a direct VANGER order;
// otherwise only main-world targets get a route, and the rest wait.
enum class KillerApproach {
	SameWorld,
	Route,
	Wait,
};

KillerApproach DecideKillerApproach(bool same_world, bool target_main_world);

// uvsVanger::destroy respawn world. `roll3` is the legacy RND(3) value in
// [0, 2]; if that bunch is unavailable, the first available of worlds 0..2 is
// used, keeping the rolled world when all three are unavailable.
int ChooseRespawnWorld(
	int roll3,
	bool world0_unavailable,
	bool world1_unavailable,
	bool world2_unavailable
);

// Jump into a world whose color stage is unavailable: reassign the mech color
// to 3 and turn bunch slaves into rangers, except player slaves.
struct JumpColorDecision {
	bool reassign = false;
	int color = 0;
	int shape = 0;
};

JumpColorDecision DecideJumpColor(int color, bool color_world_unable, int shape);

} // namespace vangers::core

#endif // VANGERS_CORE_VANGER_RULES_H
