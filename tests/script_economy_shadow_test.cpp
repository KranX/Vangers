#include "core/mech_trade.h"
#include "core/reward_rules.h"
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

bool Evaluate(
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

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!Evaluate(engine, expression, &value, &error)) {
		return false;
	}
	return value == expected;
}

std::string Integer(int value) {
	return std::to_string(value);
}

std::string Boolean(bool value) {
	return value ? "true" : "false";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/economy.lua", &error), "load economy rules", error);

	const int base_pairs[][2] = {
		{1000, 400},
		{82251, 9139},
		{1, 1},
		{0, 0},
		{123457, 54321},
	};
	const int cirt_maxes[] = {0, 1, 7, 12};
	const int dominance_values[] = {-150, -100, -1, 0, 1, 50, 100, 150};

	for (const auto &base : base_pairs) {
		for (int cirt_max : cirt_maxes) {
			for (int q_index = 0; q_index < 3; ++q_index) {
				const int cirt_q = cirt_max == 0 ? 0 : (cirt_max * q_index) / 2;
				for (int dominance : dominance_values) {
					for (int cycle = 0; cycle < 2; ++cycle) {
						for (int integer_dt = 0; integer_dt < 2; ++integer_dt) {
							const bool apply_cycle = cycle != 0;
							const bool use_integer_dt = integer_dt != 0;
							const core::MechTradePrice expected = core::AdjustMechTradePrice(
								base[0],
								base[1],
								cirt_q,
								cirt_max,
								dominance,
								apply_cycle,
								use_integer_dt
							);

							const std::string args =
								std::to_string(base[0]) + ", " + std::to_string(base[1]) + ", " +
								std::to_string(cirt_q) + ", " + std::to_string(cirt_max) + ", " +
								std::to_string(dominance) + ", " +
								(apply_cycle ? "true" : "false") + ", " +
								(use_integer_dt ? "true" : "false");
							const std::string chunk =
								"economy_result = vangers.rules.economy.mech_trade_price(" +
								args + ")";

							if (!engine.LoadString(chunk, "economy shadow", &error)) {
								Check(false, "call economy rule", error);
								continue;
							}

							double buy = 0;
							double sell = 0;
							if (!Evaluate(engine, "economy_result.buy", &buy, &error) ||
								!Evaluate(engine, "economy_result.sell", &sell, &error)) {
								continue;
							}

							const std::string case_name = "mech price " + args;
							Check(
								buy == static_cast<double>(expected.buy),
								case_name + " buy",
								std::to_string(buy) + " != " + std::to_string(expected.buy)
							);
							Check(
								sell == static_cast<double>(expected.sell),
								case_name + " sell",
								std::to_string(sell) + " != " + std::to_string(expected.sell)
							);
						}
					}
				}
			}
		}
	}

	// cirt_max <= 0 must skip the bracket rather than divide by zero.
	const core::MechTradePrice no_cycle =
		core::AdjustMechTradePrice(1000, 400, 0, 0, 0, true);
	double buy = 0;
	double sell = 0;
	Check(
		engine.LoadString(
			"economy_result = vangers.rules.economy.mech_trade_price(1000, 400, 0, 0, 0, true)",
			"economy zero cycle",
			&error
		),
		"zero cycle rule",
		error
	);
	Check(Evaluate(engine, "economy_result.buy", &buy, &error), "zero cycle buy eval", error);
	Check(Evaluate(engine, "economy_result.sell", &sell, &error), "zero cycle sell eval", error);
	Check(buy == static_cast<double>(no_cycle.buy), "zero cycle buy");
	Check(sell == static_cast<double>(no_cycle.sell), "zero cycle sell");

	double number = 0;
	Check(
		Evaluate(engine, "vangers.rules.economy.ranger_max", &number, &error) &&
			number == static_cast<double>(core::kRangerMax),
		"ranger threshold constant"
	);
	Check(
		Evaluate(
			engine,
			"vangers.rules.economy.shape.bunch_slave",
			&number,
			&error
		) &&
			number == static_cast<double>(core::VangerShapeBunchSlave),
		"bunch slave shape constant"
	);

	const int shapes[] = {-1, 0, 1, 2, 4, 5, 7, 8};
	for (int rating = -20; rating <= 40; rating += 5) {
		for (int delta = -5; delta <= 20; delta += 5) {
			for (int raffa = 0; raffa < 2; ++raffa) {
				for (int shape : shapes) {
					const core::RatingResult expected = core::AdvanceRating(
						rating,
						delta,
						raffa != 0,
						shape
					);
					const std::string call =
						"vangers.rules.economy.advance_rating(" +
						std::to_string(rating) + ", " + std::to_string(delta) + ", " +
						(raffa != 0 ? "true" : "false") + ", " +
						std::to_string(shape) + ")";
					double actual_rating = 0;
					double actual_shape = 0;
					if (!Evaluate(
							engine,
							"select(1, " + call + ")",
							&actual_rating,
							&error
						) ||
						!Evaluate(
							engine,
							"select(2, " + call + ")",
							&actual_shape,
							&error
						)) {
						continue;
					}
					const std::string case_name = "rating " + call;
					Check(
						actual_rating == static_cast<double>(expected.rating),
						case_name + " value",
						std::to_string(actual_rating) + " != " +
							std::to_string(expected.rating)
					);
					Check(
						actual_shape == static_cast<double>(expected.shape),
						case_name + " shape",
						std::to_string(actual_shape) + " != " +
							std::to_string(expected.shape)
					);
				}
			}
		}
	}

	// Home arrival rewards and ranger outcomes.
	const bool bools[] = {false, true};
	for (int shape : shapes) {
		for (bool has_goods : bools) {
			Check(
				NumberIs(
					engine,
					"vangers.rules.economy.home_arrival_bonus(" + Integer(shape) +
						", " + Boolean(has_goods) + ")",
					core::HomeArrivalBonus(shape, has_goods)
				),
				"home arrival bonus shadow " + Integer(shape) + "/" +
					Boolean(has_goods)
			);
			for (bool roll_true : bools) {
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.home_arrival_updates_list(" +
							Integer(shape) + ", " + Boolean(roll_true) + ") and 1 or 0",
						core::HomeArrivalUpdatesList(shape, roll_true) ? 1 : 0
					),
					"home arrival list shadow " + Integer(shape) + "/" +
						Boolean(roll_true)
				);
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.home_arrival_sells(" +
							Integer(shape) + ", " + Boolean(roll_true) + ") and 1 or 0",
						core::HomeArrivalSellsItem(shape, roll_true) ? 1 : 0
					),
					"home arrival sell shadow " + Integer(shape) + "/" +
						Boolean(roll_true)
				);
			}
		}
	}

	for (bool first_zero : bools) {
		for (bool second_zero : bools) {
			Check(
				NumberIs(
					engine,
					"vangers.rules.economy.ranger_home_outcome(" +
						Boolean(first_zero) + ", " + Boolean(second_zero) + ")",
					static_cast<int>(core::RangerHomeOutcomeForRolls(
						first_zero,
						second_zero
					))
				),
				"ranger home outcome shadow " + Boolean(first_zero) + "/" +
					Boolean(second_zero)
			);
		}
	}

	for (int dominance = -10; dominance <= 120; dominance += 5) {
		Check(
			NumberIs(
				engine,
				"vangers.rules.economy.visit_dominance(" + Integer(dominance) + ")",
				core::VisitDominance(dominance)
			),
			"visit dominance shadow " + Integer(dominance)
		);
	}

	Check(
		engine.LoadString(
			"function economy_game_reward(kind, result) "
			"local r = vangers.rules.economy.game_reward(kind, result) "
			"economy_rating = r.rating economy_credits = r.credits end",
			"game reward wrapper",
			&error
		),
		"define game reward wrapper",
		error
	);
	for (int kind = -1; kind <= 5; ++kind) {
		for (int result = -1; result <= 8; ++result) {
			const core::GameReward expected = core::GameResultReward(kind, result);
			const std::string call = "economy_game_reward(" + Integer(kind) + ", " +
				Integer(result) + ")";
			if (!engine.LoadString(call, "game reward", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual_rating = 0;
			double actual_credits = 0;
			std::string eval_error;
			if (!engine.EvaluateNumber("economy_rating", &actual_rating, &eval_error) ||
				!engine.EvaluateNumber("economy_credits", &actual_credits, &eval_error)) {
				Check(false, "evaluate " + call, eval_error);
				continue;
			}
			Check(
				actual_rating == expected.rating && actual_credits == expected.credits,
				"game reward shadow " + call,
				std::to_string(actual_rating) + "/" + std::to_string(actual_credits) +
					" != " + std::to_string(expected.rating) + "/" +
					std::to_string(expected.credits)
			);
		}
	}

	Check(
		engine.LoadString(
			"function econ_home(shape) local p = "
			"vangers.rules.economy.plan_home_arrival(shape) "
			"econ_home_finish = p.finish_cult_game and 1 or 0 "
			"econ_home_rating = p.rating_bonus and 1 or 0 "
			"econ_home_list = p.list_update "
			"econ_home_free = p.free_items and 1 or 0 "
			"econ_home_move = p.sell_move_roll and 1 or 0 "
			"econ_home_treasure = p.sell_treasure_roll and 1 or 0 "
			"econ_home_arrest = p.arrest and 1 or 0 "
			"econ_home_ranger = p.ranger_outcome and 1 or 0 end; "
			"function econ_sneak(sneak, lost, current, previous) "
			"local p = vangers.rules.economy.apply_sneak_loss("
			"sneak, lost, current, previous) "
			"econ_sneak_value = p.sneak econ_lost_value = p.lost end",
			"economy home wrapper",
			&error
		),
		"define economy home wrapper",
		error
	);

	const auto list_name = [](core::HomeListUpdate update) {
		switch (update) {
		case core::HomeListUpdate::Never:
			return "never";
		case core::HomeListUpdate::Always:
			return "always";
		case core::HomeListUpdate::RollTwo:
			return "roll_two";
		}
		return "?";
	};
	for (int shape = 0; shape <= 10; ++shape) {
		const core::HomeArrivalPlan expected = core::PlanHomeArrival(shape);
		const std::string call = "econ_home(" + std::to_string(shape) + ")";
		if (!engine.LoadString(call, "econ home", &error)) {
			continue;
		}
		double finish = 0;
		double rating = 0;
		double free_items = 0;
		double move = 0;
		double treasure = 0;
		double arrest = 0;
		double ranger = 0;
		double list_ok = 0;
		if (!Evaluate(engine, "econ_home_finish", &finish, &error) ||
			!Evaluate(engine, "econ_home_rating", &rating, &error) ||
			!Evaluate(engine, "econ_home_free", &free_items, &error) ||
			!Evaluate(engine, "econ_home_move", &move, &error) ||
			!Evaluate(engine, "econ_home_treasure", &treasure, &error) ||
			!Evaluate(engine, "econ_home_arrest", &arrest, &error) ||
			!Evaluate(engine, "econ_home_ranger", &ranger, &error) ||
			!Evaluate(
				engine,
				"(econ_home_list == '" + std::string(list_name(expected.list_update)) +
					"' and 1 or 0)",
				&list_ok,
				&error
			)) {
			continue;
		}
		Check(
			(finish != 0.0) == expected.finish_cult_game &&
				(rating != 0.0) == expected.rating_bonus &&
				(free_items != 0.0) == expected.free_items &&
				(move != 0.0) == expected.sell_move_roll &&
				(treasure != 0.0) == expected.sell_treasure_roll &&
				(arrest != 0.0) == expected.arrest &&
				(ranger != 0.0) == expected.ranger_outcome && list_ok == 1.0,
			"home arrival plan shadow " + call
		);
	}

	for (int sneak : {0, 5}) {
		for (int lost : {0, 7}) {
			for (int current : {-1, 0, 3}) {
				for (int previous : {-1, 0, 3}) {
					const core::SneakLoss expected =
						core::ApplySneakLoss(sneak, lost, current, previous);
					const std::string call = "econ_sneak(" + std::to_string(sneak) +
						", " + std::to_string(lost) + ", " + std::to_string(current) +
						", " + std::to_string(previous) + ")";
					if (!engine.LoadString(call, "econ sneak", &error)) {
						continue;
					}
					double actual_sneak = 0;
					double actual_lost = 0;
					if (!Evaluate(engine, "econ_sneak_value", &actual_sneak, &error) ||
						!Evaluate(engine, "econ_lost_value", &actual_lost, &error)) {
						continue;
					}
					Check(
						actual_sneak == expected.sneak && actual_lost == expected.lost,
						"sneak loss shadow " + call
					);
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function econ_mech_sale(candidates) econ_value = "
			"vangers.rules.economy.select_status_mech_for_sale(candidates) end; "
			"function econ_departure(locked, world, bunch, ranger, color) "
			"local p = vangers.rules.economy.plan_escave_departure("
			"locked, world, bunch, ranger, color) "
			"econ_flag = p.can_leave and 1 or 0 "
			"econ_sell = p.sell_mech and 1 or 0 econ_color = p.color end",
			"economy departure wrapper",
			&error
		),
		"define economy departure wrapper",
		error
	);

	struct SaleCandidate {
		bool constructor;
		int price;
		bool matches;
	};
	const std::vector<std::vector<SaleCandidate>> sale_cases = {
		{},
		{{false, 10, true}},
		{{false, 10, true}, {false, 20, true}},
		{{true, 100, true}, {false, 10, true}, {false, 20, false}},
		{{false, 50, false}, {false, 20, true}, {false, 70, false}},
		{{true, 100, true}, {true, 200, false}},
		{{false, 10, false}, {false, 20, false}},
	};
	for (const auto &candidates : sale_cases) {
		std::string table = "{";
		for (std::size_t i = 0; i < candidates.size(); ++i) {
			if (i != 0) {
				table += ",";
			}
			table += "{constructor=" +
				std::string(candidates[i].constructor ? "true" : "false") +
				",price=" + std::to_string(candidates[i].price) + ",matches=" +
				std::string(candidates[i].matches ? "true" : "false") + "}";
		}
		table += "}";
		const int expected = core::SelectStatusMechForSale(
			static_cast<int>(candidates.size()),
			[&](int i) { return candidates[i].constructor; },
			[&](int i) { return candidates[i].price; },
			[&](int i) { return candidates[i].matches; }
		);
		const std::string call = "econ_mech_sale(" + table + ")";
		if (!engine.LoadString(call, "econ mech sale", &error)) {
			continue;
		}
		double actual = 0;
		if (Evaluate(engine, "econ_value", &actual, &error)) {
			Check(actual == expected, "mech sale selection shadow " + call);
		}
	}

	for (int locked = 0; locked < 2; ++locked) {
		for (int world = 0; world < 2; ++world) {
			for (int bunch = 0; bunch < 2; ++bunch) {
				for (int ranger = 0; ranger < 2; ++ranger) {
					for (int color : {-1, 0, 5}) {
						const core::EscaveDeparturePlan expected =
							core::PlanEscaveDeparture(
								locked != 0,
								world != 0,
								bunch != 0,
								ranger != 0,
								color
							);
						const std::string call = "econ_departure(" +
							std::string(locked ? "true" : "false") + ", " +
							std::string(world ? "true" : "false") + ", " +
							std::string(bunch ? "true" : "false") + ", " +
							std::string(ranger ? "true" : "false") + ", " +
							std::to_string(color) + ")";
						if (!engine.LoadString(call, "econ departure", &error)) {
							continue;
						}
						double can_leave = 0;
						double sell = 0;
						double actual_color = 0;
						if (!Evaluate(engine, "econ_flag", &can_leave, &error) ||
							!Evaluate(engine, "econ_sell", &sell, &error) ||
							!Evaluate(engine, "econ_color", &actual_color, &error)) {
							continue;
						}
						Check(
							(can_leave != 0.0) == expected.can_leave &&
								(sell != 0.0) == expected.sell_mech &&
								actual_color == expected.color,
							"escave departure shadow " + call
						);
					}
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
