#include "core/bunch_rules.h"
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
			"or -1 end",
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
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
