#include "core/ai_profile.h"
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

std::string Bool(bool value) {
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
	Check(host.Load("ai/profile.lua", &error), "load ai profile", error);
	Check(
		engine.LoadString(
			"function ai_profile(shape, raffa, status, glorx, one, roll) "
			"local p = vangers.ai.profile.choose(shape, raffa, status, glorx, one, roll) "
			"ai_vanger_radius = p.vanger_radius ai_item_radius = p.item_radius "
			"ai_action = p.action ai_first = p.first_item ai_second = p.second_item "
			"ai_factor_count = #p.factors ai_factor = {} "
			"for i = 1, 4 do ai_factor[i] = p.factors[i] or -1 end end",
			"ai profile wrapper",
			&error
		),
		"define ai profile wrapper",
		error
	);

	for (int shape : {1, 2, 4, 5, 6, 7, 8}) {
		for (bool raffa : {false, true}) {
			for (int status = 0; status <= 2; ++status) {
				for (bool glorx : {false, true}) {
					for (bool one : {false, true}) {
						for (bool roll : {false, true}) {
							const core::AiProfile expected = core::ChooseAiProfile(
								shape,
								raffa,
								static_cast<core::AiStatus>(status),
								glorx,
								one,
								roll
							);
							const std::string call = "ai_profile(" + std::to_string(shape) +
								", " + Bool(raffa) + ", " + std::to_string(status) + ", " +
								Bool(glorx) + ", " + Bool(one) + ", " + Bool(roll) + ")";
							if (!engine.LoadString(call, "ai profile", &error)) {
								Check(false, "call " + call, error);
								continue;
							}

							double vanger_radius = 0;
							double item_radius = 0;
							double action = 0;
							double first_item = 0;
							double second_item = 0;
							double factor_count = 0;
							if (!Eval(engine, "ai_vanger_radius", &vanger_radius, &error) ||
								!Eval(engine, "ai_item_radius", &item_radius, &error) ||
								!Eval(engine, "ai_action", &action, &error) ||
								!Eval(engine, "ai_first", &first_item, &error) ||
								!Eval(engine, "ai_second", &second_item, &error) ||
								!Eval(engine, "ai_factor_count", &factor_count, &error)) {
								continue;
							}

							bool ok =
								vanger_radius == expected.vanger_radius &&
								item_radius == expected.item_radius &&
								action == static_cast<int>(expected.action) &&
								first_item == static_cast<int>(expected.first_item) &&
								second_item == static_cast<int>(expected.second_item) &&
								factor_count == expected.factor_count;
							for (int i = 0; i < expected.factor_count && ok; ++i) {
								double factor = 0;
								if (!Eval(
										engine,
										"ai_factor[" + std::to_string(i + 1) + "]",
										&factor,
										&error
									)) {
									ok = false;
									break;
								}
								ok = factor == static_cast<int>(expected.factors[i]);
							}
							Check(ok, "ai profile shadow " + call);
						}
					}
				}
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
