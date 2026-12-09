#include "core/dialog_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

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

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("dialogs/condition.lua", &error), "load dialog conditions", error);
	Check(
		engine.LoadString(
			"function dialog_compare(op, a, b) "
			"dialog_result = vangers.dialogs.condition.compare(op, a, b) "
			"and 1 or 0 end "
			"function dialog_success(roll, luck) "
			"return vangers.dialogs.condition.success(roll, luck) and 1 or 0 end "
			"function dialog_fiasco(roll, luck) "
			"return vangers.dialogs.condition.fiasco(roll, luck) and 1 or 0 end",
			"dialog wrapper",
			&error
		),
		"define dialog wrapper",
		error
	);

	const char *operators[] = {"==", ">=", ">", "<=", "<", "===", ">=="};
	core::CompareOp expected_ops[] = {
		core::CompareOp::Equal,
		core::CompareOp::GreaterEqual,
		core::CompareOp::Greater,
		core::CompareOp::LessEqual,
		core::CompareOp::Less,
		core::CompareOp::Equal,
		core::CompareOp::GreaterEqual,
	};
	const int operator_count =
		static_cast<int>(sizeof(operators) / sizeof(operators[0]));
	for (int op_index = 0; op_index < operator_count; ++op_index) {
		core::CompareOp parsed;
		Check(
			core::ParseCompareOp(operators[op_index], &parsed),
			std::string("parse operator ") + operators[op_index]
		);
		Check(parsed == expected_ops[op_index], "parsed operator value");
		for (int a = -2; a <= 2; ++a) {
			for (int b = -2; b <= 2; ++b) {
				const bool expected = core::CompareInts(expected_ops[op_index], a, b);
				const std::string call = "dialog_compare('" +
					std::string(operators[op_index]) + "', " + std::to_string(a) +
					", " + std::to_string(b) + ")";
				if (!engine.LoadString(call, "dialog compare", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "dialog_result", &actual, &error)) {
					continue;
				}
				Check(
					(actual != 0.0) == expected,
					"dialog compare shadow " + call
				);
			}
		}
	}

	for (int roll = 0; roll <= 100; ++roll) {
		for (int luck : {-1, 0, 1, 17, 50, 60, 99, 100, 101}) {
			const bool expected = core::DialogSuccessValue(roll, luck);
			const std::string call = "dialog_success(" + std::to_string(roll) + ", " +
				std::to_string(luck) + ")";
			double actual = 0;
			if (!Eval(engine, call, &actual, &error)) {
				continue;
			}
			Check((actual != 0.0) == expected, "dialog success shadow " + call);
		}
	}

	for (int roll = 0; roll <= 60; ++roll) {
		for (int luck : {-1, 0, 1, 17, 50, 60, 99, 100, 101}) {
			const bool expected = core::DialogFiascoValue(roll, luck);
			const std::string call = "dialog_fiasco(" + std::to_string(roll) + ", " +
				std::to_string(luck) + ")";
			double actual = 0;
			if (!Eval(engine, call, &actual, &error)) {
				continue;
			}
			Check((actual != 0.0) == expected, "dialog fiasco shadow " + call);
		}
	}

	core::CompareOp ignored;
	Check(!core::ParseCompareOp("=", &ignored), "reject single equals");
	Check(!core::ParseCompareOp("=>", &ignored), "reject reversed arrow");
	Check(!core::ParseCompareOp("", &ignored), "reject empty operator");
	Check(!core::ParseCompareOp("!=", &ignored), "reject not-equal");

	const char *invalid[] = {"=", "=>", "", "!="};
	for (const char *op : invalid) {
		const std::string call = "(pcall(vangers.dialogs.condition.compare, '" +
			std::string(op) + "', 1, 2) and 1 or 0)";
		double actual = 0;
		Check(
			Eval(engine, call, &actual, &error),
			"evaluate invalid operator " + std::string(op)
		);
		Check(actual == 0.0, "invalid operator rejects " + std::string(op));
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
