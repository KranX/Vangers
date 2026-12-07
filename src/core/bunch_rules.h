#ifndef VANGERS_CORE_BUNCH_RULES_H
#define VANGERS_CORE_BUNCH_RULES_H

namespace vangers::core {

// One tick of the bunch resource/cirt timers. `dolly_unavailable` forces the
// cirt counter to complete immediately, matching the legacy `cv = mv + 1`
// shortcut. Stage selection and world callbacks stay in the caller.
struct BunchCycleTransition {
	int resource = 0;
	bool reroll_resource = false;
	int cirt_q = 0;
	bool cycle_complete = false;
	bool update_resource = false;
	bool end_game = false;
};

BunchCycleTransition TickBunchCycle(
	bool unable,
	int resource,
	int cirt_q,
	int cirt_max,
	bool dolly_unavailable,
	bool has_game,
	bool network
);

// Legacy uvsBunch::QuantCirt: non-current stages halve their cirt queue when
// the tick counter is a multiple of the stage time. A non-positive time is
// treated as never due instead of the legacy modulo-by-zero.
int BunchCirtDecay(int cirt_q, bool current_stage, int counter, int cycle_time);

// Legacy V_RACE_VANGER cap used by uvsBunch::game_now.
constexpr int kRaceVangerLimit = 6;

// Whether the current stage's game can be entered at this town. `town_match`
// is the caller's name comparison for the town-begin entry.
bool CanStartCultGame(
	bool has_game,
	int goods_end,
	int goods_beg,
	int total,
	bool is_race,
	bool town_match
);

// uvsBunch::game_soon scans forward from current+1 up to cycle_count-1 without
// wrapping back to the current stage, skipping unavailable dollying stages.
// Returns -1 when no later stage is available.
template <typename IsUnavailable>
int NextGameStage(int current_stage, int cycle_count, IsUnavailable is_unavailable) {
	if (cycle_count <= 0) {
		return -1;
	}
	int base = current_stage % cycle_count;
	if (base < 0) {
		base += cycle_count;
	}
	for (int i = 1; i < cycle_count; ++i) {
		const int stage = (base + i) % cycle_count;
		if (!is_unavailable(stage)) {
			return stage;
		}
	}
	return -1;
}

struct RealHunterDecision {
	bool active = false;
	bool give_start_goods = false;
};

// uvsBunch::addCirt: for every stage whose dolly index is present in param2,
// add the packed 3-bit strength to cirt_q[i] and accumulate the total.
// `stage_dolly_indices` and `cirt_q` have `stage_count` entries.
int AddCirtToStages(
	int param1,
	int param2,
	const int *stage_dolly_indices,
	int stage_count,
	int *cirt_q
);

// uvsBunch::real_hunter_now: the hunter may start only on an available dolly
// during a started race, and receives one start-goods item when available.
RealHunterDecision DecideRealHunter(
	bool dolly_unavailable,
	bool has_game,
	bool is_race,
	bool started,
	bool has_start_goods
);
// uvsBunch::game_exit. The legacy early return is 0 when the current dolly is
// not ready or its world is beyond the first four worlds. Otherwise scan
// stages starting after the current one and wrapping once: races require the
// town-begin name match, harvests match immediately. Returns -1 when no stage
// matches. `unavailable`, `has_game`, `is_race` and `town_matches` are stage
// callbacks.
template <
	typename DollyUnavailable,
	typename HasGame,
	typename GameIsRace,
	typename TownMatches>
int SelectGameExitStage(
	int current_stage,
	int cycle_count,
	bool current_dolly_unavailable,
	int current_world_index,
	DollyUnavailable unavailable,
	HasGame has_game,
	GameIsRace is_race,
	TownMatches town_matches
) {
	if (current_dolly_unavailable || current_world_index > 3) {
		return 0;
	}
	for (int i = 1; i <= cycle_count; ++i) {
		const int stage = (i + current_stage) % cycle_count;
		if (unavailable(stage) || !has_game(stage)) {
			continue;
		}
		if (is_race(stage)) {
			if (town_matches(stage)) {
				return stage;
			}
		} else {
			return stage;
		}
	}
	return -1;
}

// uvsBunch::game_wait_end. A harvest on a ready dolly in the first four
// worlds advances to the next cycle; everything else returns -1.
template <typename NextCycle>
int SelectGameWaitEndStage(
	bool has_game,
	bool is_harvest,
	bool dolly_available,
	int dolly_world_index,
	NextCycle next_cycle
) {
	if (has_game && is_harvest && dolly_available && dolly_world_index < 4) {
		return next_cycle();
	}
	return -1;
}

struct HarvestStartPlan {
	bool end_harvest = false;
	int score_base = 3;
	int score_range = 5;
};

// uvsBunch::begin_harvest: a waiting gamer ends the previous harvest; the
// first score starts at 3 + RND(5).
HarvestStartPlan PlanHarvestStart(bool gamer_wait_game, bool already_end);

// uvsBunch::begin_race: a race without configured start goods starts with
// V_RACE_VANGER (6); the gamer-at-start town branch either creates the start
// item or rolls luck against the configured goods count.
constexpr int kRaceStartGoods = 6;

enum class RaceStartBranch {
	None,
	StartGoods,
	GamerGoods,
};

RaceStartBranch PlanRaceStartBranch(
	bool no_goods_type,
	bool location_matches,
	bool gamer_in_shop
);

int RaceStartGoodsCount(bool no_goods_type, int configured_count);

bool RaceStartLotteryWins(
	int luck,
	int add_luck,
	int roll100,
	bool has_goods
);

struct RaceJoinPlan {
	bool join = false;
	bool take_goods = false;
	bool hunter = false;
	int goods_after = 0;
	int total_after = 0;
};

// uvsVanger::add_to_race: race-marked mechs join while below the race vanger
// limit; one configured start type selects the hunter status.
RaceJoinPlan PlanRaceJoin(
	bool race_mech,
	int total,
	int goods_count,
	bool one_goods_type
);

// uvsVanger::addGOODS: a vanger at the start town takes one configured good
// while any remain.
bool CanTakeStartGoods(bool town_matches, int goods_count);

// uvsBunch::addGOODS_any: only vangers waiting at an escave or spot receive
// cult-game goods.
bool CanReceiveCultGoods(bool awaiting_escave, bool awaiting_spot);

struct CirtGatherResult {
	int flags = 0;
	int mask = 0;
};

// uvsVanger::gatherCirt: only dollies in the current world contribute their
// packed cirt bits and dolly-index mask.
CirtGatherResult ApplyCirtGather(
	int flags,
	int mask,
	int dolly_cirt,
	int dolly_index,
	int current_world,
	int dolly_world
);

// Whether a race's town-begin entry matches the queried town. Harvests never
// match a town for game_soon/game_now.
bool CultTownMatches(bool is_race, bool town_is_escave, bool escave_matches, bool spot_matches);

// uvsBunch::game_soon after the next-stage scan: a race at the queried town.
bool GameSoonMatches(
	bool has_game,
	bool is_race,
	bool town_is_escave,
	bool escave_matches,
	bool spot_matches
);

// Legacy uvsBunch::Check: every stage dolly index must equal
// bios_index * 3 + stage + 1.
bool ValidateBunchDollyIndices(int bios_index, int cycle_count, const int *dolly_indices);

// Legacy bunch stage advance: start after the current stage, wrap at
// `cycle_count`, skip unavailable dollying stages, and report -1 when every
// stage is unavailable (after one extra probe, matching the original loop).
template <typename IsUnavailable>
int NextAvailableStage(int current_stage, int cycle_count, IsUnavailable is_unavailable) {
	if (cycle_count <= 0) {
		return -1;
	}

	int stage = current_stage % cycle_count;
	if (stage < 0) {
		stage += cycle_count;
	}
	int next = stage + 1;
	if (next == cycle_count) {
		next = 0;
	}

	int steps = 0;
	while (is_unavailable(next)) {
		++next;
		if (next == cycle_count) {
			next = 0;
		}
		++steps;
		if (steps > cycle_count) {
			return -1;
		}
	}
	return next;
}

struct CirtDelivery {
	int cirt_q = 0;
	int gamer_cirt = 0;
	bool end_cycle = false;
};

// uvsVanger::sellCirt/_sellCirt_: a delivered container adds its strength to
// the stage queue and the gamer total; reaching cirtMAX fires END_CYCLE.
CirtDelivery ApplyCirtDelivery(
	int cirt_q,
	int cirt_max,
	int gamer_cirt,
	int strength
);

// Legacy getPreviousCycle: start at cycle-1 (wrapping once), then walk
// backwards through unavailable stages and report -1 after one extra probe.
template <typename IsUnavailable>
int PreviousAvailableStage(int cycle, int cycle_count, IsUnavailable is_unavailable) {
	if (cycle_count <= 0) {
		return -1;
	}

	int stage = cycle - 1;
	stage %= cycle_count;
	if (stage < 0) {
		stage += cycle_count;
	}

	int steps = 0;
	while (is_unavailable(stage)) {
		if (--stage < 0) {
			stage = cycle_count - 1;
		}
		++steps;
		if (steps > cycle_count) {
			return -1;
		}
	}
	return stage;
}

// uvsBunch::begin_race locTimer: base wait plus a dominance percentage.
int RaceWaitTicks(int base_wait, int dominance);

enum class HarvestFarmerSpawn {
	NetworkSkip,
	KronPatrol,
	WorldFlyFarmer,
};

// uvsBunch::begin_harvest farmer spawning: network games skip, a current-world
// Kron game uses the patrol farmer, everything else adds a world fly farmer.
HarvestFarmerSpawn PlanHarvestFarmerSpawn(
	bool network,
	bool current_world,
	bool kron_active
);

} // namespace vangers::core

#endif // VANGERS_CORE_BUNCH_RULES_H
