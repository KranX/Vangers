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

const char *DetachKindName(vangers::core::DeviceDetachKind kind) {
	using vangers::core::DeviceDetachKind;
	switch (kind) {
	case DeviceDetachKind::Other:
		return "other";
	case DeviceDetachKind::Phlegma:
		return "phlegma";
	case DeviceDetachKind::Weezyk:
		return "weezyk";
	case DeviceDetachKind::Toxick:
		return "toxick";
	case DeviceDetachKind::Eleech:
		return "eleech";
	case DeviceDetachKind::Protractor:
		return "protractor";
	case DeviceDetachKind::Messiah:
		return "messiah";
	case DeviceDetachKind::Peelot:
		return "peelot";
	}
	return "?";
}

const char *DetachEffectName(vangers::core::DeviceDetachEffect effect) {
	using vangers::core::DeviceDetachEffect;
	switch (effect) {
	case DeviceDetachEffect::None:
		return "none";
	case DeviceDetachEffect::KillLiveWeezyks:
		return "kill_live_weezyks";
	case DeviceDetachEffect::DeadSelfWeezyk:
		return "dead_self_weezyk";
	case DeviceDetachEffect::KillLiveEleechs:
		return "kill_live_eleechs";
	case DeviceDetachEffect::DeadSelfEleech:
		return "dead_self_eleech";
	case DeviceDetachEffect::ClearProtractor:
		return "clear_protractor";
	case DeviceDetachEffect::ClearMessiah:
		return "clear_messiah";
	case DeviceDetachEffect::DisableAutomatics:
		return "disable_automatics";
	}
	return "?";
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
			"utility_device = j, pickup_allowed = k })) end; "
			"function devices_detach(kind, active, automat, below) "
			"local p = vangers.rules.devices.detach_plan(kind, active, automat, below) "
			"devices_dominance = p.change_dominance and 1 or 0 "
			"devices_close = p.close_matching_gun and 1 or 0 "
			"devices_effect = p.effect end",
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

	const core::DeviceDetachKind detach_kinds[] = {
		core::DeviceDetachKind::Other,
		core::DeviceDetachKind::Phlegma,
		core::DeviceDetachKind::Weezyk,
		core::DeviceDetachKind::Toxick,
		core::DeviceDetachKind::Eleech,
		core::DeviceDetachKind::Protractor,
		core::DeviceDetachKind::Messiah,
		core::DeviceDetachKind::Peelot,
	};
	for (core::DeviceDetachKind kind : detach_kinds) {
		for (int active = 0; active < 2; ++active) {
			for (int automat = 0; automat < 2; ++automat) {
				for (int below = 0; below < 2; ++below) {
					const core::DeviceDetachPlan expected =
						core::PlanDeviceDetach(kind, active != 0, automat != 0, below != 0);
					const std::string call =
						"devices_detach('" + std::string(DetachKindName(kind)) + "', " +
						BoolArg(active) + ", " + BoolArg(automat) + ", " + BoolArg(below) +
						")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double dominance = 0;
					double close = 0;
					if (!Eval(engine, "devices_dominance", &dominance, &error) ||
						!Eval(engine, "devices_close", &close, &error)) {
						continue;
					}
					double effect = 0;
					if (!Eval(
							engine,
							"(devices_effect == '" +
								std::string(DetachEffectName(expected.effect)) + "' and 1 or 0)",
							&effect,
							&error
						)) {
						continue;
					}
					Check(
						(dominance != 0.0) == expected.change_dominance &&
							(close != 0.0) == expected.close_matching_gun && effect == 1.0,
						"detach " + call
					);
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
