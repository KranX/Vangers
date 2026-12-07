#include "core/clock_rules.h"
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

bool CompareStep(
	vangers::script::ScriptEngine &engine,
	const vangers::core::ClockState &before,
	const vangers::core::ClockStep &expected,
	std::string *error
) {
	const std::string call = "clock_tick(" + std::to_string(before.counter) + ", " +
		std::to_string(before.sec) + ", " + std::to_string(before.min) + ", " +
		std::to_string(before.hour) + ", " + std::to_string(before.day) + ")";
	if (!engine.LoadString(call, "clock tick", error)) {
		Check(false, "call " + call, *error);
		return false;
	}

	const char *fields[] = {
		"clock_counter",
		"clock_sec",
		"clock_min",
		"clock_hour",
		"clock_day",
		"clock_cirt",
		"clock_minute",
		"clock_dominance",
		"clock_resources",
		"clock_mech",
		"clock_mech_hour",
		"clock_day_change",
		"clock_restore",
	};
	const double expected_values[] = {
		static_cast<double>(expected.state.counter),
		static_cast<double>(expected.state.sec),
		static_cast<double>(expected.state.min),
		static_cast<double>(expected.state.hour),
		static_cast<double>(expected.state.day),
		expected.events.cirt_tick ? 1.0 : 0.0,
		expected.events.minute ? 1.0 : 0.0,
		expected.events.dominance_decay ? 1.0 : 0.0,
		expected.events.update_resources ? 1.0 : 0.0,
		expected.events.mech_change ? 1.0 : 0.0,
		static_cast<double>(expected.events.mech_change_hour),
		expected.events.day_change ? 1.0 : 0.0,
		expected.events.restore_tabutasks ? 1.0 : 0.0,
	};
	for (int i = 0; i < 13; ++i) {
		double actual = 0;
		if (!Eval(engine, fields[i], &actual, error)) {
			return false;
		}
		if (actual != expected_values[i]) {
			Check(
				false,
				"clock field " + std::string(fields[i]) + " " + call,
				std::to_string(actual) + " != " + std::to_string(expected_values[i])
			);
			return false;
		}
	}
	return true;
}

bool RunSequence(
	vangers::script::ScriptEngine &engine,
	vangers::core::ClockState state,
	int ticks,
	std::string *error
) {
	for (int i = 0; i < ticks; ++i) {
		const vangers::core::ClockStep expected = vangers::core::AdvanceClock(state);
		if (!CompareStep(engine, state, expected, error)) {
			return false;
		}
		state = expected.state;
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
	Check(host.Load("rules/clock.lua", &error), "load clock rules", error);
	Check(
		engine.LoadString(
			"function clock_tick(counter, sec, min, hour, day) "
			"local r = vangers.rules.clock.advance(counter, sec, min, hour, day) "
			"clock_counter = r.counter clock_sec = r.sec clock_min = r.min "
			"clock_hour = r.hour clock_day = r.day "
			"clock_cirt = r.cirt_tick and 1 or 0 "
			"clock_minute = r.minute and 1 or 0 "
			"clock_dominance = r.dominance_decay and 1 or 0 "
			"clock_resources = r.update_resources and 1 or 0 "
			"clock_mech = r.mech_change and 1 or 0 "
			"clock_mech_hour = r.mech_change_hour "
			"clock_day_change = r.day_change and 1 or 0 "
			"clock_restore = r.restore_tabutasks and 1 or 0 end",
			"clock wrapper",
			&error
		),
		"define clock wrapper",
		error
	);

	Check(
		RunSequence(engine, core::ClockState{0, 0, 0, 0, 0}, 200, &error),
		"clock from zero"
	);
	Check(
		RunSequence(engine, core::ClockState{0, 59, 59, 22, 3}, 5, &error),
		"clock hour 22 boundary"
	);
	Check(
		RunSequence(engine, core::ClockState{0, 59, 59, 23, 3}, 5, &error),
		"clock day boundary"
	);
	Check(
		RunSequence(engine, core::ClockState{0, 59, 59, 23, 999}, 5, &error),
		"clock day wrap"
	);
	Check(
		RunSequence(engine, core::ClockState{0, 58, 59, 1, 0}, 5, &error),
		"clock odd hour"
	);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
