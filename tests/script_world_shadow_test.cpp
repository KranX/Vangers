#include "core/universe.h"
#include "core/world_item_rules.h"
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
	Check(host.Load("universe/world.lua", &error), "load world rules", error);
	Check(
		engine.LoadString(
			"function world_hop(linkage, index) "
			"world_hop_value = vangers.universe.world.route_hop(linkage, index) end; "
			"function world_cirt(harvest, dolly_world, caught, killers, roll) "
			"world_cirt_value = vangers.universe.world.cirt_chase(harvest, "
			"dolly_world, caught, killers, roll) end "
			"function world_wait(wait, roll5, roll3) world_wait_value = "
			"vangers.universe.world.passenger_wait(wait, roll5, roll3) end; "
			"function world_mech(mech_type, counter, half) world_mech_ok = "
			"vangers.universe.world.mech_usable_for_quest(mech_type, counter, half) "
			"and 1 or 0 end; "
			"function world_boorawchick(world_index, param, in_wait) "
			"world_boorawchick_ok = vangers.universe.world.should_release_boorawchick("
			"world_index, param, in_wait) and 1 or 0 end",
			"world wrappers",
			&error
		),
		"define world wrappers",
		error
	);

	const unsigned int linkages[] = {0u, 0xFu, 0x12345678u, 0xFFFFFFFFu, 0x89ABCDEFu};
	for (unsigned int linkage : linkages) {
		for (int index = -1; index <= 9; ++index) {
			const int expected = core::WorldRouteHop(linkage, index);
			const std::string call = "world_hop(" + std::to_string(linkage) + ", " +
				std::to_string(index) + ")";
			if (!engine.LoadString(call, "world hop", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "world_hop_value", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"world route hop shadow " + call
			);
		}
	}

	for (bool harvest : {false, true}) {
		for (int dolly_world : {-1, 0, 3, 4}) {
			for (bool caught : {false, true}) {
				for (int killers = 0; killers <= 3; ++killers) {
					for (bool roll_zero : {false, true}) {
						const core::CirtChaseOutcome expected = core::DecideCirtChase(
							harvest,
							dolly_world,
							caught,
							killers,
							roll_zero
						);
						const char *expected_name = "blocked";
						if (expected == core::CirtChaseOutcome::Chase) {
							expected_name = "chase";
						} else if (expected == core::CirtChaseOutcome::Capture) {
							expected_name = "capture";
						} else if (expected == core::CirtChaseOutcome::Retreat) {
							expected_name = "retreat";
						}
						const std::string call = "world_cirt(" +
							std::string(harvest ? "true" : "false") + ", " +
							std::to_string(dolly_world) + ", " +
							(caught ? "true" : "false") + ", " +
							std::to_string(killers) + ", " +
							(roll_zero ? "true" : "false") + ")";
						if (!engine.LoadString(call, "world cirt", &error)) {
							Check(false, "call " + call, error);
							continue;
						}
						double actual = 0;
						if (!Eval(
								engine,
								"(world_cirt_value == '" + std::string(expected_name) +
									"' and 1 or 0)",
								&actual,
								&error
							)) {
							continue;
						}
						Check(actual == 1.0, "cirt chase shadow " + call);
					}
				}
			}
		}
	}

	for (int wait = -2; wait <= 8; ++wait) {
		for (bool roll5 : {false, true}) {
			for (bool roll3 : {false, true}) {
				const int expected = core::AdvancePassengerWait(
					wait,
					[&](int sides) {
						if (sides == 5) {
							return roll5 ? 0 : 1;
						}
						return roll3 ? 0 : 1;
					}
				);
				const std::string call = "world_wait(" + std::to_string(wait) + ", " +
					(roll5 ? "true" : "false") + ", " + (roll3 ? "true" : "false") + ")";
				if (!engine.LoadString(call, "world wait", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "world_wait_value", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"passenger wait shadow " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	for (int mech_type = -2; mech_type <= 10; ++mech_type) {
		for (int counter = -2; counter <= 5; ++counter) {
			for (int half : {0, 2, 5}) {
				const bool expected = core::MechUsableForQuest(mech_type, counter, half);
				const std::string call = "world_mech(" + std::to_string(mech_type) + ", " +
					std::to_string(counter) + ", " + std::to_string(half) + ")";
				if (!engine.LoadString(call, "world mech", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "world_mech_ok", &actual, &error)) {
					continue;
				}
				Check((actual != 0.0) == expected, "mech usable shadow " + call);
			}
		}
	}

	for (int world_index = -1; world_index <= 3; ++world_index) {
		for (int param : {-1, 0, 1, 2, 3}) {
			for (int in_wait : {0, 2}) {
				const bool expected =
					core::ShouldReleaseBoorawchick(world_index, param, in_wait);
				const std::string call = "world_boorawchick(" +
					std::to_string(world_index) + ", " + std::to_string(param) + ", " +
					std::to_string(in_wait) + ")";
				if (!engine.LoadString(call, "world boorawchick", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "world_boorawchick_ok", &actual, &error)) {
					continue;
				}
				Check((actual != 0.0) == expected, "boorawchick shadow " + call);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
