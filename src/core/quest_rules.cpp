#include "quest_rules.h"

#include "gameplay_decisions.h"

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
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->advance_tabu_task) {
		if (const auto advance = decisions->advance_tabu_task(real_count, item_count, delta)) {
			if (completed != nullptr) {
				*completed = advance->completed;
			}
			return advance->real_count;
		}
	}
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

HarvestFinishUpdate ApplyHarvestFinish(
	int place,
	int total,
	int first,
	int luck,
	int all,
	bool is_lampasso,
	bool is_ogorod
) {
	HarvestFinishUpdate result;
	result.total = total;
	result.first = first;
	result.luck = luck;
	result.all = all + 1;

	if (place == 1) {
		const int gained = total - first;
		result.luck = ApplyLuckWin(luck, total, first);
		if (total > 0 && gained > 0) {
			result.luck_message = gained;
		}
		++result.first;
	}

	if (place <= kVraceVanger) {
		++result.total;
		result.counted_total = true;
		if (result.total > 1) {
			if (is_lampasso) {
				result.last_game_type = GameRewardKernoboo;
			} else if (is_ogorod) {
				result.last_game_type = GameRewardPipetka;
			}
		}
	}

	if (result.total <= place && place > 1) {
		result.luck = ApplyLuckPenalty(result.luck, 5);
		result.luck_message = -5;
	}
	return result;
}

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
) {
	RaceFinishUpdate update;
	update.result = result;
	update.total = total;
	update.first = first;
	update.luck = luck;
	update.all = all;

	if (!has_goods) {
		if (bzone_no_goods) {
			update.total = total + 1;
			update.counted_total = true;
			update.last_game_type = GameRewardWeezyk;
			update.accepted = true;
		}
		return update;
	}

	++update.result;
	if (update.result == 1) {
		const int gained = total - first;
		update.luck = ApplyLuckWin(luck, total, first);
		if (total > 0 && gained > 0) {
			update.luck_message = gained;
		}
		++update.first;
	}
	if (update.result <= kVraceVanger) {
		if (is_podish && get_eleech) {
			update.last_game_type = GameRewardEleech;
			update.clear_get_eleech = true;
		} else if (is_bzone) {
			update.last_game_type = GameRewardWeezyk;
		}
		++update.total;
		update.counted_total = true;
	}
	++update.all;
	if (update.total <= update.result && update.result > 1) {
		update.luck = ApplyLuckPenalty(update.luck, 5);
		update.luck_message = -5;
	}
	update.accepted = true;
	return update;
}

bool TabuDeliveryComplete(
	TabuDeliveryMode mode,
	const int *real_counts,
	const int *required_counts,
	int count
) {
	if (real_counts == nullptr || required_counts == nullptr || count <= 0) {
		return mode == TabuDeliveryMode::All;
	}
	for (int i = 0; i < count; ++i) {
		if (mode == TabuDeliveryMode::Any) {
			if (real_counts[i] >= required_counts[i]) {
				return true;
			}
		} else if (real_counts[i] < required_counts[i]) {
			return false;
		}
	}
	return mode == TabuDeliveryMode::All;
}

int TabuTaskSaleLuck(int luck) {
	return luck < 0 ? 0 : luck;
}

TabutaskVangerDecision DecideTabutaskVangerWork(
	TabutaskVangerWork work,
	TabutaskHow how,
	bool target_matches
) {
	TabutaskVangerDecision decision;
	if (!target_matches) {
		return decision;
	}
	decision.matched = true;
	switch (work) {
	case TabutaskVangerWork::GoOut:
		if (how == TabutaskHow::Arrival) {
			decision.bad = true;
			decision.sleep = true;
		} else {
			decision.good = true;
			decision.ok = true;
			decision.update_town = true;
		}
		decision.bunch_slave = true;
		break;
	case TabutaskVangerWork::Kill:
		if (how == TabutaskHow::Failed || how == TabutaskHow::Killed) {
			decision.good = true;
			decision.ok = true;
			decision.update_town = true;
			decision.bunch_slave = true;
		}
		break;
	case TabutaskVangerWork::Defense:
		if (how == TabutaskHow::Arrival) {
			decision.bad = true;
			decision.sleep = true;
		} else {
			decision.good = true;
			decision.ok = true;
			decision.update_town = true;
		}
		decision.bunch_slave = true;
		break;
	}
	return decision;
}

bool ShotFlagsMatch(int need_flags, int kron_flags) {
	constexpr int kWeaponGroup = 0x0000000F;
	constexpr int kMechGroup = 0x000000F0;
	constexpr int kOriginGroup = 0x00000F00;
	const int matched = kron_flags & need_flags;
	if ((matched & kWeaponGroup) != (need_flags & kWeaponGroup)) {
		return false;
	}
	if ((need_flags & kMechGroup) != 0 && (matched & kMechGroup) == 0) {
		return false;
	}
	if ((need_flags & kOriginGroup) != 0 && (matched & kOriginGroup) == 0) {
		return false;
	}
	return true;
}

