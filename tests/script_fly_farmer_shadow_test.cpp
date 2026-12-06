#include "core/universe.h"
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
	Check(host.Load("universe/fly_farmer.lua", &error), "load fly farmer rules", error);
	Check(
		engine.LoadString(
			"function fly_advance(x, y, sx, sy, w, h, timer, corn) "
			"local r = vangers.universe.fly_farmer.advance(x, y, sx, sy, w, h, "
			"timer, corn) fly_x = r.x fly_y = r.y fly_timer = r.timer "
			"fly_corn_check = r.corn_check and 1 or 0 "
			"fly_remove_check = r.remove_check and 1 or 0 end; "
			"function fly_stack(current, roll) "
			"fly_stack_value = vangers.universe.fly_farmer.corn_stack(current, roll) "
			"end; "
			"function fly_receive(a, b, c, d, e, f, g, h) "
			"fly_receive_value = vangers.universe.fly_farmer.can_receive_corn("
			"a, b, c, d, e, f, g, h) and 1 or 0 end",
			"fly farmer wrappers",
			&error
		),
		"define fly farmer wrappers",
		error
	);

	for (int world_size : {8, 16}) {
		for (int x : {0, 3, 15}) {
			for (int y : {0, 5, 14}) {
				for (int sx : {-2, 0, 3}) {
					for (int sy : {-1, 0, 4}) {
						for (int timer : {199, 200, 5399, 5400, 5401}) {
							for (bool corn : {false, true}) {
								const core::FlyFarmerStep expected =
									core::AdvanceFlyFarmer(
										x,
										y,
										sx,
										sy,
										world_size,
										world_size,
										timer,
										corn
									);
								const std::string call = "fly_advance(" +
									std::to_string(x) + ", " + std::to_string(y) + ", " +
									std::to_string(sx) + ", " + std::to_string(sy) + ", " +
									std::to_string(world_size) + ", " +
									std::to_string(world_size) + ", " +
									std::to_string(timer) + ", " +
									(corn ? "true" : "false") + ")";
								if (!engine.LoadString(call, "fly advance", &error)) {
									Check(false, "call " + call, error);
									continue;
								}
								double actual_x = 0;
								double actual_y = 0;
								double actual_timer = 0;
								double actual_corn = 0;
								double actual_remove = 0;
								std::string eval_error;
								if (!Eval(engine, "fly_x", &actual_x, &eval_error) ||
									!Eval(engine, "fly_y", &actual_y, &eval_error) ||
									!Eval(engine, "fly_timer", &actual_timer, &eval_error) ||
									!Eval(engine, "fly_corn_check", &actual_corn, &eval_error) ||
									!Eval(engine, "fly_remove_check", &actual_remove, &eval_error)) {
									Check(false, "evaluate " + call, eval_error);
									continue;
								}
								Check(
									actual_x == expected.x && actual_y == expected.y &&
										actual_timer == expected.timer &&
										(actual_corn != 0.0) == expected.corn_check &&
										(actual_remove != 0.0) == expected.remove_check,
									"fly farmer advance shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	for (int current = 0; current <= 10; ++current) {
		for (int roll = 0; roll <= 4; ++roll) {
			const int expected = core::CornStackAmount(current, roll);
			const std::string call = "fly_stack(" + std::to_string(current) + ", " +
				std::to_string(roll) + ")";
			if (!engine.LoadString(call, "fly stack", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "fly_stack_value", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"corn stack shadow " + call
			);
		}
	}

	for (int mask = 0; mask < 256; ++mask) {
		const bool values[8] = {
			(mask & 1) != 0,
			(mask & 2) != 0,
			(mask & 4) != 0,
			(mask & 8) != 0,
			(mask & 16) != 0,
			(mask & 32) != 0,
			(mask & 64) != 0,
			(mask & 128) != 0,
		};
		const bool expected = core::FlyFarmerCanReceiveCorn(
			values[0],
			values[1],
			values[2],
			values[3],
			values[4],
			values[5],
			values[6],
			values[7]
		);
		const std::string call = "fly_receive(" +
			std::string(values[0] ? "true" : "false") + ", " +
			(values[1] ? "true" : "false") + ", " + (values[2] ? "true" : "false") +
			", " + (values[3] ? "true" : "false") + ", " +
			(values[4] ? "true" : "false") + ", " + (values[5] ? "true" : "false") +
			", " + (values[6] ? "true" : "false") + ", " +
			(values[7] ? "true" : "false") + ")";
		if (!engine.LoadString(call, "fly receive", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "fly_receive_value", &actual, &error)) {
			continue;
		}
		Check(
			(actual != 0.0) == expected,
			"fly farmer receive shadow " + call
		);
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
