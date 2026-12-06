#include "core/device_rules.h"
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
	return engine.LoadString(call, "devices shadow", error);
}

std::string BoolArg(int value) {
	return value ? "true" : "false";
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
			"local function encode(r) if r == 'add' then return 2 end "
			"if r == 'in' then return 1 end return 0 end; "
			"function devices_pre(a, b, c, d, e, f, g) "
			"devices_result = encode(vangers.rules.devices.check_preconditions({ "
			"is_protractor = a, threall_destroy = b, "
			"is_seed_device = c, seed_stack_available = d, "
			"armor = e, energy = f, drop_energy = g })) end; "
			"function devices_full(a, b, c, d, e, f, g, h, i, j, k) "
			"devices_result = encode(vangers.rules.devices.check_install({ "
			"is_protractor = a, threall_destroy = b, "
			"is_seed_device = c, seed_stack_available = d, "
			"armor = e, energy = f, drop_energy = g, "
			"active = h, ai_stuff_resolved = i, "
			"utility_device = j, pickup_allowed = k })) end",
			"device wrappers",
			&error
		),
		"define device wrappers",
		error
	);

	for (int protractor = 0; protractor < 2; ++protractor) {
		for (int threall = 0; threall < 2; ++threall) {
			for (int seed = 0; seed < 2; ++seed) {
				for (int stack = 0; stack < 2; ++stack) {
					for (int armor = 0; armor < 2; ++armor) {
						for (int energy = 0; energy < 2; ++energy) {
							for (int drop = 0; drop < 2; ++drop) {
								core::DeviceInstallState state;
								state.is_protractor = protractor != 0;
								state.threall_destroy = threall != 0;
								state.is_seed_device = seed != 0;
								state.seed_stack_available = stack != 0;
								state.armor = armor;
								state.energy = energy;
								state.drop_energy = drop;

								const int expected =
									static_cast<int>(core::CheckDevicePreconditions(state));
								const std::string call =
									"devices_pre(" + BoolArg(protractor) + ", " +
									BoolArg(threall) + ", " + BoolArg(seed) + ", " +
									BoolArg(stack) + ", " + std::to_string(armor) + ", " +
									std::to_string(energy) + ", " + std::to_string(drop) + ")";
								if (!Call(engine, call, &error)) {
									continue;
								}
								double actual = 0;
								if (!Eval(engine, "devices_result", &actual, &error)) {
									continue;
								}
								Check(
									actual == static_cast<double>(expected),
									"preconditions " + call,
									std::to_string(actual) + " != " + std::to_string(expected)
								);
							}
						}
					}
				}
			}
		}
	}

	for (int protractor = 0; protractor < 2; ++protractor) {
		for (int threall = 0; threall < 2; ++threall) {
			for (int seed = 0; seed < 2; ++seed) {
				for (int stack = 0; stack < 2; ++stack) {
					for (int armor = 0; armor < 2; ++armor) {
						for (int energy = 0; energy < 2; ++energy) {
							for (int drop = 0; drop < 2; ++drop) {
								for (int active = 0; active < 2; ++active) {
									for (int resolved = 0; resolved < 2; ++resolved) {
										for (int utility = 0; utility < 2; ++utility) {
											for (int pickup = 0; pickup < 2; ++pickup) {
												core::DeviceInstallState state;
												state.is_protractor = protractor != 0;
												state.threall_destroy = threall != 0;
												state.is_seed_device = seed != 0;
												state.seed_stack_available = stack != 0;
												state.armor = armor;
												state.energy = energy;
												state.drop_energy = drop;
												state.active = active != 0;
												state.ai_stuff_resolved = resolved != 0;
												state.utility_device = utility != 0;
												state.pickup_allowed = pickup != 0;

												const int expected = static_cast<int>(
													core::CheckDeviceInstall(state)
												);
												const std::string call =
													"devices_full(" + BoolArg(protractor) +
													", " + BoolArg(threall) + ", " +
													BoolArg(seed) + ", " + BoolArg(stack) +
													", " + std::to_string(armor) + ", " +
													std::to_string(energy) + ", " +
													std::to_string(drop) + ", " +
													BoolArg(active) + ", " +
													BoolArg(resolved) + ", " +
													BoolArg(utility) + ", " +
													BoolArg(pickup) + ")";
												if (!Call(engine, call, &error)) {
													continue;
												}
												double actual = 0;
												if (!Eval(engine, "devices_result", &actual, &error)) {
													continue;
												}
												Check(
													actual == static_cast<double>(expected),
													"install " + call,
													std::to_string(actual) + " != " +
														std::to_string(expected)
												);
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
