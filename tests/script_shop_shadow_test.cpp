#include "core/shop_rules.h"
#include "core/trade_rules.h"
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

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(
		engine.LoadFile(std::string(TEST_SCRIPTS_DIR) + "/universe/shop.lua", &error),
		"load shop rules",
		error
	);

	for (int random_offset = -1; random_offset <= 10; ++random_offset) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.stock_quantity(" +
					std::to_string(random_offset) + ")",
				core::StockQuantity(random_offset)
			),
			"stock quantity shadow " + std::to_string(random_offset)
		);
	}

	for (int maximum = -2; maximum <= 10; ++maximum) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.poponka_quantity(" + std::to_string(maximum) +
					")",
				core::PoponkaQuantity(maximum)
			),
			"poponka quantity shadow " + std::to_string(maximum)
		);
	}

	const int maxima[] = {0, 1, 2, 4, 10};
	for (int maximum : maxima) {
		for (int index = -2; index <= maximum + 2; ++index) {
			for (int skip = -2; skip <= maximum + 2; ++skip) {
				const std::string expression =
					"vangers.universe.shop.next_poponka_index(" +
					std::to_string(index) + ", " + std::to_string(skip) + ", " +
					std::to_string(maximum) + ")";
				const int expected = core::NextPoponkaIndex(index, skip, maximum);
				Check(
					NumberIs(engine, expression, expected),
					"poponka index shadow " + std::to_string(index) + "/" +
						std::to_string(skip) + "/" + std::to_string(maximum)
				);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
