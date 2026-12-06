#include "core/armor_rules.h"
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

bool Call(vangers::script::ScriptEngine &engine, const std::string &call, std::string *error) {
	return engine.LoadString(call, "armor shadow", error);
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/armor.lua", &error), "load armor rules", error);
	Check(
		engine.LoadString(
			"function armor_threshold(m) armor_value = "
			"vangers.rules.armor.alarm_threshold(m) end; "
			"function armor_low(a, m) armor_value = "
			"vangers.rules.armor.is_low(a, m) and 1 or 0 end; "
			"function armor_repair(a, m, s) armor_value = "
			"vangers.rules.armor.repair(a, m, s) end; "
			"function armor_gluek(a, m) armor_value = "
			"vangers.rules.armor.repair_gluek(a, m) end",
			"armor wrappers",
			&error
		),
		"define armor wrappers",
		error
	);

	const int maximums[] = {0, 1, 3, 100, 1 << 20};
	const int armors[] = {-5, 0, 1, 50, 100, 1 << 19, 1 << 20};
	const int steps[] = {-10, 0, 1, 100, 1 << 16, 10 << 16};

	for (int maximum : maximums) {
		const int expected = core::ArmorAlarmThreshold(maximum);
		const std::string call = "armor_threshold(" + std::to_string(maximum) + ")";
		if (Call(engine, call, &error)) {
			double actual = 0;
			if (Eval(engine, "armor_value", &actual, &error)) {
				Check(
					actual == static_cast<double>(expected),
					"alarm threshold " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	for (int armor : armors) {
		for (int maximum : maximums) {
			const bool expected = core::IsLowArmor(armor, maximum);
			const std::string call = "armor_low(" + std::to_string(armor) + ", " +
									 std::to_string(maximum) + ")";
			if (Call(engine, call, &error)) {
				double actual = 0;
				if (Eval(engine, "armor_value", &actual, &error)) {
					Check(
						(actual != 0.0) == expected,
						"low armor " + call,
						std::to_string(actual) + " != " + (expected ? "1" : "0")
					);
				}
			}

			for (int step : steps) {
				const int expected_repair = core::RepairArmor(armor, maximum, step);
				const std::string repair_call = "armor_repair(" + std::to_string(armor) + ", " +
												std::to_string(maximum) + ", " +
												std::to_string(step) + ")";
				if (!Call(engine, repair_call, &error)) {
					continue;
				}
				double actual_repair = 0;
				if (!Eval(engine, "armor_value", &actual_repair, &error)) {
					continue;
				}
				Check(
					actual_repair == static_cast<double>(expected_repair),
					"repair " + repair_call,
					std::to_string(actual_repair) + " != " + std::to_string(expected_repair)
				);
			}

			const int expected_gluek = core::RepairGluekArmor(armor, maximum);
			const std::string gluek_call =
				"armor_gluek(" + std::to_string(armor) + ", " + std::to_string(maximum) + ")";
			if (!Call(engine, gluek_call, &error)) {
				continue;
			}
			double actual_gluek = 0;
			if (!Eval(engine, "armor_value", &actual_gluek, &error)) {
				continue;
			}
			Check(
				actual_gluek == static_cast<double>(expected_gluek),
				"gluek " + gluek_call,
				std::to_string(actual_gluek) + " != " + std::to_string(expected_gluek)
			);
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