bool RaceTaskMatches(
	int kron_count,
	int item_count,
	int my_result,
	int real_count,
	int my_item,
	int item
) {
	return kron_count >= item_count && (my_result == real_count || real_count == -1) &&
		   my_item == item;
}

bool RaceTaskMechAllowed(
	bool raffa_required,
	int task_param,
	int gamer_mech_type,
	bool gamer_is_raffa
) {
	if (raffa_required) {
		return gamer_mech_type >= 0 && gamer_is_raffa;
	}
	return task_param == -1 || (gamer_mech_type >= 0 && gamer_mech_type == task_param);
}

TabutaskErasePlan PlanTabutaskErase(
	bool active,
	TabutaskEraseTarget target,
	TabutaskEraseWork work
) {
	TabutaskErasePlan plan;
	plan.active = active;
	if (!active) {
		return plan;
	}

	switch (target) {
	case TabutaskEraseTarget::Passage:
	case TabutaskEraseTarget::Race:
	case TabutaskEraseTarget::Vangers:
	case TabutaskEraseTarget::Escave:
	case TabutaskEraseTarget::Spot:
	case TabutaskEraseTarget::Dolly:
	case TabutaskEraseTarget::Sheild:
	case TabutaskEraseTarget::Swamp:
	case TabutaskEraseTarget::Whirlpool:
	case TabutaskEraseTarget::Beeb:
	case TabutaskEraseTarget::Grib:
	case TabutaskEraseTarget::Hive:
	case TabutaskEraseTarget::Crypt:
	case TabutaskEraseTarget::Raffa:
		plan.resolution = TabutaskResolution::Bad;
		break;
	case TabutaskEraseTarget::Vanger:
		if (work == TabutaskEraseWork::GoOut ||
			work == TabutaskEraseWork::Kill ||
			work == TabutaskEraseWork::Defense) {
			plan.resolution = TabutaskResolution::Good;
			plan.demote_target = true;
		}
		break;
	case TabutaskEraseTarget::Item:
		if (work == TabutaskEraseWork::Deliver ||
			work == TabutaskEraseWork::DeliverOne ||
			work == TabutaskEraseWork::DeliverOr) {
			plan.resolution = TabutaskResolution::Bad;
		}
		break;
	case TabutaskEraseTarget::FlyFarmer:
	case TabutaskEraseTarget::None:
		break;
	}
	return plan;
}

bool ArrestTreasureToShop(int treasure_type, int escave_type) {
	return treasure_type != escave_type;
}

PassengerBountyPlan PlanPassengerBounty(
	PassengerBountyKind kind,
	bool abort,
	int task_id,
	int param_high
) {
	PassengerBountyPlan plan;
	plan.delivered = !abort && kind != PassengerBountyKind::None &&
		task_id == param_high;
	if (!plan.delivered) {
		return plan;
	}
	switch (kind) {
	case PassengerBountyKind::Eleepod:
		plan.credits = 6000;
		break;
	case PassengerBountyKind::Beeboorat:
		plan.credits = 2000;
		break;
	case PassengerBountyKind::Zeex:
		plan.credits = 5000;
		break;
	case PassengerBountyKind::None:
		break;
	}
	return plan;
}

bool ShouldApplyHarvestFinish(
	int result,
	int game_result,
	bool pipetka,
	bool kernoboo
) {
	return result != 0 && game_result != 0 && (pipetka || kernoboo);
}

TreasureImportItemAction PlanTreasureImportItem(bool rubox) {
	return rubox ? TreasureImportItemAction::RemoveRubox
				 : TreasureImportItemAction::Keep;
}

TreasureImportFinalizePlan PlanTreasureImportFinalize(
	bool has_treasure,
	bool has_item,
	bool treasure_was_stolen
) {
	TreasureImportFinalizePlan plan;
	if (has_treasure) {
		plan.clear_import = true;
		return plan;
	}
	plan.stolen_penalty = has_item && treasure_was_stolen;
	plan.reset_to_gamer = plan.stolen_penalty;
	return plan;
}

bool HarvestEndRemovesFlyFarmer(int object_type, int fly_farmer_type) {
	return object_type == fly_farmer_type;
}

bool HarvestEndResetsFarmer(int ai_action, int farmer_action) {
	return ai_action == farmer_action;
}

bool RaceEndClearsStartItem(int item_type, int goods_type) {
	return item_type == goods_type;
}

RaceEndPenaltyPlan PlanRaceEndPenalty(
	bool destroyed,
	bool get_eleech,
	bool eleech_goods,
	int luck
) {
	RaceEndPenaltyPlan plan;
	plan.apply = destroyed || (get_eleech && eleech_goods);
	if (!plan.apply) {
		plan.luck = luck;
		return plan;
	}
	plan.luck = luck - 10;
	if (plan.luck < 0) {
		plan.luck = 0;
	}
	plan.luck_message = -10;
	plan.count_all = true;
	plan.count_sucks = true;
	plan.dead_eleech = eleech_goods;
	plan.dead_weezyk = !eleech_goods;
	return plan;
}

