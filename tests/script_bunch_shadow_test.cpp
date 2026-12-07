#include "core/bunch_rules.h"
#include "core/universe.h"
#include "script/script_engine.h"
#include "script/script_host.h"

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
			"for i = 1, 6 do bunch_q[i] = q[i] or 0 end end",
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

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
