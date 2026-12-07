#include "bunch_rules.h"

#include "gameplay_decisions.h"

namespace vangers::core {

BunchCycleTransition TickBunchCycle(
	bool unable,
	int resource,
	int cirt_q,
	int cirt_max,
	bool dolly_unavailable,
	bool has_game,
	bool network
) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->tick_bunch_cycle) {
		if (const auto transition = decisions->tick_bunch_cycle(
				unable,
				resource,
				cirt_q,
				cirt_max,
				dolly_unavailable,
				has_game,
				network
			)) {
			return *transition;
		}
	}
	BunchCycleTransition result;
	result.resource = resource;
	result.cirt_q = cirt_q;
	if (unable) {
		return result;
	}

	result.resource = resource - 1;
	result.reroll_resource = result.resource < 0;

	int cv = cirt_q;
	if (dolly_unavailable) {
		cv = cirt_max + 1;
	}
	if (cv >= cirt_max) {
		result.cycle_complete = true;
		result.update_resource = true;
		result.end_game = has_game && !network;
		cv -= cirt_max;
	}
	result.cirt_q = cv;
	return result;
}

int BunchCirtDecay(int cirt_q, bool current_stage, int counter, int cycle_time) {
	if (!current_stage && cycle_time > 0 && counter % cycle_time == 0) {
		return cirt_q >> 1;
	}
	return cirt_q;
}

bool CanStartCultGame(
	bool has_game,
	int goods_end,
	int goods_beg,
	int total,
	bool is_race,
	bool town_match
) {
	if (!has_game || goods_end == 0 || goods_beg == 0) {
		return false;
	}
	if (total > kRaceVangerLimit) {
		return false;
	}
	return is_race && town_match;
}

bool CultTownMatches(bool is_race, bool town_is_escave, bool escave_matches, bool spot_matches) {
	if (!is_race) {
		return false;
	}
	return town_is_escave ? escave_matches : spot_matches;
}

bool GameSoonMatches(
	bool has_game,
	bool is_race,
	bool town_is_escave,
	bool escave_matches,
	bool spot_matches
) {
	return has_game &&
		CultTownMatches(is_race, town_is_escave, escave_matches, spot_matches);
}

bool ValidateBunchDollyIndices(int bios_index, int cycle_count, const int *dolly_indices) {
	for (int stage = 0; stage < cycle_count; ++stage) {
		if (dolly_indices[stage] != bios_index * 3 + stage + 1) {
			return false;
		}
	}
	return true;
}

RealHunterDecision DecideRealHunter(
	bool dolly_unavailable,
	bool has_game,
	bool is_race,
	bool started,
	bool has_start_goods
) {
	RealHunterDecision decision;
	if (dolly_unavailable || !has_game) {
		return decision;
	}
	if (is_race && started) {
		decision.active = true;
		decision.give_start_goods = has_start_goods;
	}
	return decision;
}

int AddCirtToStages(
	int param1,
	int param2,
	const int *stage_dolly_indices,
	int stage_count,
	int *cirt_q
) {
	int total = 0;
	if (stage_dolly_indices == nullptr || cirt_q == nullptr) {
		return total;
	}
	for (int i = 0; i < stage_count; ++i) {
		const int index = stage_dolly_indices[i];
		if ((1 << index) & param2) {
			const int strength = (param1 >> (index * 3)) & 7;
			total += strength;
			cirt_q[i] += strength;
		}
	}
	return total;
}

bool CanReceiveCultGoods(bool awaiting_escave, bool awaiting_spot) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->can_receive_cult_goods) {
		if (const auto decision =
				decisions->can_receive_cult_goods(awaiting_escave, awaiting_spot)) {
			return *decision;
		}
	}
	return awaiting_escave || awaiting_spot;
}

CirtGatherResult ApplyCirtGather(
	int flags,
	int mask,
	int dolly_cirt,
	int dolly_index,
	int current_world,
	int dolly_world
) {
	CirtGatherResult result;
	result.flags = flags;
	result.mask = mask;
	if (dolly_world == current_world) {
		result.flags |= dolly_cirt;
		result.mask |= 1 << dolly_index;
	}
	return result;
}

HarvestStartPlan PlanHarvestStart(bool gamer_wait_game, bool already_end) {
	HarvestStartPlan plan;
	plan.end_harvest = gamer_wait_game && !already_end;
	return plan;
}

RaceStartBranch PlanRaceStartBranch(
	bool no_goods_type,
	bool location_matches,
	bool gamer_in_shop
) {
	if (!location_matches || !gamer_in_shop) {
		return RaceStartBranch::None;
	}
	return no_goods_type ? RaceStartBranch::StartGoods
						 : RaceStartBranch::GamerGoods;
}

int RaceStartGoodsCount(bool no_goods_type, int configured_count) {
	return no_goods_type ? kRaceStartGoods : configured_count;
}

bool RaceStartLotteryWins(
	int luck,
	int add_luck,
	int roll100,
	bool has_goods
) {
	return (luck + add_luck > roll100) && has_goods;
}

RaceJoinPlan PlanRaceJoin(
	bool race_mech,
	int total,
	int goods_count,
	bool one_goods_type
) {
	RaceJoinPlan plan;
	plan.join = race_mech && total < kRaceStartGoods;
	plan.goods_after = goods_count;
	plan.total_after = total;
	if (!plan.join) {
		return plan;
	}
	plan.take_goods = goods_count > 0;
	plan.hunter = one_goods_type;
	plan.goods_after = plan.take_goods ? goods_count - 1 : goods_count;
	plan.total_after = total + 1;
	return plan;
}

bool CanTakeStartGoods(bool town_matches, int goods_count) {
	return town_matches && goods_count > 0;
}

int RaceWaitTicks(int base_wait, int dominance) {
	return base_wait + (base_wait * dominance) / 100;
}

HarvestFarmerSpawn PlanHarvestFarmerSpawn(
	bool network,
	bool current_world,
	bool kron_active
) {
	if (network) {
		return HarvestFarmerSpawn::NetworkSkip;
	}
	if (current_world && kron_active) {
		return HarvestFarmerSpawn::KronPatrol;
	}
	return HarvestFarmerSpawn::WorldFlyFarmer;
}

CirtDelivery ApplyCirtDelivery(
	int cirt_q,
	int cirt_max,
	int gamer_cirt,
	int strength
) {
	CirtDelivery delivery;
	delivery.cirt_q = cirt_q + strength;
	delivery.gamer_cirt = gamer_cirt + strength;
	delivery.end_cycle = delivery.cirt_q >= cirt_max;
	return delivery;
}

} // namespace vangers::core
