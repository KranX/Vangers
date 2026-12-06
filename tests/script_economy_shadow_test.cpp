#include "core/mech_trade.h"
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

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
