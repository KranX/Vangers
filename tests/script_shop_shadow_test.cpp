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

	const int worlds[] = {-1, 0, 1, 2, 3};
	const int totals[] = {-2, 0, 2, 5};
	const bool flags[] = {false, true};
	for (int world : worlds) {
		for (int first : totals) {
			for (int second : totals) {
				int nymbos = 0;
				int phlegma = 0;
				int heroin = 0;
				int shrub = 0;
				int poponka = 0;
				int toxick = 0;
				if (world == 0) {
					nymbos = first;
					phlegma = second;
				} else if (world == 1) {
					heroin = first;
					shrub = second;
				} else if (world == 2) {
					poponka = first;
					toxick = second;
				}
				for (bool all_items : flags) {
					for (bool network : flags) {
						const std::string expression =
							"vangers.universe.shop.may_tabu(" +
							Integer(world) + ", " + Integer(nymbos) + ", " +
							Integer(phlegma) + ", " + Integer(heroin) + ", " +
							Integer(shrub) + ", " + Integer(poponka) + ", " +
							Integer(toxick) + ", " + Boolean(all_items) + ", " +
							Boolean(network) + ") and 1 or 0";
						Check(
							NumberIs(
								engine,
								expression,
								core::MayOfferTabuTask(
									world,
									nymbos,
									phlegma,
									heroin,
									shrub,
									poponka,
									toxick,
									all_items,
									network
								)
									? 1
									: 0
							),
							"may tabu shadow " + expression
						);
					}
				}
			}
		}
	}

	const int task_ids[] = {-1, 0, 5};
	const int task_counts[] = {-1, 0, 1, 3};
	for (int task_id : task_ids) {
		for (int task_count : task_counts) {
			for (int roll = -2; roll <= task_count + 2; ++roll) {
				for (int mask = 0; mask < 256; ++mask) {
					auto available = [&](int index) {
						return index >= 0 && index < 8 && (mask & (1 << index)) != 0;
					};
					const int expected =
						core::FindTabuTask(task_id, task_count, roll, available);
					std::string table = "({";
					for (int index = 0; index < 8; ++index) {
						if ((mask & (1 << index)) != 0) {
							table += "[" + Integer(index) + "]=true,";
						}
					}
					table += "})";
					const std::string expression =
						"(vangers.universe.shop.find_tabu_task(" +
						Integer(task_id) + ", " + Integer(task_count) + ", " +
						Integer(roll) + ", function(i) return " + table +
						"[i] end) or -999)";
					Check(
						NumberIs(engine, expression, expected < 0 ? -999 : expected),
						"find tabu task shadow " + Integer(task_id) + "/" +
							Integer(task_count) + "/" + Integer(roll) + "/" +
							Integer(mask)
					);
				}
			}
		}
	}

	for (bool all_items : flags) {
		for (int tabu_good = -1; tabu_good <= 2; ++tabu_good) {
			for (bool passenger_wait : flags) {
				const std::string expression =
					"vangers.universe.shop.may_passenger(" +
					Boolean(all_items) + ", " + Integer(tabu_good) + ", " +
					Boolean(passenger_wait) + ") and 1 or 0";
				Check(
					NumberIs(
						engine,
						expression,
						core::MayOfferPassenger(all_items, tabu_good, passenger_wait)
							? 1
							: 0
					),
					"may passenger shadow " + expression
				);
			}
		}
	}

	for (int world = -2; world <= 4; ++world) {
		Check(
			NumberIs(
				engine,
				"vangers.universe.shop.passenger_item_for_world(" + Integer(world) +
					")",
				core::PassengerItemForWorld(world)
			),
			"passenger world item shadow " + Integer(world)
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