int GoodPriceCoefficient(int param_low) {
	const int coefficient = (param_low & 0xFFFF) + 1;
	return coefficient > 3 ? 3 : coefficient;
}

bool TabutaskCashEligible(
	int id,
	int task_id,
	int task_count,
	int actint_type,
	int good_type
) {
	return id >= task_id && id < task_id + task_count && actint_type == good_type;
}

TabutaskItemScan PlanTabutaskItemScan(
	bool is_tabutask,
	bool high_word_zero,
	bool status_zero
) {
	TabutaskItemScan scan;
	scan.activate = is_tabutask && high_word_zero;
	scan.pending = scan.activate && status_zero;
	return scan;
}

HarvestDeliveryPlan PlanHarvestDelivery(bool town_matches, int goods_count) {
	HarvestDeliveryPlan plan;
	plan.accept = town_matches && goods_count > 0;
	if (plan.accept) {
		plan.reward = HarvestReward(goods_count);
	}
	return plan;
}

RaceDeliveryPlan PlanRaceDelivery(
	bool town_matches,
	bool has_goods,
	int goods_end_count,
	bool item_after_scan
) {
	RaceDeliveryPlan plan;
	plan.counted = town_matches && has_goods;
	plan.refund = town_matches && goods_end_count != 0 && item_after_scan;
	if (plan.refund) {
		plan.reward = HarvestReward(goods_end_count);
	}
	return plan;
}

TabutaskActivationPlan PlanTabutaskActivation(
	TabutaskEraseWork work,
	bool in_escave
) {
	TabutaskActivationPlan plan;
	switch (work) {
	case TabutaskEraseWork::GoOut:
		plan.go_new_escave = true;
		plan.position = TabutaskActivationPosition::CurrentTown;
		plan.free_movement = true;
		break;
	case TabutaskEraseWork::Kill:
		plan.target = in_escave ? TabutaskActivationTarget::FirstSpot
								: TabutaskActivationTarget::FirstEscave;
		plan.position = TabutaskActivationPosition::CurrentTown;
		plan.add_inventory = true;
		plan.free_movement = true;
		break;
	case TabutaskEraseWork::Defense:
		plan.target = TabutaskActivationTarget::CurrentTown;
		plan.position = TabutaskActivationPosition::FirstPassage;
		plan.add_inventory = true;
		plan.free_movement = true;
		break;
	default:
		break;
	}
	return plan;
}

TabutaskCyclePlan PlanTabutaskCycle(
	int param1,
	int cycle,
	bool active,
	TabutaskEraseTarget target,
	TabutaskEraseWork work,
	bool in_water
) {
	TabutaskCyclePlan plan;
	if (param1 <= cycle || !active) {
		return plan;
	}
	plan.triggers = true;

	switch (target) {
	case TabutaskEraseTarget::Passage:
	case TabutaskEraseTarget::Race:
	case TabutaskEraseTarget::Vangers:
	case TabutaskEraseTarget::Escave:
	case TabutaskEraseTarget::Spot:
	case TabutaskEraseTarget::Sheild:
	case TabutaskEraseTarget::Swamp:
	case TabutaskEraseTarget::Whirlpool:
	case TabutaskEraseTarget::Beeb:
	case TabutaskEraseTarget::Grib:
	case TabutaskEraseTarget::Hive:
	case TabutaskEraseTarget::Crypt:
	case TabutaskEraseTarget::Raffa:
		plan.resolution = TabutaskResolution::Bad;
		break;
	case TabutaskEraseTarget::Dolly:
		if (work == TabutaskEraseWork::EndCycleInWater && in_water) {
			plan.resolution = TabutaskResolution::Good;
		} else {
			plan.resolution = TabutaskResolution::Bad;
		}
		break;
	case TabutaskEraseTarget::Vanger:
		if (work == TabutaskEraseWork::GoOut ||
			work == TabutaskEraseWork::Defense) {
			plan.resolution = TabutaskResolution::Good;
			plan.demote_target = true;
		} else if (work == TabutaskEraseWork::Kill) {
			plan.resolution = TabutaskResolution::Bad;
			plan.demote_target = true;
		}
		break;
	case TabutaskEraseTarget::Item:
		if (work == TabutaskEraseWork::Deliver ||
			work == TabutaskEraseWork::DeliverOne ||
			work == TabutaskEraseWork::DeliverOr) {
			plan.resolution = TabutaskResolution::Bad;
		}
		break;
	case TabutaskEraseTarget::FlyFarmer:
	case TabutaskEraseTarget::None:
		break;
	}
	return plan;
}

} // namespace vangers::core
