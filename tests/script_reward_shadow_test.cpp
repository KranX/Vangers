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
	return engine.LoadString(call, "reward shadow", error);
}

std::string LuaScores(const std::vector<int> &scores) {
	std::string text = "{";
	for (std::size_t i = 0; i < scores.size(); ++i) {
		if (i > 0) {
			text += ",";
		}
		text += std::to_string(scores[i]);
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
	Check(host.Load("rules/economy.lua", &error), "load economy rules", error);
	Check(
		engine.LoadString(
			"function reward_luck_win(l, t, f) reward_value = "
			"vangers.rules.economy.luck_win(l, t, f) end; "
			"function reward_luck_loss(l, a) reward_value = "
			"vangers.rules.economy.luck_loss(l, a) end; "
			"function reward_tabu(l, t, bad) reward_value = "
			"vangers.rules.economy.tabutask_luck(l, t, bad) end; "
			"function reward_goods(total, bonus) reward_value = "
			"vangers.rules.economy.goods_bonus(total, bonus) end; "
			"function reward_goods_ready(total, bonus) reward_value = "
			"vangers.rules.economy.goods_bonus_ready(total, bonus) and 1 or 0 end; "
			"function reward_place(scores, index, score) reward_value = "
			"vangers.rules.economy.harvest_place(scores, index, score) end",
			"reward wrappers",
			&error
		),
		"define reward wrappers",
		error
	);

	const int luck_values[] = {-10, 0, 1, 50, 99, 100, 150};
	const int totals[] = {0, 1, 5, 10};
	const int firsts[] = {0, 1, 5, 10};
	for (int luck : luck_values) {
		for (int total : totals) {
			for (int first : firsts) {
				const int expected = core::ApplyLuckWin(luck, total, first);
				const std::string call = "reward_luck_win(" + std::to_string(luck) + ", " +
										 std::to_string(total) + ", " +
										 std::to_string(first) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "reward_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"luck win " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}

		for (int amount : {0, 1, 5, 10, 200}) {
			const int expected = core::ApplyLuckPenalty(luck, amount);
			const std::string call = "reward_luck_loss(" + std::to_string(luck) + ", " +
									 std::to_string(amount) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "reward_value", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"luck loss " + call,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}

		for (int tabu_luck : {0, 1, 5, 10, 200}) {
			for (bool bad : {false, true}) {
				const int expected = core::ApplyTabutaskLuck(luck, tabu_luck, bad);
				const std::string call = "reward_tabu(" + std::to_string(luck) + ", " +
										 std::to_string(tabu_luck) + ", " +
										 (bad ? "true" : "false") + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "reward_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"tabutask luck " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	for (int total : {0, 1, 19, 20, 21, 39, 40, 100}) {
		for (int bonus : {0, 1, 2, 3}) {
			const int expected = core::NextGoodsBonus(total, bonus);
			const std::string call = "reward_goods(" + std::to_string(total) + ", " +
									 std::to_string(bonus) + ")";
			if (Call(engine, call, &error)) {
				double actual = 0;
				if (Eval(engine, "reward_value", &actual, &error)) {
					Check(
						actual == static_cast<double>(expected),
						"goods bonus " + call,
						std::to_string(actual) + " != " + std::to_string(expected)
					);
				}
			}

			const bool ready = core::GoodsBonusReady(total, bonus);
			const std::string ready_call = "reward_goods_ready(" + std::to_string(total) +
										   ", " + std::to_string(bonus) + ")";
			if (Call(engine, ready_call, &error)) {
				double actual = 0;
				if (Eval(engine, "reward_value", &actual, &error)) {
					Check(
						(actual != 0.0) == ready,
						"goods ready " + ready_call,
						std::to_string(actual) + " != " + (ready ? "1" : "0")
					);
				}
			}
		}
	}

	const std::vector<std::vector<int>> score_sets = {
		{5},
		{10, 5},
		{10, 10, 5},
		{0, 0, 0},
		{100, 50, 25, 10, 5},
	};
	const int player_scores[] = {0, 5, 10, 50, 100};
	for (const std::vector<int> &scores : score_sets) {
		const std::string table = LuaScores(scores);
		for (int index = 0; index < static_cast<int>(scores.size()); ++index) {
			for (int score : player_scores) {
				const int expected = core::HarvestPlace(
					scores.data(),
					static_cast<int>(scores.size()),
					index,
					score
				);
				const std::string call = "reward_place(" + table + ", " +
										 std::to_string(index) + ", " +
										 std::to_string(score) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "reward_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"harvest place " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
