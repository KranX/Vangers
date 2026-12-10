#include "vanger_rules.h"

#include "gameplay_decisions.h"

#include <cstdlib>

namespace vangers::core {

namespace {

VangerEventDecision Noop() {
	return {
		VangerEventAction::None, VangerEventStatus::Unchanged, VangerEventTimer::Unchanged, false};
}

} // namespace

VangerEventDecision DecideVangerEvent(VangerEvent event, bool is_gamer) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->decide_vanger_event) {
		if (const auto decision = decisions->decide_vanger_event(event, is_gamer)) {
			return *decision;
		}
	}
	switch (event) {
	case VangerEvent::Thief:
		return {VangerEventAction::ThiefEscave,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::ThiefFromShop:
		return {VangerEventAction::ThiefShop,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::GoFromEscave:
		return {VangerEventAction::GoFromEscave,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::GoFromSpot:
		return {VangerEventAction::GoFromSpot,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::GoCirt:
		return {VangerEventAction::GoCirt,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::GoNewEscave:
		if (is_gamer) {
			return {VangerEventAction::None,
				VangerEventStatus::GoNewEscave,
				VangerEventTimer::Unchanged,
				false};
		}
		return {VangerEventAction::GoNewEscave,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::SpotArrival:
		if (is_gamer) {
			return {VangerEventAction::SpotArrival,
				VangerEventStatus::Shopping,
				VangerEventTimer::Loc,
				false};
		}
		return {
			VangerEventAction::SpotArrival,
			VangerEventStatus::SpotSleeping,
			VangerEventTimer::Unchanged,
			false,
		};
	case VangerEvent::EscaveArrival:
		if (is_gamer) {
			return {VangerEventAction::EscaveArrival,
				VangerEventStatus::Shopping,
				VangerEventTimer::Loc,
				false};
		}
		return {
			VangerEventAction::EscaveArrival,
			VangerEventStatus::EscaveSleeping,
			VangerEventTimer::Unchanged,
			false,
		};
	case VangerEvent::PassageArrival:
		return {
			VangerEventAction::None,
			VangerEventStatus::PassageGap,
			is_gamer ? VangerEventTimer::One : VangerEventTimer::PassageGap,
			!is_gamer,
		};
	case VangerEvent::AimArrival:
		return {VangerEventAction::AimArrival,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::GoNewWorld:
		return {VangerEventAction::None,
			VangerEventStatus::GoNewWorld,
			VangerEventTimer::Unchanged,
			false};
	case VangerEvent::Fatality:
		return {VangerEventAction::Destroy,
			VangerEventStatus::Unchanged,
			VangerEventTimer::Unchanged,
			false};
	default:
		return Noop();
	}
}

BunchSlaveEscaveAction DecideBunchSlaveEscave(
	bool killer_ready,
	bool game_soon,
	bool game_soon_roll_nonzero,
	bool game_now,
	bool go_out_roll_zero
) {
	if (killer_ready) {
		return BunchSlaveEscaveAction::GoToGamer;
	}
	if (game_soon && game_soon_roll_nonzero) {
		return BunchSlaveEscaveAction::Wait;
	}
	if (game_now) {
		return BunchSlaveEscaveAction::AddToGame;
	}
	if (go_out_roll_zero) {
		return BunchSlaveEscaveAction::GoFromEscave;
	}
	return BunchSlaveEscaveAction::GoCirt;
}

BunchSlaveSpotAction DecideBunchSlaveSpot(bool game_soon, bool wait_roll_zero, bool game_now) {
	if (game_soon && wait_roll_zero) {
		return BunchSlaveSpotAction::Wait;
	}
	if (game_now) {
		return BunchSlaveSpotAction::AddToGame;
	}
	return BunchSlaveSpotAction::GoFromSpot;
}

CaravanEscaveAction DecideCaravanEscave(
	bool thief_shape,
	bool game_soon,
	bool game_now,
	bool thief_roll_zero,
	bool shop_roll_zero,
	bool go_out_roll_zero
) {
	if (game_soon) {
		return CaravanEscaveAction::Wait;
	}
	if (game_now) {
		return CaravanEscaveAction::AddToGame;
	}
	if (!thief_shape && thief_roll_zero) {
		return CaravanEscaveAction::Thief;
	}
	if (!thief_shape && shop_roll_zero) {
		return CaravanEscaveAction::ThiefShop;
	}
	if (go_out_roll_zero) {
		return CaravanEscaveAction::GoFromEscave;
	}
	return CaravanEscaveAction::GoNewEscave;
}

CaravanSpotAction
DecideCaravanSpot(bool thief_shape, bool game_soon, bool game_now, bool thief_roll_zero) {
	if (game_soon) {
		return CaravanSpotAction::Wait;
	}
	if (game_now) {
		return CaravanSpotAction::AddToGame;
	}
	if (!thief_shape && thief_roll_zero) {
		return CaravanSpotAction::ThiefFromSpot;
	}
	return CaravanSpotAction::GoFromSpot;
}

TabutaskSleepAction DecideTabutaskSleep(bool at_spot, bool roll_zero) {
	if (at_spot) {
		return TabutaskSleepAction::GoFromSpot;
	}
	return roll_zero ? TabutaskSleepAction::GoFromEscave : TabutaskSleepAction::GoNewEscave;
}

SpotArrivalPlan PlanSpotArrival(int shape, bool first_visit) {
	SpotArrivalPlan plan;
	switch (shape) {
	case VangerShapeTabutask:
		plan.action = SpotArrivalAction::FreeItems;
		plan.free_items = true;
		break;
	case VangerShapeBunchSlave:
		plan.action = SpotArrivalAction::BringGoods;
		plan.bring_goods = true;
		plan.free_items = true;
		plan.roll_update_list = true;
		break;
	case VangerShapeCaravan:
		plan.action = SpotArrivalAction::BringGoods;
		plan.bring_goods = true;
		plan.roll_sell_move = true;
		break;
	case VangerShapeRanger:
		plan.action = SpotArrivalAction::BringGoods;
		plan.bring_goods = true;
		plan.free_items = true;
		plan.update_list_always = true;
		break;
	case VangerShapeThief:
		plan.action = SpotArrivalAction::BringGoods;
		plan.bring_goods = true;
		plan.roll_sell_treasure = true;
		break;
	case VangerShapeGamer:
		plan.action = SpotArrivalAction::Gamer;
		plan.gamer_first_visit = first_visit;
		break;
	default:
		break;
	}
	return plan;
}

NewEscavePlan PlanNewEscave(int shape) {
	NewEscavePlan plan;
	if (shape == VangerShapeThief || shape == VangerShapeTabutask) {
		plan.add_inventory = true;
	} else {
		plan.try_killer = true;
		plan.try_caravan_on_killer_failure = true;
	}
	return plan;
}

KillerApproach DecideKillerApproach(bool same_world, bool target_main_world) {
	if (same_world) {
		return KillerApproach::SameWorld;
	}
	return target_main_world ? KillerApproach::Route : KillerApproach::Wait;
}

int ChooseRespawnWorld(
	int roll3,
	bool world0_unavailable,
	bool world1_unavailable,
	bool world2_unavailable
) {
	const bool unavailable[3] = {
		world0_unavailable,
		world1_unavailable,
		world2_unavailable,
	};
	if (!unavailable[roll3]) {
		return roll3;
	}
	for (int i = 0; i < 3; ++i) {
		if (!unavailable[i]) {
			return i;
		}
	}
	return roll3;
}

EmuArrival CheckEmuArrival(
	int x,
	int y,
	int target_x,
	int target_y,
	EmuOrderEvent event,
	int speed_max,
	int cirt_radius
) {
	if (std::abs(target_y - y) > speed_max) {
		return {EmuArrivalKind::None, x, y};
	}
	y = target_y;
	if (event == EmuOrderEvent::GoCirt && std::abs(target_x - x) <= cirt_radius / 2) {
		return {EmuArrivalKind::CirtAim, x, y};
	}
	if (std::abs(target_x - x) > speed_max) {
		return {EmuArrivalKind::None, x, y};
	}
	x = target_x;
	y = target_y;
	switch (event) {
	case EmuOrderEvent::GoSpot:
		return {EmuArrivalKind::Spot, x, y};
	case EmuOrderEvent::GoEscave:
		return {EmuArrivalKind::Escave, x, y};
	case EmuOrderEvent::GoPassage:
		return {EmuArrivalKind::Passage, x, y};
	case EmuOrderEvent::GoCorn:
		return {EmuArrivalKind::Corn, x, y};
	case EmuOrderEvent::GoKill:
		return {EmuArrivalKind::Kill, x, y};
	default:
		return {EmuArrivalKind::Invalid, x, y};
	}
}

KillStaticResult ApplyKillStatic(int dominance, int gamer_kill) {
	KillStaticResult result;
	result.delta = gamer_kill < 5 ? 5 - gamer_kill : 1;
	result.dominance = dominance + result.delta;
	if (result.dominance > 100) {
		result.dominance = 100;
	}
	result.gamer_kill = gamer_kill + 1;
	return result;
}

StartRacePlan PlanStartRace(bool is_race, bool started, bool has_weezyk, bool goods_is_weezyk) {
	StartRacePlan plan;
	if (!is_race || started) {
		return plan;
	}
	plan.set_start = true;
	plan.set_goods_one = !has_weezyk && goods_is_weezyk;
	return plan;
}

JumpColorDecision DecideJumpColor(int color, bool color_world_unable, int shape) {
	JumpColorDecision decision;
	decision.color = color;
	decision.shape = shape;
	if (color < 3 && color_world_unable && shape != VangerShapeGamerSlave) {
		decision.reassign = true;
		decision.color = 3;
		if (shape == VangerShapeBunchSlave) {
			decision.shape = VangerShapeRanger;
		}
	}
	return decision;
}

bool CanEnterJumpTarget(bool passage_locked, bool world_locked) {
	return !passage_locked && !world_locked;
}

WorldVisitPlan PlanWorldVisit(int visit_before, int dominance) {
	WorldVisitPlan plan;
	plan.visit_after = visit_before + 1;
	plan.first_visit = plan.visit_after == 0;
	plan.show_dominance = plan.first_visit;
	plan.dominance_after = dominance;
	if (plan.first_visit) {
		plan.dominance_after += 10;
		if (plan.dominance_after > 100) {
			plan.dominance_after = 100;
		}
	}
	return plan;
}

JumpCyclePlan PlanJumpCycle(bool has_escaves, int current_stage, bool bunch_unable) {
	JumpCyclePlan plan;
	if (has_escaves) {
		plan.cycle = current_stage;
		plan.world_unable = bunch_unable;
	}
	return plan;
}

bool JumpRollsSpeed(bool is_thief) {
	return !is_thief;
}

ExitDestination PlanEscaveExit(bool has_trade_name, bool spot_found, bool escave_found) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->plan_escave_exit) {
		if (const auto decision =
				decisions->plan_escave_exit(has_trade_name, spot_found, escave_found)) {
			return *decision;
		}
	}
	if (!has_trade_name) {
		return ExitDestination::RandomSpot;
	}
	if (spot_found) {
		return ExitDestination::Spot;
	}
	if (escave_found) {
		return ExitDestination::Escave;
	}
	return ExitDestination::None;
}

ExitDestination PlanSpotExit(bool has_trade_name, bool spot_found, bool escave_found) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->plan_spot_exit) {
		if (const auto decision =
				decisions->plan_spot_exit(has_trade_name, spot_found, escave_found)) {
			return *decision;
		}
	}
	if (!has_trade_name) {
		return ExitDestination::Escave;
	}
	if (spot_found) {
		return ExitDestination::Spot;
	}
	if (escave_found) {
		return ExitDestination::Escave;
	}
	return ExitDestination::None;
}

bool ExitBuysTradeItem(bool has_trade, bool is_thief) {
	return has_trade && !is_thief;
}

bool ShouldScanTerrainBarrels(int world, bool terrain_type_seven) {
	return world == 2 && terrain_type_seven;
}

SpotDeparturePlan PlanSpotDeparture(bool has_mech, bool locked, bool world_locked) {
	SpotDeparturePlan plan;
	plan.missing_mech = !has_mech;
	plan.can_leave = has_mech && !locked && !world_locked;
	return plan;
}

FarmerSeedPlan PlanFarmerSeed(
	int seed_sum,
	bool no_farmers,
	int world_seed,
	int max_seed,
	int previous_seed,
	bool cycle_progress
) {
	FarmerSeedPlan plan;
	plan.seed = seed_sum;
	if (no_farmers && world_seed <= max_seed) {
		plan.seed = max_seed;
	}
	plan.stop_harvest = plan.seed >= max_seed && previous_seed < max_seed && cycle_progress;
	return plan;
}

KillerPreparationPlan PlanKillerPreparation(
	bool bunch_kill_flag,
	int killer_count,
	bool sleeping,
	bool mech_killer_status
) {
	KillerPreparationPlan plan;
	plan.eligible = bunch_kill_flag && killer_count < 2 && sleeping;
	plan.activate = plan.eligible && mech_killer_status;
	return plan;
}

VangerRespawnPlan PlanVangerRespawn(int bios_max, int speed_max) {
	VangerRespawnPlan plan;
	plan.bios_max = bios_max;
	plan.speed_range = speed_max;
	return plan;
}

bool DestroyCountsAsKill(int how) {
	return how != 0;
}

bool CanShiftVangerOrders(bool gamer, bool network) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->can_shift_vanger_orders) {
		if (const auto decision = decisions->can_shift_vanger_orders(gamer, network)) {
			return *decision;
		}
	}
	return !gamer && !network;
}

bool ShouldRefreshShopGoods(bool same_town) {
	return !same_town;
}

bool CanOfferRealHunter(bool escave_locked, bool world_locked) {
	return !escave_locked && !world_locked;
}

EmuQuantAction
PlanEmuQuant(bool emu_shape, bool active_status, bool free_movement, bool roll_nonzero) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->plan_emu_quant) {
		if (const auto decision =
				decisions->plan_emu_quant(emu_shape, active_status, free_movement, roll_nonzero)) {
			return *decision;
		}
	}
	if (!emu_shape || !active_status) {
		return EmuQuantAction::None;
	}
	if (free_movement && roll_nonzero) {
		return EmuQuantAction::None;
	}
	return EmuQuantAction::Step;
}

} // namespace vangers::core
