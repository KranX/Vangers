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

struct EmuPosition {
	int x = 0;
	int y = 0;
};

// uvsVanger::emuStep. Moves one off-screen step toward the target. The caller
// supplies the legacy RND stream: RND(2) then RND(5) are only requested when
// the target row differs.
template <typename Roll>
EmuPosition AdvanceEmuStep(int x, int y, int target_x, int target_y, int speed, Roll roll) {
	if (target_y > y) {
		const int dy = speed + roll(2);
		const int dx = roll(5) - 2;
		return {x + dx, y + dy};
	}
	if (target_y < y) {
		const int dy = speed + roll(2);
		const int dx = roll(5) - 2;
		return {x + dx, y - dy};
	}
	if (target_x > x) {
		return {x + 1, y};
	}
	if (target_x < x) {
		return {x - 1, y};
	}
	return {x, y};
}

enum class EmuOrderEvent {
	GoSpot,
	GoEscave,
	GoPassage,
	GoCorn,
	GoKill,
	GoCirt,
	Other,
};

enum class EmuArrivalKind {
	None,
	CirtAim,
	Spot,
	Escave,
	Passage,
	Corn,
	Kill,
	Invalid,
};

struct EmuArrival {
	EmuArrivalKind kind = EmuArrivalKind::None;
	int x = 0;
	int y = 0;
};

// uvsVanger::emuCheck arrival snap. The returned position already includes the
// legacy row snap; column is snapped only for a full target arrival. `Invalid`
// mirrors the legacy "arrival to never" abort.
EmuArrival CheckEmuArrival(
	int x,
	int y,
	int target_x,
	int target_y,
	EmuOrderEvent event,
	int speed_max,
	int cirt_radius
);

// uvsVanger::KillStatic dominance: the first five kills award 5..1 points,
// later kills award 1; dominance is capped at 100 and the kill counter grows.
struct KillStaticResult {
	int dominance = 0;
	int delta = 0;
	int gamer_kill = 0;
};

KillStaticResult ApplyKillStatic(int dominance, int gamer_kill);

// uvsVanger::start_race: only an unstarted race is marked started; a weezyk
// race without the gamer's own weezyk gets one start-goods item.
struct StartRacePlan {
	bool set_start = false;
	bool set_goods_one = false;
};

StartRacePlan PlanStartRace(bool is_race, bool started, bool has_weezyk, bool goods_is_weezyk);

// Jump into a world whose color stage is unavailable: reassign the mech color
// to 3 and turn bunch slaves into rangers, except player slaves.
struct JumpColorDecision {
	bool reassign = false;
	int color = 0;
	int shape = 0;
};

JumpColorDecision DecideJumpColor(int color, bool color_world_unable, int shape);

// A jump is rejected when either end of the passage is locked.
bool CanEnterJumpTarget(bool passage_locked, bool world_locked);

// uvsVanger::makeJump / GO_NEW_ESCAVE visit accounting. The legacy counter is
// incremented before the zero check, so the dominance award stays tied to that
// exact ordering. Dominance is capped at 100.
struct WorldVisitPlan {
	int visit_after = 0;
	bool first_visit = false;
	bool show_dominance = false;
	int dominance_after = 0;
};

WorldVisitPlan PlanWorldVisit(int visit_before, int dominance);

// Current bunch cycle and unable flag after a world/escave jump.
struct JumpCyclePlan {
	int cycle = 0;
	bool world_unable = false;
};

JumpCyclePlan PlanJumpCycle(
	bool has_escaves,
	int current_stage,
	bool bunch_unable
);

// makeJump speed roll: every shape except the thief gets 3 + RND(V_SPEED_MAX);
// the thief keeps speed 3.
bool JumpRollsSpeed(bool is_thief);

enum class ExitDestination {
	None,
	RandomSpot,
	Spot,
	Escave,
};

// go_from_escave destination order: no trade name picks a random spot; a trade
// name prefers a spot, then an escave.
ExitDestination PlanEscaveExit(
	bool has_trade_name,
	bool spot_found,
	bool escave_found
);

// go_from_spot destination order: no trade name picks the world's first escave;
// a trade name prefers a spot, then an escave.
ExitDestination PlanSpotExit(
	bool has_trade_name,
	bool spot_found,
	bool escave_found
);

// The gamer buys the trade item from an escave/spot unless they are a thief.
bool ExitBuysTradeItem(bool has_trade, bool is_thief);

enum class EmuQuantAction {
	None,
	Step,
};

struct KillerPreparationPlan {
	bool eligible = false;
	bool activate = false;
};

// uvsVanger::prepare_killer: eligible when the bunch kill flag, killer window
// and sleeping status line up; activation additionally needs the sold mech to
// carry the killer status.
KillerPreparationPlan PlanKillerPreparation(
	bool bunch_kill_flag,
	int killer_count,
	bool sleeping,
	bool mech_killer_status
);

struct FarmerSeedPlan {
	int seed = 0;
	bool stop_harvest = false;
};

// VangerUnit::ResolveGenerator farmer branch. `seed_sum` is the cycle-specific
// pipetka/kernoboo amount already collected by the engine; a farmerless world
// with an exhausted seed pile tops the seed up to MaxSeed, and reaching the
// cap with a lower previous count stops harvesting outside cycle 0.
FarmerSeedPlan PlanFarmerSeed(
	int seed_sum,
	bool no_farmers,
	int world_seed,
	int max_seed,
	int previous_seed,
	bool cycle_progress
);

// uvsVanger::destroy: non-gamer death sets rating 1, escave sleeping and bunch
// slave shape, then respawns with a random bios and speed roll.
struct VangerRespawnPlan {
	int rating = 1;
	int status = 1;
	int shape = 2;
	int bios_max = 1;
	int speed_base = 3;
	int speed_range = 1;
	bool clear_inventory = true;
	bool reset_orders = true;
};

VangerRespawnPlan PlanVangerRespawn(int bios_max, int speed_max);

// uvsVanger::destroy(how): nonzero `how` counts as a kill, zero as a failure.
bool DestroyCountsAsKill(int how);

// uvsVanger::shiftOrders: the gamer and network vangers keep their order list.
bool CanShiftVangerOrders(bool gamer, bool network);

// uvsVanger::prepare_shop: goods refresh only when the town changed.
bool ShouldRefreshShopGoods(bool same_town);

// VangerUnit::TerrainQuant only scans barrels on world 2 and terrain type 7.
bool ShouldScanTerrainBarrels(int world, bool terrain_type_seven);

struct SpotDeparturePlan {
	bool missing_mech = false;
	bool can_leave = false;
};

// uvsSpot::may_go_away: a missing mech aborts, locked towns block departure.
SpotDeparturePlan PlanSpotDeparture(
	bool has_mech,
	bool locked,
	bool world_locked
);

// uvsEscave/uvsSpot::real_hunter_now lock gate.
bool CanOfferRealHunter(bool escave_locked, bool world_locked);

// uvsVanger::emuQuant: off-screen tabs/slaves/rangers/thieves/caravans/killers
// step while awake; free movement skips the tick when RND(3) is nonzero.
EmuQuantAction PlanEmuQuant(
	bool emu_shape,
	bool active_status,
	bool free_movement,
	bool roll_nonzero
);

} // namespace vangers::core

#endif // VANGERS_CORE_VANGER_RULES_H
