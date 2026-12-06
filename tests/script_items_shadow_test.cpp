#include "core/item_rules.h"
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
	return engine.LoadString(call, "items shadow", error);
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/items.lua", &error), "load item rules", error);
	Check(
		engine.LoadString(
			"function items_tick(t) local time, expired = "
			"vangers.rules.items.tick_timer(t); items_time = time; "
			"items_expired = expired and 1 or 0 end; "
			"function items_halve(original) items_value = "
			"vangers.rules.items.halve_scale(original) end",
			"item wrappers",
			&error
		),
		"define item wrappers",
		error
	);

	const int times[] = {-5, 0, 1, 2, 3, 100, 1000};
	for (int time : times) {
		int expected_time = time;
		const bool expected_expired = core::TickItemTimer(expected_time);
		const std::string call = "items_tick(" + std::to_string(time) + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual_time = 0;
		double actual_expired = 0;
		if (!Eval(engine, "items_time", &actual_time, &error) ||
			!Eval(engine, "items_expired", &actual_expired, &error)) {
			continue;
		}
		Check(
			actual_time == static_cast<double>(expected_time),
			"tick timer " + call,
			std::to_string(actual_time) + " != " + std::to_string(expected_time)
		);
		Check(
			(actual_expired != 0.0) == expected_expired,
			"tick expired " + call,
			std::to_string(actual_expired) + " != " + (expected_expired ? "1" : "0")
		);
	}

	for (int original : {0, 1, 2, 3, 4, 100, 65536}) {
		const int expected = core::HalveScale(original);
		const std::string call = "items_halve(" + std::to_string(original) + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "items_value", &actual, &error)) {
			continue;
		}
		Check(
			actual == static_cast<double>(expected),
			"halve scale " + call,
			std::to_string(actual) + " != " + std::to_string(expected)
		);
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
