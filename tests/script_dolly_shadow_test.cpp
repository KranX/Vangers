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

std::string LuaArray(const std::vector<int> &values) {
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
	Check(host.Load("universe/dolly.lua", &error), "load dolly rules", error);
	Check(
		engine.LoadString(
			"function dolly_advance(x, y, sx, sy, w, h, index, counter) "
			"local r = vangers.universe.dolly.advance(x, y, sx, sy, w, h, index, "
			"counter) dolly_x = r.x dolly_y = r.y dolly_slot = r.tail_slot "
			"dolly_index = r.tail_index dolly_counter = r.tail_counter "
			"dolly_marked = r.tail_marked and 1 or 0 end; "
			"function dolly_cirt(tx, ty, x, y, index) "
			"dolly_value = vangers.universe.dolly.cirt_strength(tx, ty, x, y, "
			"index) end; "
			"function dolly_quant(status) "
			"dolly_mode = vangers.universe.dolly.decide_quant(status) end; "
			"function dolly_target(found, distance, radius) "
			"dolly_mode = vangers.universe.dolly.decide_target(found, distance, radius) end",
			"dolly wrappers",
			&error
		),
		"define dolly wrappers",
		error
	);

	for (int world_size : {8, 16}) {
		for (int x : {0, 3, 15}) {
			for (int y : {0, 5, 14}) {
				for (int sx : {-2, 0, 3}) {
					for (int sy : {-1, 0, 4}) {
						for (int tail_index : {0, 1, 9}) {
							for (int tail_counter : {0, 1, 19, 20}) {
								const core::DollyStep expected = core::AdvanceDolly(
									x,
									y,
									sx,
									sy,
									world_size,
									world_size,
									tail_index,
									tail_counter
								);
								const std::string call = "dolly_advance(" +
									std::to_string(x) + ", " + std::to_string(y) + ", " +
									std::to_string(sx) + ", " + std::to_string(sy) + ", " +
									std::to_string(world_size) + ", " +
									std::to_string(world_size) + ", " +
									std::to_string(tail_index) + ", " +
									std::to_string(tail_counter) + ")";
								if (!engine.LoadString(call, "dolly advance", &error)) {
									Check(false, "call " + call, error);
									continue;
								}
								double actual_x = 0;
								double actual_y = 0;
								double actual_slot = 0;
								double actual_index = 0;
								double actual_counter = 0;
								double actual_marked = 0;
								std::string eval_error;
								if (!Eval(engine, "dolly_x", &actual_x, &eval_error) ||
									!Eval(engine, "dolly_y", &actual_y, &eval_error) ||
									!Eval(engine, "dolly_slot", &actual_slot, &eval_error) ||
									!Eval(engine, "dolly_index", &actual_index, &eval_error) ||
									!Eval(engine, "dolly_counter", &actual_counter, &eval_error) ||
									!Eval(engine, "dolly_marked", &actual_marked, &eval_error)) {
									Check(false, "evaluate " + call, eval_error);
									continue;
								}
								Check(
									actual_x == expected.x && actual_y == expected.y &&
										actual_slot == expected.tail_slot &&
										actual_index == expected.tail_index &&
										actual_counter == expected.tail_counter &&
										(actual_marked != 0.0) == expected.tail_marked,
									"dolly advance shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	const std::vector<std::vector<int>> tails = {
		{},
		{0},
		{0, 100},
		{1000, 2000, 5000},
		{0, 99, 100, 255, 256, 511, 512, 700, 1024, 2048},
	};
	for (const std::vector<int> &tail_x : tails) {
		std::vector<int> tail_y(tail_x.size(), 0);
		for (int x : {0, 50, 100, 300, 1000, 4000}) {
			for (int y : {0, 50}) {
				for (int index : {0, 1, 3}) {
					const int expected = core::DollyCirtStrength(
						tail_x.data(),
						tail_y.data(),
						static_cast<int>(tail_x.size()),
						x,
						y,
						index
					);
					const std::string call = "dolly_cirt(" + LuaArray(tail_x) + ", " +
						LuaArray(tail_y) + ", " + std::to_string(x) + ", " +
						std::to_string(y) + ", " + std::to_string(index) + ")";
					if (!engine.LoadString(call, "dolly cirt", &error)) {
						Check(false, "call " + call, error);
						continue;
					}
					double actual = 0;
					if (!Eval(engine, "dolly_value", &actual, &error)) {
						continue;
					}
					Check(
						actual == static_cast<double>(expected),
						"dolly cirt shadow " + call,
						std::to_string(actual) + " != " + std::to_string(expected)
					);
				}
			}
		}
	}

	for (int status = -2; status <= 5; ++status) {
		const core::DollyQuantMode expected = core::DecideDollyQuant(status);
		const char *expected_name = "abort";
		if (expected == core::DollyQuantMode::Move) {
			expected_name = "move";
		} else if (expected == core::DollyQuantMode::Idle) {
			expected_name = "idle";
		}
		const std::string call = "dolly_quant(" + std::to_string(status) + ")";
		if (!engine.LoadString(call, "dolly quant", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(
				engine,
				"(dolly_mode == '" + std::string(expected_name) + "' and 1 or 0)",
				&actual,
				&error
			)) {
			continue;
		}
		Check(actual == 1.0, "dolly quant shadow " + call);
	}

	for (bool found : {false, true}) {
		for (int distance : {-1, 0, 1, 79, 80, 81, 159, 160, 400}) {
			for (int radius : {0, 1, 40, 80}) {
				const core::DollyTargetMode expected =
					core::DecideDollyTarget(found, distance, radius);
				const char *expected_name = "wander";
				if (expected == core::DollyTargetMode::Approach) {
					expected_name = "approach";
				} else if (expected == core::DollyTargetMode::Catch) {
					expected_name = "catch";
				}
				const std::string call = "dolly_target(" + std::string(found ? "true" : "false") +
					", " + std::to_string(distance) + ", " + std::to_string(radius) + ")";
				if (!engine.LoadString(call, "dolly target", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(
						engine,
						"(dolly_mode == '" + std::string(expected_name) + "' and 1 or 0)",
						&actual,
						&error
					)) {
					continue;
				}
				Check(actual == 1.0, "dolly target shadow " + call);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}