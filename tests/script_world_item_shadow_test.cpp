#include "core/world_item_rules.h"
#include "script/script_engine.h"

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

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	return value == expected;
}

std::string Integer(int value) {
	return std::to_string(value);
}

std::string Boolean(bool value) {
	return value ? "true" : "false";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(
		engine.LoadFile(std::string(TEST_SCRIPTS_DIR) + "/universe/world_items.lua", &error),
		"load world item rules",
		error
	);

	const bool booleans[] = {false, true};
	for (bool is_treasure : booleans) {
		for (bool is_ammo : booleans) {
			for (bool is_weapon : booleans) {
				for (int base_count = -2; base_count <= 24; ++base_count) {
					const std::string expression =
						"vangers.universe.world_items.resolve_count(" +
						Boolean(is_treasure) + ", " + Boolean(is_ammo) + ", " +
						Boolean(is_weapon) + ", " + Integer(base_count) + ")";
					Check(
						NumberIs(
							engine,
							expression,
							core::ResolveWorldItemCount(
								is_treasure,
								is_ammo,
								is_weapon,
								base_count
							)
						),
						"world item count shadow " + expression
					);
				}
			}
		}
	}

	for (int count = -2; count <= 20; ++count) {
		for (int index = -2; index <= count + 2; ++index) {
			const std::string expression =
				"vangers.universe.world_items.at_escave(" + Integer(index) + ", " +
				Integer(count) + ") and 1 or 0";
			Check(
				NumberIs(
					engine,
					expression,
					core::WorldItemAtEscave(index, count) ? 1 : 0
				),
				"world item placement shadow " + Integer(index) + "/" + Integer(count)
			);
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
