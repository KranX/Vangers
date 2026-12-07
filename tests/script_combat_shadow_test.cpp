#include "core/combat_rules.h"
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
	return engine.LoadString(call, "weapons shadow", error);
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/weapons.lua", &error), "load weapon rules", error);
	Check(
		engine.LoadString(
			"function weapons_scaled(p, o, s) weapons_power = "
			"vangers.rules.weapons.scale_damage(p, o, s) end; "
			"function weapons_bullet(a, e, p, o, s, c) weapons_armor, weapons_energy = "
			"vangers.rules.weapons.bullet(a, e, p, o, s, c) end; "
			"function weapons_collision(a, d) weapons_armor = "
			"vangers.rules.weapons.collision(a, d) end; "
			"function weapons_allert(a, e, ta, te, wd, tr) weapons_value = "
			"vangers.rules.weapons.allert(a, e, ta, te, wd, tr) end",
			"weapons wrappers",
			&error
		),
		"define weapon wrappers",
		error
	);

	const int powers[] = {0, 1, 5, 100, 100000};
	const int originals[] = {0, 7, 100, 65536};
	const int scales[] = {0, 3, 100, 65536};

	for (int power : powers) {
		for (int original : originals) {
			for (int scale : scales) {
				const int expected = core::ScaleBulletPower(power, original, scale);
				const std::string call = "weapons_scaled(" + std::to_string(power) + ", " +
										 std::to_string(original) + ", " +
										 std::to_string(scale) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "weapons_power", &actual, &error)) {
					continue;
				}
				Check(
					actual == static_cast<double>(expected),
					"scale damage " + call,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	const int armors[] = {0, 1, 50, 1000, 100000};
	const int energies[] = {0, 1, 50, 1000};
	const int damages[] = {0, 1, 5, 100, 100000};
	for (int armor : armors) {
		for (int energy : energies) {
			for (int damage : damages) {
				for (int original : originals) {
					for (int scale : scales) {
						for (int clamp = 0; clamp < 2; ++clamp) {
							const bool clamp_armor = clamp != 0;
							const core::DamageResult expected = core::ApplyBulletDamage(
								armor,
								energy,
								damage,
								original,
								scale,
								clamp_armor
							);
							const std::string call =
								"weapons_bullet(" + std::to_string(armor) + ", " +
								std::to_string(energy) + ", " + std::to_string(damage) + ", " +
								std::to_string(original) + ", " + std::to_string(scale) + ", " +
								(clamp_armor ? "true" : "false") + ")";
							if (!Call(engine, call, &error)) {
								continue;
							}
							double actual_armor = 0;
							double actual_energy = 0;
							if (!Eval(engine, "weapons_armor", &actual_armor, &error) ||
								!Eval(engine, "weapons_energy", &actual_energy, &error)) {
								continue;
							}
							const std::string name = "bullet " + call;
							Check(
								actual_armor == static_cast<double>(expected.armor),
								name + " armor",
								std::to_string(actual_armor) + " != " +
									std::to_string(expected.armor)
							);
							Check(
								actual_energy == static_cast<double>(expected.energy),
								name + " energy",
								std::to_string(actual_energy) + " != " +
									std::to_string(expected.energy)
							);
						}
					}
				}
			}
		}
	}

	for (int armor : armors) {
		for (int damage : damages) {
			const int expected = core::ApplyCollisionDamage(armor, damage);
			const std::string call =
				"weapons_collision(" + std::to_string(armor) + ", " + std::to_string(damage) +
				")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "weapons_armor", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"collision " + call,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}
	}

	for (int armor : {-100, 0, 50, 1000}) {
		for (int energy : {-100, 0, 50, 1000}) {
			for (int target_armor : {-100, 0, 50, 1000}) {
				for (int target_energy : {-100, 0, 50, 1000}) {
					for (int weapon_delta : {-10, -1, 0, 1, 10}) {
						for (int target_rate : {-10, -1, 0, 1, 10}) {
							const int expected = core::WeaponAllert(
								armor,
								energy,
								target_armor,
								target_energy,
								weapon_delta,
								target_rate
							);
							const std::string call = "weapons_allert(" +
								std::to_string(armor) + ", " + std::to_string(energy) +
								", " + std::to_string(target_armor) + ", " +
								std::to_string(target_energy) + ", " +
								std::to_string(weapon_delta) + ", " +
								std::to_string(target_rate) + ")";
							if (!Call(engine, call, &error)) {
								continue;
							}
							double actual = 0;
							if (!Eval(engine, "weapons_value", &actual, &error)) {
								continue;
							}
							Check(
								actual == static_cast<double>(expected),
								"weapon allert " + call,
								std::to_string(actual) + " != " + std::to_string(expected)
							);
						}
					}
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function weapons_insect_type(gold, middle) weapons_value = "
			"vangers.rules.weapons.plan_insect_type(gold, middle) end; "
			"function weapons_insect_touch(active, beeb, price) local p = "
			"vangers.rules.weapons.plan_insect_touch(active, beeb, price) "
			"weapons_value = p.hot_bug_delta "
			"weapons_reward = p.reward and 1 or 0 "
			"weapons_gold = p.gold_event and 1 or 0 "
			"weapons_beeb = p.beeb_event and 1 or 0 end; "
			"function weapons_water_destroy(phase) local p = "
			"vangers.rules.weapons.plan_water_destroy(phase) "
			"weapons_bits = (p.particles and 1 or 0) + "
			"(p.deform and 2 or 0) + (p.explosion and 4 or 0) + "
			"(p.environment and 8 or 0) end; "
			"function weapons_water_crater(ground, roll) weapons_value = "
			"vangers.rules.weapons.water_destroy_crater(ground, roll) and 1 or 0 end; "
			"function weapons_collision_plan(target, net, active, beeb) local p = "
			"vangers.rules.weapons.plan_vanger_collision("
			"target, net, active, beeb) weapons_event = p.event and 1 or 0 "
			"weapons_kill = p.beeb_kill and 1 or 0 end",
			"insect wrapper",
			&error
		),
		"define insect wrapper",
		error
	);

	for (int gold = 0; gold < 2; ++gold) {
		for (int middle = 0; middle < 2; ++middle) {
			const int expected = core::PlanInsectType(gold, middle);
			const std::string call = "weapons_insect_type(" +
				std::to_string(gold) + ", " + std::to_string(middle) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "weapons_value", &actual, &error)) {
				Check(actual == expected, "insect type shadow " + call);
			}
		}
	}

	for (int active = 0; active < 2; ++active) {
		for (int beeb = -1; beeb <= 3; ++beeb) {
			for (int price : {0, 1, 100}) {
				const core::InsectTouchPlan expected =
					core::PlanInsectTouch(active != 0, beeb, price);
				const std::string call = "weapons_insect_touch(" +
					std::string(active ? "true" : "false") + ", " +
					std::to_string(beeb) + ", " + std::to_string(price) + ")";
				if (!Call(engine, call, &error)) {
					continue;
				}
				double delta = 0;
				double reward = 0;
				double gold = 0;
				double common = 0;
				if (!Eval(engine, "weapons_value", &delta, &error) ||
					!Eval(engine, "weapons_reward", &reward, &error) ||
					!Eval(engine, "weapons_gold", &gold, &error) ||
					!Eval(engine, "weapons_beeb", &common, &error)) {
					continue;
				}
				Check(
					delta == expected.hot_bug_delta &&
						(reward != 0.0) == expected.reward &&
						(gold != 0.0) == expected.gold_event &&
						(common != 0.0) == expected.beeb_event,
					"insect touch shadow " + call
				);
			}
		}
	}

	for (int phase = 0; phase <= 30; ++phase) {
		const core::WaterDestroyEffectPlan expected =
			core::PlanWaterDestroyEffect(phase);
		const std::string call =
			"weapons_water_destroy(" + std::to_string(phase) + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "weapons_bits", &actual, &error)) {
			continue;
		}
		const int expected_bits = (expected.particles ? 1 : 0) |
			(expected.deform ? 2 : 0) | (expected.explosion ? 4 : 0) |
			(expected.environment ? 8 : 0);
		Check(
			static_cast<int>(actual) == expected_bits,
			"water destroy shadow " + call
		);
	}

	for (int ground = 0; ground < 2; ++ground) {
		for (int roll : {0, 4, 5, 14}) {
			const bool expected = core::WaterDestroyCrater(ground != 0, roll);
			const std::string call = "weapons_water_crater(" +
				std::string(ground ? "true" : "false") + ", " +
				std::to_string(roll) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "weapons_value", &actual, &error)) {
				Check(
					(actual != 0.0) == expected,
					"water crater shadow " + call
				);
			}
		}
	}

	for (int target = 0; target < 2; ++target) {
		for (int network = 0; network < 2; ++network) {
			for (int active = 0; active < 2; ++active) {
				for (int beeb = 0; beeb < 2; ++beeb) {
					const core::VangerCollisionPlan expected =
						core::PlanVangerCollision(
							target != 0,
							network != 0,
							active != 0,
							beeb != 0
						);
					const std::string call = "weapons_collision_plan(" +
						std::string(target ? "true" : "false") + ", " +
						std::string(network ? "true" : "false") + ", " +
						std::string(active ? "true" : "false") + ", " +
						std::string(beeb ? "true" : "false") + ")";
					if (!Call(engine, call, &error)) {
						continue;
					}
					double event = 0;
					double kill = 0;
					if (!Eval(engine, "weapons_event", &event, &error) ||
						!Eval(engine, "weapons_kill", &kill, &error)) {
						continue;
					}
					Check(
						(event != 0.0) == expected.event &&
							(kill != 0.0) == expected.beeb_kill,
						"vanger collision shadow " + call
					);
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
