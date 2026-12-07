#include "core/ai_destination.h"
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

std::string LuaArray(const std::vector<std::string> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ", ";
		}
		text += "'" + values[i] + "'";
	}
	text += "}";
	return text;
}

std::string LuaTownArray(const std::vector<std::string> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ", ";
		}
		text += "{ name = '" + values[i] + "' }";
	}
	text += "}";
	return text;
}

std::string LuaRolls(const std::vector<int> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ", ";
		}
		text += std::to_string(values[i]);
	}
	text += "}";
	return text;
}

const char *KindName(vangers::core::AiDestination::Kind kind) {
	switch (kind) {
	case vangers::core::AiDestination::Kind::EnterTown:
		return "enter_town";
	case vangers::core::AiDestination::Kind::Travel:
		return "travel";
	default:
		return "idle";
	}
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("ai/universe.lua", &error), "load ai universe", error);
	Check(
		engine.LoadString(
			R"lua(
function ai_choose(world, town, worlds, towns, rolls)
	local index = 0
	local rnd = {
		int = function(self, maximum)
			index = index + 1
			local value = rolls[index]
			assert(value ~= nil, "missing destination roll")
			assert(value >= 0 and value < maximum, "destination roll out of range")
			return value
		end,
	}
	local plan = vangers.ai.universe.choose(
		{ world = world, town = town }, worlds, towns, rnd
	)
	ai_plan_action = plan.action
	ai_plan_target = plan.target
end
)lua",
			"ai destination wrapper",
			&error
		),
		"define ai destination wrapper",
		error
	);

	auto run_case = [&](
						 const core::AiDestinationActor &actor,
						 const std::vector<std::string> &worlds,
						 const std::vector<std::string> &towns,
						 const std::vector<int> &rolls,
						 const std::string &label
					 ) {
		std::size_t index = 0;
		const core::AiDestination expected = core::ChooseAiDestination(
			actor,
			worlds,
			towns,
			[&](int maximum) {
				if (index >= rolls.size()) {
					Check(false, "C++ destination rolls exhausted", label);
					return 0;
				}
				const int value = rolls[index++];
				Check(
					value >= 0 && value < maximum,
					"C++ destination roll out of range",
					label
				);
				return value;
			}
		);

		const std::string chunk =
			"ai_choose('" + actor.world + "', '" + actor.town + "', " +
			LuaArray(worlds) + ", " + LuaTownArray(towns) + ", " +
			LuaRolls(rolls) + ")";
		if (!engine.LoadString(chunk, "ai destination case", &error)) {
			Check(false, "run ai destination " + label, error);
			return;
		}
		double action_ok = 0;
		double target_ok = 0;
		const std::string target_expression = expected.target.empty()
			? "ai_plan_target == nil and 1 or 0"
			: "ai_plan_target == '" + expected.target + "' and 1 or 0";
		if (!engine.EvaluateNumber(
				"ai_plan_action == '" + std::string(KindName(expected.kind)) +
					"' and 1 or 0",
				&action_ok,
				&error
			) ||
			!engine.EvaluateNumber(target_expression, &target_ok, &error)) {
			Check(false, "evaluate ai destination " + label, error);
			return;
		}
		Check(action_ok == 1.0 && target_ok == 1.0, "ai destination " + label);
	};

	core::AiDestinationActor actor{"WorldA", "TownA"};
	const std::vector<std::string> worlds{"WorldA", "WorldB"};
	const std::vector<std::string> towns{"TownA", "TownB", "TownC"};

	run_case(actor, worlds, towns, {10, 1}, "town pick");
	run_case(actor, worlds, towns, {59, 0}, "town boundary");
	run_case(actor, worlds, towns, {60, 0}, "world pick after town threshold");
	run_case(actor, worlds, towns, {90, 0}, "world pick");
	run_case(actor, worlds, {"TownA"}, {10, 0}, "world fallback when only current town");
	run_case(actor, {"WorldA"}, towns, {90}, "idle when only current world");
	run_case(actor, {}, {}, {90}, "idle without targets");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
