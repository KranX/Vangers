#include "core/bunch_rules.h"
#include "core/quest_rules.h"
#include "core/universe.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

bool Call(vangers::script::ScriptEngine &engine, const std::string &call, std::string *error) {
	return engine.LoadString(call, "bunch shadow", error);
}

std::string LuaFlags(const std::vector<bool> &unavailable) {
	std::string text = "{";
	for (std::size_t i = 0; i < unavailable.size(); ++i) {
		if (i > 0) {
			text += ",";
		}
		text += unavailable[i] ? "true" : "false";
	}
	text += "}";
	return text;
}

std::string LuaInts(const std::vector<int> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i > 0) {
			text += ",";
		}
		text += std::to_string(values[i]);
	}
	text += "}";
	return text;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("universe/bunch.lua", &error), "load bunch rules", error);
	Check(
		engine.LoadString(
			"function bunch_next(current, count, flags) "
			"bunch_stage = vangers.universe.bunch.next_stage(current, count, flags) "
			"or -1 end; "
			"function bunch_previous(cycle, count, flags) "
			"bunch_prev_stage = vangers.universe.bunch.previous_stage(cycle, count, "
			"flags) or -1 end; "
			"function bunch_tick(unable, resource, q, max, dolly, has_game, network, "
			"current, count, flags, games) "
			"local r = vangers.universe.bunch.tick(unable, resource, q, max, dolly, "
			"has_game, network, current, count, flags, games) "
			"bunch_resource = r.resource bunch_reroll = r.reroll and 1 or 0 "
			"bunch_q = r.cirt_q bunch_complete = r.cycle_complete and 1 or 0 "
			"bunch_update = r.update_resource and 1 or 0 "
			"bunch_end = r.end_game and 1 or 0 bunch_next_stage = r.next_stage "
			"bunch_stage = r.current_stage bunch_unable = r.became_unable and 1 or 0 "
			"bunch_goods = r.change_goods and 1 or 0 "
			"bunch_begin = r.begin_game and 1 or 0 end; "
			"function bunch_decay(q, current, counter, time) bunch_value = "
			"vangers.universe.bunch.cirt_decay(q, current, 0, counter, time) end; "
			"function bunch_score(p1, p2, stages, current, count, abort) "
			"local s = vangers.universe.bunch.score_cirt(p1, p2, stages, current, "
			"count, abort) bunch_good = s.good bunch_bad = s.bad "
			"bunch_cool = s.cool_index bunch_strength = s.strength "
			"bunch_accepted = s.accepted and 1 or 0 end; "
			"function bunch_can_start(has_game, goods_end, goods_beg, total, is_race, "
			"town) bunch_start = vangers.universe.bunch.can_start_game(has_game, "
			"goods_end, goods_beg, total, is_race, town) and 1 or 0 end; "
			"function bunch_game_stage(current, count, flags) bunch_game_stage = "
			"vangers.universe.bunch.next_game_stage(current, count, flags) or -1 end; "
			"function bunch_hunter(dolly, has_game, is_race, started, goods) "
			"local d = vangers.universe.bunch.real_hunter(dolly, has_game, is_race, "
			"started, goods) bunch_hunter_active = d.active and 1 or 0 "
			"bunch_hunter_goods = d.give_start_goods and 1 or 0 end; "
			"function bunch_add(p1, p2, stages, values) local q = {} "
			"for i = 1, #values do q[i] = values[i] end "
			"bunch_add_total = vangers.universe.bunch.add_cirt(p1, p2, stages, q) "
			"for i = 1, 6 do bunch_q[i] = q[i] or 0 end end; "
			"function bunch_exit(current, count, dolly_unavailable, world, unavailable, "
			"has_game, is_race, town) bunch_exit_stage = "
			"vangers.universe.bunch.game_exit_stage(current, count, dolly_unavailable, "
			"world, unavailable, has_game, is_race, town) end; "
			"function bunch_wait_end(has_game, is_harvest, dolly_available, world, next_stage) "
			"bunch_wait_stage = vangers.universe.bunch.game_wait_end_stage(has_game, "
			"is_harvest, dolly_available, world, next_stage) end "
			"function bunch_town_match(is_race, town_is_escave, escave_matches, spot_matches) "
			"bunch_town = vangers.universe.bunch.cult_town_matches("
			"is_race, town_is_escave, escave_matches, spot_matches) and 1 or 0 end "
			"function bunch_game_soon(has_game, is_race, town_is_escave, escave_matches, "
			"spot_matches) bunch_soon = vangers.universe.bunch.game_soon_matches("
			"has_game, is_race, town_is_escave, escave_matches, spot_matches) "
			"and 1 or 0 end; "
			"function bunch_dolly(bios, indices) bunch_dolly_ok = "
			"vangers.universe.bunch.validate_dolly_indices(bios, indices) "
			"and 1 or 0 end; "
			"function bunch_delivery(q, max_q, gamer, strength) "
			"local p = vangers.universe.bunch.apply_cirt_delivery("
			"q, max_q, gamer, strength) "
			"bunch_delivery_q = p.cirt_q "
			"bunch_delivery_gamer = p.gamer_cirt "
			"bunch_delivery_end = p.end_cycle and 1 or 0 end; "
			"function bunch_harvest_start(wait, ended) "
			"local p = vangers.universe.bunch.plan_harvest_start(wait, ended) "
			"bunch_harvest_end = p.end_harvest and 1 or 0 "
			"bunch_harvest_base = p.score_base "
			"bunch_harvest_range = p.score_range end; "
			"function bunch_race_branch(no_goods, location, shop) "
			"bunch_race_branch_value = "
			"vangers.universe.bunch.plan_race_start_branch("
			"no_goods, location, shop) end; "
			"function bunch_race_count(no_goods, configured) bunch_race_count_value = "
			"vangers.universe.bunch.race_start_goods_count(no_goods, configured) end; "
			"function bunch_race_lottery(luck, add_luck, roll, goods) "
			"bunch_race_lottery_ok = vangers.universe.bunch.race_start_lottery_wins("
			"luck, add_luck, roll, goods) and 1 or 0 end; "
			"function bunch_cult_wait(escave, spot) bunch_cult_ok = "
			"vangers.universe.bunch.can_receive_cult_goods(escave, spot) "
			"and 1 or 0 end; "
			"function bunch_harvest_delivery(matches, count) "
			"local p = vangers.universe.bunch.plan_harvest_delivery(matches, count) "
			"bunch_delivery_accept = p.accept and 1 or 0 "
			"bunch_delivery_reward = p.reward end; "
			"function bunch_race_delivery(matches, goods, end_count, after) "
			"local p = vangers.universe.bunch.plan_race_delivery("
			"matches, goods, end_count, after) "
			"bunch_delivery_counted = p.counted and 1 or 0 "
			"bunch_delivery_refund = p.refund and 1 or 0 "
			"bunch_delivery_reward = p.reward end; "
			"function bunch_race_join(mech, total, goods, one_type) "
			"local p = vangers.universe.bunch.plan_race_join("
			"mech, total, goods, one_type) "
			"bunch_join = p.join and 1 or 0 "
			"bunch_join_goods = p.take_goods and 1 or 0 "
			"bunch_join_hunter = p.hunter and 1 or 0 "
			"bunch_join_goods_after = p.goods_after "
			"bunch_join_total_after = p.total_after end; "
			"function bunch_take_goods(matches, goods) bunch_take_ok = "
			"vangers.universe.bunch.can_take_start_goods(matches, goods) "
			"and 1 or 0 end; "
			"function bunch_gather(flags, mask, cirt, index, current, dolly) "
			"local p = vangers.universe.bunch.apply_cirt_gather("
			"flags, mask, cirt, index, current, dolly) "
			"bunch_gather_flags = p.flags bunch_gather_mask = p.mask end",
			"bunch wrappers",
			&error
		),
		"define bunch wrappers",
		error
	);

	for (int cycle_count = 0; cycle_count <= 4; ++cycle_count) {
		std::vector<std::vector<bool>> patterns;
		patterns.push_back(std::vector<bool>(cycle_count, false));
		patterns.push_back(std::vector<bool>(cycle_count, true));
		for (int blocked = 0; blocked < cycle_count; ++blocked) {
			std::vector<bool> flags(cycle_count, false);
			flags[blocked] = true;
			patterns.push_back(flags);
		}
		for (int parity = 0; parity < 2; ++parity) {
			std::vector<bool> flags(cycle_count, false);
			for (int i = 0; i < cycle_count; ++i) {
				flags[i] = (i % 2) == parity;
			}
			patterns.push_back(flags);
		}

		for (int current = -1; current <= cycle_count + 1; ++current) {
			for (const std::vector<bool> &flags : patterns) {
				const int expected = core::NextAvailableStage(
					current, cycle_count, [&flags](int stage) {
						return flags[static_cast<std::size_t>(stage)];
					}
				);
				const std::string call = "bunch_next(" + std::to_string(current) + ", " +
										 std::to_string(cycle_count) + ", " +
										 LuaFlags(flags) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "bunch_stage", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"next stage " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}

		for (int cycle = -1; cycle <= cycle_count + 1; ++cycle) {
			for (const std::vector<bool> &flags : patterns) {
				const int expected = core::PreviousAvailableStage(
					cycle, cycle_count, [&flags](int stage) {
						return flags[static_cast<std::size_t>(stage)];
					}
				);
				const std::string call = "bunch_previous(" + std::to_string(cycle) +
										 ", " + std::to_string(cycle_count) + ", " +
										 LuaFlags(flags) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "bunch_prev_stage", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"previous stage " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}

		for (int current = -1; current <= cycle_count + 1; ++current) {
			for (const std::vector<bool> &flags : patterns) {
				const int expected = core::NextGameStage(
					current, cycle_count, [&flags](int stage) {
						return flags[static_cast<std::size_t>(stage)];
					}
				);
				const std::string call = "bunch_game_stage(" + std::to_string(current) +
										 ", " + std::to_string(cycle_count) + ", " +
										 LuaFlags(flags) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "bunch_game_stage", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"next game stage " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	for (int cycle_count = 0; cycle_count <= 3; ++cycle_count) {
		std::vector<std::vector<bool>> patterns;
		patterns.push_back(std::vector<bool>(cycle_count, false));
		patterns.push_back(std::vector<bool>(cycle_count, true));
		for (int blocked = 0; blocked < cycle_count; ++blocked) {
			std::vector<bool> flags(cycle_count, false);
			flags[blocked] = true;
			patterns.push_back(flags);
		}

		std::vector<std::vector<bool>> game_patterns;
		game_patterns.push_back(std::vector<bool>(cycle_count, false));
		game_patterns.push_back(std::vector<bool>(cycle_count, true));

		for (int current = -1; current <= cycle_count + 1; ++current) {
			for (const std::vector<bool> &flags : patterns) {
				for (const std::vector<bool> &games : game_patterns) {
					for (bool dolly : {false, true}) {
						for (bool has_game : {false, true}) {
							for (bool network : {false, true}) {
								for (int cirt_max : {1, 2}) {
									for (int cirt_q : {0, cirt_max}) {
										for (int resource : {-1, 0}) {
											const core::BunchCycleTransition cycle =
												core::TickBunchCycle(
													false,
													resource,
													cirt_q,
													cirt_max,
													dolly,
													has_game,
													network
												);
											int expected_stage = current;
											int expected_next = -1;
											bool expected_became_unable = false;
											bool expected_change_goods = false;
											bool expected_begin_game = false;
											if (cycle.cycle_complete) {
												const int next = core::NextAvailableStage(
													current, cycle_count, [&flags](int stage) {
														return flags[static_cast<std::size_t>(
															stage
														)];
													}
												);
												if (next < 0) {
													expected_became_unable = true;
													expected_stage = 0;
												} else {
													expected_next = next;
													expected_stage = next;
													expected_change_goods = true;
													expected_begin_game =
														games[static_cast<std::size_t>(next)] &&
														!network;
												}
											}
											const std::string call = "bunch_tick(false, " +
												std::to_string(resource) + ", " +
												std::to_string(cirt_q) + ", " +
												std::to_string(cirt_max) + ", " +
												(dolly ? "true" : "false") + ", " +
												(has_game ? "true" : "false") + ", " +
												(network ? "true" : "false") + ", " +
												std::to_string(current) + ", " +
												std::to_string(cycle_count) + ", " +
												LuaFlags(flags) + ", " + LuaFlags(games) + ")";
											if (!Call(engine, call, &error)) {
												continue;
											}
											double actual_resource = 0;
											double actual_reroll = 0;
											double actual_q = 0;
											double actual_complete = 0;
											double actual_update = 0;
											double actual_end = 0;
											double actual_next_stage = 0;
											double actual_stage = 0;
											double actual_unable = 0;
											double actual_goods = 0;
											double actual_begin = 0;
											if (!Eval(
													engine,
													"bunch_resource",
													&actual_resource,
													&error
												) ||
												!Eval(engine, "bunch_reroll", &actual_reroll, &error) ||
												!Eval(engine, "bunch_q", &actual_q, &error) ||
												!Eval(
													engine,
													"bunch_complete",
													&actual_complete,
													&error
												) ||
												!Eval(engine, "bunch_update", &actual_update, &error) ||
												!Eval(engine, "bunch_end", &actual_end, &error) ||
												!Eval(
													engine,
													"bunch_next_stage",
													&actual_next_stage,
													&error
												) ||
												!Eval(engine, "bunch_stage", &actual_stage, &error) ||
												!Eval(engine, "bunch_unable", &actual_unable, &error) ||
												!Eval(engine, "bunch_goods", &actual_goods, &error) ||
												!Eval(engine, "bunch_begin", &actual_begin, &error)) {
												continue;
											}
											Check(
												actual_resource == cycle.resource &&
													(actual_reroll != 0.0) ==
														cycle.reroll_resource &&
													actual_q == cycle.cirt_q &&
													(actual_complete != 0.0) ==
														cycle.cycle_complete &&
													(actual_update != 0.0) ==
														cycle.update_resource &&
													(actual_end != 0.0) == cycle.end_game &&
													actual_next_stage == expected_next &&
													actual_stage == expected_stage &&
													(actual_unable != 0.0) ==
														expected_became_unable &&
													(actual_goods != 0.0) ==
														expected_change_goods &&
													(actual_begin != 0.0) == expected_begin_game,
												"bunch tick " + call
											);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	for (int resource : {-1, 0}) {
		for (int cirt_q : {0, 2}) {
			const core::BunchCycleTransition cycle =
				core::TickBunchCycle(true, resource, cirt_q, 2, false, true, false);
			const std::string call = "bunch_tick(true, " + std::to_string(resource) + ", " +
				std::to_string(cirt_q) + ", 2, false, true, false, 1, 1, {}, {})";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual_resource = 0;
			double actual_reroll = 0;
			double actual_q = 0;
			double actual_complete = 0;
			if (!Eval(engine, "bunch_resource", &actual_resource, &error) ||
				!Eval(engine, "bunch_reroll", &actual_reroll, &error) ||
				!Eval(engine, "bunch_q", &actual_q, &error) ||
				!Eval(engine, "bunch_complete", &actual_complete, &error)) {
				continue;
			}
			Check(
				actual_resource == cycle.resource &&
					(actual_reroll != 0.0) == cycle.reroll_resource &&
					actual_q == cycle.cirt_q &&
					(actual_complete != 0.0) == cycle.cycle_complete,
				"bunch unable tick " + call
			);
		}
	}

	for (int q : {0, 1, 7, 100, 1024}) {
		for (int counter : {0, 1, 2, 5, 10, 19}) {
			for (int time : {0, 1, 2, 3, 5, 10, 20}) {
				for (bool current : {false, true}) {
					const int expected = core::BunchCirtDecay(q, current, counter, time);
					const std::string call = "bunch_decay(" + std::to_string(q) + ", " +
						(current ? "true" : "false") + ", " + std::to_string(counter) +
						", " + std::to_string(time) + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual = 0;
					if (!Eval(engine, "bunch_value", &actual, &error)) {
						continue;
					}
					Check(
						actual == static_cast<double>(expected),
						"bunch cirt decay " + call,
						std::to_string(actual) + " != " + std::to_string(expected)
					);
				}
			}
		}
	}

	const std::vector<std::vector<int>> stage_sets = {
		{},
		{0},
		{0, 1},
		{1, 2, 0},
		{3, 1},
		{2},
	};
	const auto pack = [](int a, int b, int c, int d) {
		return (a << 3) | (b << 6) | (c << 9) | (d << 12);
	};
	const std::vector<int> param1_values = {
		0,
		pack(1, 2, 3, 4),
		pack(7, 7, 7, 7),
		pack(2, 5, 1, 7),
		0x7FFFFFFF,
		-1,
	};
	for (const std::vector<int> &stages : stage_sets) {
		for (int current : {0, 1, 2, 3}) {
			for (int count : {3, 4, 5}) {
				for (int param2 = 0; param2 < 16; ++param2) {
					for (int param1 : param1_values) {
						for (bool abort : {false, true}) {
							const core::CirtContainerScore expected =
								core::ScoreCirtContainer(
									param1,
									param2,
									stages.data(),
									static_cast<int>(stages.size()),
									current,
									count,
									abort
								);
							const std::string call = "bunch_score(" +
								std::to_string(param1) + ", " + std::to_string(param2) +
								", " + LuaInts(stages) + ", " + std::to_string(current) +
								", " + std::to_string(count) + ", " +
								(abort ? "true" : "false") + ")";
							if (!Call(engine, call, &error)) {
								continue;
							}
							double actual_good = 0;
							double actual_bad = 0;
							double actual_cool = 0;
							double actual_strength = 0;
							double actual_accepted = 0;
							if (!Eval(engine, "bunch_good", &actual_good, &error) ||
								!Eval(engine, "bunch_bad", &actual_bad, &error) ||
								!Eval(engine, "bunch_cool", &actual_cool, &error) ||
								!Eval(engine, "bunch_strength", &actual_strength, &error) ||
								!Eval(engine, "bunch_accepted", &actual_accepted, &error)) {
								continue;
							}
							Check(
								actual_good == expected.good &&
									actual_bad == expected.bad &&
									actual_cool == expected.cool_index &&
									actual_strength == expected.strength &&
									(actual_accepted != 0.0) == expected.accepted,
								"cirt score shadow " + call
							);
						}
					}
				}
			}
		}
	}

	for (bool has_game : {false, true}) {
		for (int goods_end : {0, 1, 4}) {
			for (int goods_beg : {0, 1, 6}) {
				for (int total : {0, 6, 7, 10}) {
					for (bool is_race : {false, true}) {
						for (bool town_match : {false, true}) {
							const bool expected = core::CanStartCultGame(
								has_game,
								goods_end,
								goods_beg,
								total,
								is_race,
								town_match
							);
							const std::string call = "bunch_can_start(" +
								std::string(has_game ? "true" : "false") + ", " +
								std::to_string(goods_end) + ", " + std::to_string(goods_beg) +
								", " + std::to_string(total) + ", " +
								(is_race ? "true" : "false") + ", " +
								(town_match ? "true" : "false") + ")";
							if (!Call(engine, call, &error)) {
								continue;
							}
							double actual = 0;
							if (!Eval(engine, "bunch_start", &actual, &error)) {
								continue;
							}
							Check(
								(actual != 0.0) == expected,
								"can start cult game " + call
							);
						}
					}
				}
			}
		}
	}

	for (int mask = 0; mask < 32; ++mask) {
		const bool dolly = (mask & 1) != 0;
		const bool has_game = (mask & 2) != 0;
		const bool is_race = (mask & 4) != 0;
		const bool started = (mask & 8) != 0;
		const bool goods = (mask & 16) != 0;
		const core::RealHunterDecision expected =
			core::DecideRealHunter(dolly, has_game, is_race, started, goods);
		const std::string call = "bunch_hunter(" +
			std::string(dolly ? "true" : "false") + ", " +
			(has_game ? "true" : "false") + ", " + (is_race ? "true" : "false") +
			", " + (started ? "true" : "false") + ", " +
			(goods ? "true" : "false") + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual_active = 0;
		double actual_goods = 0;
		if (!Eval(engine, "bunch_hunter_active", &actual_active, &error) ||
			!Eval(engine, "bunch_hunter_goods", &actual_goods, &error)) {
			continue;
		}
		Check(
			(actual_active != 0.0) == expected.active &&
				(actual_goods != 0.0) == expected.give_start_goods,
			"real hunter shadow " + call
		);
	}

	const std::vector<std::vector<int>> add_stage_sets = {
		{0, 1, 2},
		{2, 0},
		{1},
		{3, 2, 1, 0},
	};
	const std::vector<std::vector<int>> initial_cirt = {
		{0, 0, 0, 0},
		{1, 5, 10, 0},
		{-3, 7, 100, 4},
	};
	for (const std::vector<int> &stages : add_stage_sets) {
		for (int param2 = 0; param2 < 16; ++param2) {
			for (int param1 : param1_values) {
				for (const std::vector<int> &values : initial_cirt) {
					if (stages.size() > values.size()) {
						continue;
					}
					std::vector<int> expected_q(stages.begin(), stages.end());
					for (std::size_t i = 0; i < stages.size(); ++i) {
						expected_q[i] = values[i];
					}
					const int expected_total = core::AddCirtToStages(
						param1,
						param2,
						stages.data(),
						static_cast<int>(stages.size()),
						expected_q.data()
					);
					const std::string call = "bunch_add(" + std::to_string(param1) +
						", " + std::to_string(param2) + ", " + LuaInts(stages) + ", " +
						LuaInts(std::vector<int>(values.begin(), values.begin() + stages.size())) +
						")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual_total = 0;
					if (!Eval(engine, "bunch_add_total", &actual_total, &error)) {
						continue;
					}
					bool q_ok = actual_total == static_cast<double>(expected_total);
					for (std::size_t i = 0; i < stages.size() && q_ok; ++i) {
						double actual_q = 0;
						if (!Eval(
								engine,
								"bunch_q[" + std::to_string(i + 1) + "]",
								&actual_q,
								&error
							)) {
							q_ok = false;
							break;
						}
						q_ok = actual_q == static_cast<double>(expected_q[i]);
					}
					Check(q_ok, "add cirt shadow " + call);
				}
			}
		}
	}

	// Game exit stage: deterministic pseudo-random stage tables across cycle
	// sizes, dolly readiness, world indices and town matches.
	std::uint32_t random_state = 0x51ee7u;
	auto next_random = [&random_state]() {
		random_state = random_state * 1664525u + 1013904223u;
		return random_state >> 8;
	};
	for (int count = 1; count <= 4; ++count) {
		for (int iteration = 0; iteration < 80; ++iteration) {
			std::vector<bool> unavailable(static_cast<std::size_t>(count));
			std::vector<bool> has_game(static_cast<std::size_t>(count));
			std::vector<bool> is_race(static_cast<std::size_t>(count));
			std::vector<bool> town_match(static_cast<std::size_t>(count));
			for (int i = 0; i < count; ++i) {
				unavailable[i] = (next_random() & 1) != 0;
				has_game[i] = (next_random() & 1) != 0;
				is_race[i] = (next_random() & 1) != 0;
				town_match[i] = (next_random() & 1) != 0;
			}
			const int current = static_cast<int>(next_random() % static_cast<unsigned>(count));
			const bool dolly_unavailable = (next_random() & 1) != 0;
			const int world = static_cast<int>(next_random() % 7) - 1;

			const int expected = core::SelectGameExitStage(
				current,
				count,
				dolly_unavailable,
				world,
				[&unavailable](int stage) { return unavailable[stage]; },
				[&has_game](int stage) { return has_game[stage]; },
				[&is_race](int stage) { return is_race[stage]; },
				[&town_match](int stage) { return town_match[stage]; }
			);
			const std::string call = "bunch_exit(" + std::to_string(current) + ", " +
				std::to_string(count) + ", " + (dolly_unavailable ? "true" : "false") + ", " +
				std::to_string(world) + ", " + LuaFlags(unavailable) + ", " +
				LuaFlags(has_game) + ", " + LuaFlags(is_race) + ", " +
				LuaFlags(town_match) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "bunch_exit_stage", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"game exit shadow " + call,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}
	}

	// Game wait end: all game type/readiness/world combinations.
	for (int has_game = 0; has_game <= 1; ++has_game) {
		for (int is_harvest = 0; is_harvest <= 1; ++is_harvest) {
			for (int dolly_available = 0; dolly_available <= 1; ++dolly_available) {
				for (int world = -1; world <= 5; ++world) {
					for (int next_stage = 0; next_stage <= 3; ++next_stage) {
						const int expected = core::SelectGameWaitEndStage(
							has_game != 0,
							is_harvest != 0,
							dolly_available != 0,
							world,
							[next_stage]() { return next_stage; }
						);
						const std::string call = "bunch_wait_end(" +
							std::string(has_game ? "true" : "false") + ", " +
							(is_harvest ? "true" : "false") + ", " +
							(dolly_available ? "true" : "false") + ", " +
							std::to_string(world) + ", " + std::to_string(next_stage) + ")";
						if (!Call(engine, call, &error)) {
							continue;
						}
						double actual = 0;
						if (!Eval(engine, "bunch_wait_stage", &actual, &error)) {
							continue;
						}
						Check(
							actual == static_cast<double>(expected),
							"game wait end shadow " + call,
							std::to_string(actual) + " != " + std::to_string(expected)
						);
					}
				}
			}
		}
	}

	for (int mask = 0; mask < 16; ++mask) {
		const bool is_race = (mask & 1) != 0;
		const bool town_is_escave = (mask & 2) != 0;
		const bool escave_matches = (mask & 4) != 0;
		const bool spot_matches = (mask & 8) != 0;
		const bool expected = core::CultTownMatches(
			is_race,
			town_is_escave,
			escave_matches,
			spot_matches
		);
		const std::string call = "bunch_town_match(" +
			std::string(is_race ? "true" : "false") + ", " +
			(town_is_escave ? "true" : "false") + ", " +
			(escave_matches ? "true" : "false") + ", " +
			(spot_matches ? "true" : "false") + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "bunch_town", &actual, &error)) {
			continue;
		}
		Check((actual != 0.0) == expected, "cult town match " + call);
	}

	for (int mask = 0; mask < 32; ++mask) {
		const bool has_game = (mask & 1) != 0;
		const bool is_race = (mask & 2) != 0;
		const bool town_is_escave = (mask & 4) != 0;
		const bool escave_matches = (mask & 8) != 0;
		const bool spot_matches = (mask & 16) != 0;
		const bool expected = core::GameSoonMatches(
			has_game,
			is_race,
			town_is_escave,
			escave_matches,
			spot_matches
		);
		const std::string call = "bunch_game_soon(" +
			std::string(has_game ? "true" : "false") + ", " +
			(is_race ? "true" : "false") + ", " +
			(town_is_escave ? "true" : "false") + ", " +
			(escave_matches ? "true" : "false") + ", " +
			(spot_matches ? "true" : "false") + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "bunch_soon", &actual, &error)) {
			continue;
		}
		Check((actual != 0.0) == expected, "game soon match " + call);
	}

	for (int bios = -1; bios <= 3; ++bios) {
		for (int count = 0; count <= 3; ++count) {
			std::vector<int> valid(static_cast<std::size_t>(count));
			for (int stage = 0; stage < count; ++stage) {
				valid[static_cast<std::size_t>(stage)] = bios * 3 + stage + 1;
			}
			std::vector<std::vector<int>> patterns = {valid};
			for (int stage = 0; stage < count; ++stage) {
				std::vector<int> broken = valid;
				broken[static_cast<std::size_t>(stage)]++;
				patterns.push_back(broken);
			}
			for (const std::vector<int> &indices : patterns) {
				const bool expected = core::ValidateBunchDollyIndices(
					bios,
					count,
					indices.data()
				);
				const std::string call = "bunch_dolly(" + std::to_string(bios) + ", " +
					LuaInts(indices) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "bunch_dolly_ok", &actual, &error)) {
					continue;
				}
				Check((actual != 0.0) == expected, "bunch dolly shadow " + call);
			}
		}
	}

	for (int q : {0, 3, 9}) {
		for (int max_q : {0, 5, 10}) {
			for (int gamer : {0, 7}) {
				for (int strength : {0, 1, 5, 12}) {
					const core::CirtDelivery expected =
						core::ApplyCirtDelivery(q, max_q, gamer, strength);
					const std::string call = "bunch_delivery(" +
						std::to_string(q) + ", " + std::to_string(max_q) + ", " +
						std::to_string(gamer) + ", " + std::to_string(strength) + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual_q = 0;
					double actual_gamer = 0;
					double actual_end = 0;
					if (!Eval(engine, "bunch_delivery_q", &actual_q, &error) ||
						!Eval(engine, "bunch_delivery_gamer", &actual_gamer, &error) ||
						!Eval(engine, "bunch_delivery_end", &actual_end, &error)) {
						continue;
					}
					Check(
						actual_q == expected.cirt_q &&
							actual_gamer == expected.gamer_cirt &&
							(actual_end != 0.0) == expected.end_cycle,
						"cirt delivery shadow " + call
					);
				}
			}
		}
	}

	for (int wait = 0; wait < 2; ++wait) {
		for (int ended = 0; ended < 2; ++ended) {
			const core::HarvestStartPlan expected =
				core::PlanHarvestStart(wait != 0, ended != 0);
			const std::string call = "bunch_harvest_start(" +
				std::string(wait ? "true" : "false") + ", " +
				std::string(ended ? "true" : "false") + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double end = 0;
			double base = 0;
			double range = 0;
			if (!Eval(engine, "bunch_harvest_end", &end, &error) ||
				!Eval(engine, "bunch_harvest_base", &base, &error) ||
				!Eval(engine, "bunch_harvest_range", &range, &error)) {
				continue;
			}
			Check(
				(end != 0.0) == expected.end_harvest &&
					base == expected.score_base && range == expected.score_range,
				"harvest start shadow " + call
			);
		}
	}

	const auto branch_name = [](core::RaceStartBranch branch) {
		switch (branch) {
		case core::RaceStartBranch::None:
			return "none";
		case core::RaceStartBranch::StartGoods:
			return "start_goods";
		case core::RaceStartBranch::GamerGoods:
			return "gamer_goods";
		}
		return "?";
	};
	for (int no_goods = 0; no_goods < 2; ++no_goods) {
		for (int location = 0; location < 2; ++location) {
			for (int shop = 0; shop < 2; ++shop) {
				const core::RaceStartBranch expected = core::PlanRaceStartBranch(
					no_goods != 0,
					location != 0,
					shop != 0
				);
				const std::string call = "bunch_race_branch(" +
					std::string(no_goods ? "true" : "false") + ", " +
					std::string(location ? "true" : "false") + ", " +
					std::string(shop ? "true" : "false") + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double ok = 0;
				if (!Eval(
						engine,
						"(bunch_race_branch_value == '" +
							std::string(branch_name(expected)) + "' and 1 or 0)",
						&ok,
						&error
					)) {
					continue;
				}
				Check(ok == 1.0, "race start branch shadow " + call);

				const int count =
					core::RaceStartGoodsCount(no_goods != 0, 4);
				const std::string count_call = "bunch_race_count(" +
					std::string(no_goods ? "true" : "false") + ", 4)";
				if (Call(engine, count_call, &error)) {
					double actual = 0;
					if (Eval(engine, "bunch_race_count_value", &actual, &error)) {
						Check(actual == count, "race start count shadow " + count_call);
					}
				}
			}
		}
	}

	for (int luck : {0, 10, 99, 120}) {
		for (int add : {0, 5}) {
			for (int roll : {0, 50, 100}) {
				for (int goods = 0; goods < 2; ++goods) {
					const bool expected =
						core::RaceStartLotteryWins(luck, add, roll, goods != 0);
					const std::string call = "bunch_race_lottery(" +
						std::to_string(luck) + ", " + std::to_string(add) + ", " +
						std::to_string(roll) + ", " +
						std::string(goods ? "true" : "false") + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual = 0;
					if (Eval(engine, "bunch_race_lottery_ok", &actual, &error)) {
						Check((actual != 0.0) == expected, "race lottery shadow " + call);
					}
				}
			}
		}
	}

	for (int escave = 0; escave < 2; ++escave) {
		for (int spot = 0; spot < 2; ++spot) {
			const bool expected =
				core::CanReceiveCultGoods(escave != 0, spot != 0);
			const std::string call = "bunch_cult_wait(" +
				std::string(escave ? "true" : "false") + ", " +
				std::string(spot ? "true" : "false") + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "bunch_cult_ok", &actual, &error)) {
				Check((actual != 0.0) == expected, "cult goods shadow " + call);
			}
		}
	}

	for (int matches = 0; matches < 2; ++matches) {
		for (int count : {-1, 0, 1, 5}) {
			const core::HarvestDeliveryPlan expected =
				core::PlanHarvestDelivery(matches != 0, count);
			const std::string call = "bunch_harvest_delivery(" +
				std::string(matches ? "true" : "false") + ", " +
				std::to_string(count) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double accept = 0;
			double reward = 0;
			if (!Eval(engine, "bunch_delivery_accept", &accept, &error) ||
				!Eval(engine, "bunch_delivery_reward", &reward, &error)) {
				continue;
			}
			Check(
				(accept != 0.0) == expected.accept && reward == expected.reward,
				"harvest delivery shadow " + call
			);
		}
	}

	for (int matches = 0; matches < 2; ++matches) {
		for (int goods = 0; goods < 2; ++goods) {
			for (int end_count : {0, 1, 3}) {
				for (int after = 0; after < 2; ++after) {
					const core::RaceDeliveryPlan expected = core::PlanRaceDelivery(
						matches != 0,
						goods != 0,
						end_count,
						after != 0
					);
					const std::string call = "bunch_race_delivery(" +
						std::string(matches ? "true" : "false") + ", " +
						std::string(goods ? "true" : "false") + ", " +
						std::to_string(end_count) + ", " +
						std::string(after ? "true" : "false") + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double counted = 0;
					double refund = 0;
					double reward = 0;
					if (!Eval(engine, "bunch_delivery_counted", &counted, &error) ||
						!Eval(engine, "bunch_delivery_refund", &refund, &error) ||
						!Eval(engine, "bunch_delivery_reward", &reward, &error)) {
						continue;
					}
					Check(
						(counted != 0.0) == expected.counted &&
							(refund != 0.0) == expected.refund &&
							reward == expected.reward,
						"race delivery shadow " + call
					);
				}
			}
		}
	}

	for (int mech = 0; mech < 2; ++mech) {
		for (int total : {-1, 0, 5, 6}) {
			for (int goods : {-1, 0, 2}) {
				for (int one_type = 0; one_type < 2; ++one_type) {
					const core::RaceJoinPlan expected = core::PlanRaceJoin(
						mech != 0,
						total,
						goods,
						one_type != 0
					);
					const std::string call = "bunch_race_join(" +
						std::string(mech ? "true" : "false") + ", " +
						std::to_string(total) + ", " + std::to_string(goods) + ", " +
						std::string(one_type ? "true" : "false") + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double join = 0;
					double take = 0;
					double hunter = 0;
					double goods_after = 0;
					double total_after = 0;
					if (!Eval(engine, "bunch_join", &join, &error) ||
						!Eval(engine, "bunch_join_goods", &take, &error) ||
						!Eval(engine, "bunch_join_hunter", &hunter, &error) ||
						!Eval(engine, "bunch_join_goods_after", &goods_after, &error) ||
						!Eval(engine, "bunch_join_total_after", &total_after, &error)) {
						continue;
					}
					Check(
						(join != 0.0) == expected.join &&
							(take != 0.0) == expected.take_goods &&
							(hunter != 0.0) == expected.hunter &&
							goods_after == expected.goods_after &&
							total_after == expected.total_after,
						"race join shadow " + call
					);
				}
			}
		}
	}

	for (int matches = 0; matches < 2; ++matches) {
		for (int goods : {-1, 0, 1}) {
			const bool expected = core::CanTakeStartGoods(matches != 0, goods);
			const std::string call = "bunch_take_goods(" +
				std::string(matches ? "true" : "false") + ", " +
				std::to_string(goods) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "bunch_take_ok", &actual, &error)) {
				Check((actual != 0.0) == expected, "take start goods shadow " + call);
			}
		}
	}

	for (int flags : {0, 3}) {
		for (int mask : {0, 5}) {
			for (int cirt : {0, 7, 64}) {
				for (int index : {0, 3}) {
					for (int current : {0, 2}) {
						for (int dolly : {0, 1, 2}) {
							const core::CirtGatherResult expected = core::ApplyCirtGather(
								flags,
								mask,
								cirt,
								index,
								current,
								dolly
							);
							const std::string call = "bunch_gather(" +
								std::to_string(flags) + ", " + std::to_string(mask) + ", " +
								std::to_string(cirt) + ", " + std::to_string(index) + ", " +
								std::to_string(current) + ", " + std::to_string(dolly) + ")";
							if (!Call(engine, call, &error)) {
								continue;
							}
							double actual_flags = 0;
							double actual_mask = 0;
							if (!Eval(engine, "bunch_gather_flags", &actual_flags, &error) ||
								!Eval(engine, "bunch_gather_mask", &actual_mask, &error)) {
								continue;
							}
							Check(
								actual_flags == expected.flags && actual_mask == expected.mask,
								"cirt gather shadow " + call
							);
						}
					}
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function bunch_race_wait(base, dominance) bunch_value = "
			"vangers.universe.bunch.race_wait_ticks(base, dominance) end; "
			"function bunch_farmer_spawn(net, current, kron) bunch_action = "
			"vangers.universe.bunch.plan_harvest_farmer_spawn("
			"net, current, kron) end",
			"bunch timer wrapper",
			&error
		),
		"define bunch timer wrapper",
		error
	);

	for (int base : {0, 300}) {
		for (int dominance : {-150, -50, 0, 50, 150}) {
			const int expected = core::RaceWaitTicks(base, dominance);
			const std::string call = "bunch_race_wait(" +
				std::to_string(base) + ", " + std::to_string(dominance) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "bunch_value", &actual, &error)) {
				Check(actual == expected, "race wait shadow " + call);
			}
		}
	}

	const char *spawn_names[] = {"network_skip", "kron_patrol", "world_fly_farmer"};
	for (int network = 0; network < 2; ++network) {
		for (int current = 0; current < 2; ++current) {
			for (int kron = 0; kron < 2; ++kron) {
				const core::HarvestFarmerSpawn expected =
					core::PlanHarvestFarmerSpawn(
						network != 0,
						current != 0,
						kron != 0
					);
				const std::string call = "bunch_farmer_spawn(" +
					std::string(network ? "true" : "false") + ", " +
					std::string(current ? "true" : "false") + ", " +
					std::string(kron ? "true" : "false") + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				const char *name = spawn_names[static_cast<int>(expected)];
				double actual = 0;
				if (Eval(
						engine,
						"(bunch_action == '" + std::string(name) + "' and 1 or 0)",
						&actual,
						&error
					)) {
					Check(actual == 1.0, "harvest farmer spawn shadow " + call);
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
