#include "core/sensor_rules.h"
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
	return engine.LoadString(call, "sensor shadow", error);
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/devices.lua", &error), "load device rules", error);
	Check(
		engine.LoadString(
			"function devices_trap(distance, radius) devices_flag = "
			"vangers.rules.devices.trap_triggers(distance, radius) and 1 or 0 end; "
			"function devices_impulse(distance, radius, base) devices_value = "
			"vangers.rules.devices.trap_impulse(distance, radius, base) end",
			"sensor wrappers",
			&error
		),
		"define sensor wrappers",
		error
	);

	const int distances[] = {-5, 0, 1, 2, 49, 50, 99, 100, 101, 199, 200};
	const int radii[] = {0, 1, 2, 50, 100, 200};
	for (int distance : distances) {
		for (int radius : radii) {
			const bool expected = core::TrapTriggers(distance, radius);
			const std::string call = "devices_trap(" + std::to_string(distance) + ", " +
									 std::to_string(radius) + ")";
			if (Call(engine, call, &error)) {
				double actual = 0;
				if (Eval(engine, "devices_flag", &actual, &error)) {
					Check(
						(actual != 0.0) == expected,
						"trap triggers " + call,
						std::to_string(actual) + " != " + (expected ? "1" : "0")
					);
				}
			}

			for (int base : {0, 1, 50, 1000}) {
				const int expected_impulse = core::TrapImpulse(distance, radius, base);
				const std::string impulse_call = "devices_impulse(" +
												 std::to_string(distance) + ", " +
												 std::to_string(radius) + ", " +
												 std::to_string(base) + ")";
				if (!Call(engine, impulse_call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "devices_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected_impulse),
					"trap impulse " + impulse_call,
					std::to_string(actual) + " != " + std::to_string(expected_impulse)
				);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
