#include "script/script_engine.h"
#include "script/script_host.h"

#include <cmath>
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

bool Call(
	vangers::script::ScriptEngine &engine,
	const std::string &call,
	std::string *error
) {
	return engine.LoadString(call, "energy shadow", error);
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/energy.lua", &error), "load energy rules", error);
	Check(
		engine.LoadString(
			"function energy_add(r, m, q, c) energy_r, energy_q = "
			"vangers.rules.energy.oxygen_add(r, m, q, c) end; "
			"function energy_use(r, q, c) local er, eq, ed = "
			"vangers.rules.energy.oxygen_use(r, q, c); "
			"energy_r, energy_q, energy_d = er, eq, ed and 1 or 0 end; "
			"function energy_damage(a, e, d) energy_a, energy_e = "
			"vangers.rules.energy.apply_damage(a, e, d) end",
			"energy wrappers",
			&error
		),
		"define energy wrappers",
		error
	);

	const int maximums[] = {0, 10, 100};
	const int resources[] = {0, 5, 40, 100};
	const int quants[] = {0, 1, 2};
	const int coeffs[] = {1, 3};

	for (int maximum : maximums) {
		for (int resource : resources) {
			for (int quant : quants) {
				for (int coeff : coeffs) {
					int expected_resource = resource;
					int expected_quant = quant + 1;
					if (expected_quant >= coeff) {
						expected_quant = 0;
						if (expected_resource < maximum - 10) {
							expected_resource += 10;
						}
					}
					const std::string call = "energy_add(" + std::to_string(resource) + ", " +
											 std::to_string(maximum) + ", " +
											 std::to_string(quant) + ", " +
											 std::to_string(coeff) + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double actual_resource = 0;
					double actual_quant = 0;
					if (!Eval(engine, "energy_r", &actual_resource, &error) ||
						!Eval(engine, "energy_q", &actual_quant, &error)) {
						continue;
					}
					const std::string name = "oxygen add " + call;
					Check(
						actual_resource == expected_resource,
						name + " resource",
						std::to_string(actual_resource) + " != " +
							std::to_string(expected_resource)
					);
					Check(
						actual_quant == expected_quant,
						name + " quant",
						std::to_string(actual_quant) + " != " + std::to_string(expected_quant)
					);
				}
			}
		}
	}

	for (int resource : resources) {
		for (int quant : quants) {
			for (int coeff : coeffs) {
				int expected_resource = resource;
				int expected_quant = quant + 1;
				bool expected_depleted = false;
				if (expected_quant >= coeff) {
					expected_quant = 0;
					if (expected_resource > 0) {
						--expected_resource;
					} else {
						expected_depleted = true;
					}
				}
				const std::string call = "energy_use(" + std::to_string(resource) + ", " +
										 std::to_string(quant) + ", " +
										 std::to_string(coeff) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual_resource = 0;
				double actual_quant = 0;
				double actual_depleted = 0;
				if (!Eval(engine, "energy_r", &actual_resource, &error) ||
					!Eval(engine, "energy_q", &actual_quant, &error) ||
					!Eval(engine, "energy_d", &actual_depleted, &error)) {
					continue;
				}
				const std::string name = "oxygen use " + call;
				Check(actual_resource == expected_resource, name + " resource");
				Check(actual_quant == expected_quant, name + " quant");
				Check((actual_depleted != 0.0) == expected_depleted, name + " depleted");
			}
		}
	}

	const int armors[] = {0, 10, 100};
	const int energies[] = {0, 5, 100};
	const int damages[] = {0, 1, 10, 200};
	for (int armor : armors) {
		for (int energy : energies) {
			for (int damage : damages) {
				int expected_armor = armor;
				int expected_energy = energy - damage;
				if (expected_energy < 0) {
					expected_armor += expected_energy;
					expected_energy = 0;
					if (expected_armor < 0) {
						expected_armor = 0;
					}
				}
				const std::string call = "energy_damage(" + std::to_string(armor) + ", " +
										 std::to_string(energy) + ", " +
										 std::to_string(damage) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual_armor = 0;
				double actual_energy = 0;
				if (!Eval(engine, "energy_a", &actual_armor, &error) ||
					!Eval(engine, "energy_e", &actual_energy, &error)) {
					continue;
				}
				const std::string name = "energy damage " + call;
				Check(actual_armor == expected_armor, name + " armor");
				Check(actual_energy == expected_energy, name + " energy");
			}
		}
	}

	const int energy_values[] = {0, 50, 100};
	const int deltas[] = {0, 1, 7};
	const double frames[] = {1.0, 0.5, 2.0};
	for (int energy : energy_values) {
		for (int delta : deltas) {
			for (double frame : frames) {
				int expected = energy + static_cast<int>(std::round(delta * frame));
				if (expected >= 100) {
					expected = 100;
				}
				const std::string call = "energy_regen = vangers.rules.energy.regen(" +
										 std::to_string(energy) + ", 100, " +
										 std::to_string(delta) + ", " +
										 std::to_string(frame) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "energy_regen", &actual, &error)) {
					continue;
				}
				Check(
					actual == expected,
					"energy regen " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
