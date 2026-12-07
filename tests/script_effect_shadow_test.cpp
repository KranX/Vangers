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

const char *PlacementName(vangers::core::DestroyEffectPlacement placement) {
	using vangers::core::DestroyEffectPlacement;
	switch (placement) {
	case DestroyEffectPlacement::None:
		return "none";
	case DestroyEffectPlacement::Center:
		return "center";
	case DestroyEffectPlacement::Up:
		return "up";
	case DestroyEffectPlacement::Down:
		return "down";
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
	Check(host.Load("rules/effects.lua", &error), "load effect rules", error);
	Check(
		engine.LoadString(
			"function effect_destroy(phase, destroy_class, ground_contact) "
			"local p = vangers.rules.effects.plan_destroy_effect("
			"phase, destroy_class, ground_contact) "
			"effect_boom = p.explosion and 1 or 0 "
			"effect_kind = p.effect "
			"effect_place = p.placement "
			"effect_power = p.power "
			"effect_deform = p.deform "
			"effect_env = p.environment and 1 or 0 "
			"effect_model = p.model_explosion and 1 or 0 "
			"effect_crater = p.crater and 1 or 0 end",
			"effect wrapper",
			&error
		),
		"define effect wrapper",
		error
	);

	for (int phase = -1; phase <= 28; ++phase) {
		for (int destroy_class = -1; destroy_class <= 4; ++destroy_class) {
			for (int ground = 0; ground < 2; ++ground) {
				const core::DestroyEffectPlan expected = core::PlanDestroyEffect(
					phase,
					destroy_class,
					ground != 0
				);
				const std::string call = "effect_destroy(" +
					std::to_string(phase) + ", " + std::to_string(destroy_class) +
					", " + (ground ? "true" : "false") + ")";
				if (!engine.LoadString(call, "effect destroy", &error)) {
					Check(false, "call " + call, error);
					continue;
				}

				double boom = 0;
				double kind = 0;
				double power = 0;
				double deform = 0;
				double environment = 0;
				double model = 0;
				double crater = 0;
				if (!Eval(engine, "effect_boom", &boom, &error) ||
					!Eval(engine, "effect_kind", &kind, &error) ||
					!Eval(engine, "effect_power", &power, &error) ||
					!Eval(engine, "effect_deform", &deform, &error) ||
					!Eval(engine, "effect_env", &environment, &error) ||
					!Eval(engine, "effect_model", &model, &error) ||
					!Eval(engine, "effect_crater", &crater, &error)) {
					continue;
				}

				Check(
					(boom != 0.0) == expected.explosion &&
						kind == expected.effect && power == expected.power &&
						deform == expected.deform &&
						(environment != 0.0) == expected.environment &&
						(model != 0.0) == expected.model_explosion &&
						(crater != 0.0) == expected.crater,
					"destroy effect shadow " + call
				);

				const std::string placement_call =
					"(effect_place == '" +
					std::string(PlacementName(expected.placement)) + "' and 1 or 0)";
				double placement_ok = 0;
				if (!Eval(engine, placement_call, &placement_ok, &error)) {
					continue;
				}
				Check(placement_ok == 1.0, "destroy placement shadow " + call);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
