#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include "core/rng.h"
#include "core/trade_rules.h"

#include <algorithm>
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

bool NearlyEqual(double left, double right) {
	return std::fabs(left - right) < 1e-9;
}

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/items.lua", &error), "load item rules", error);
	Check(host.Load("rules/mechs.lua", &error), "load mech rules", error);
	Check(host.Load("rules/trade.lua", &error), "load trade rules", error);

	// Legacy shop call-order helpers must match the extracted C++ formulas.
	double helper_value = 0;
	Check(
		engine.EvaluateNumber(
			"vangers.rules.trade.price_word(2, 1)", &helper_value, &error
		),
		"lua price word",
		error
	);
	Check(
		NearlyEqual(helper_value, vangers::core::MakePriceWord(2, 1)),
		"price word shadow"
	);

	std::uint32_t price_state = vangers::core::LegacySeedForName("shop.price.shadow");
	const int expected_price_word = vangers::core::RollPriceWord(price_state);
	Check(
		engine.LoadString(
			"local rnd = vangers.rng.legacy('shop.price.shadow'); "
			"shadow_price_word = vangers.rules.trade.price_word(rnd:int(3), rnd:int(2))",
			"price word stream",
			&error
		),
		"lua price word stream",
		error
	);
	Check(
		engine.EvaluateNumber("shadow_price_word", &helper_value, &error),
		"lua price word stream value",
		error
	);
	Check(
		NearlyEqual(helper_value, expected_price_word),
		"price word stream shadow"
	);
	Check(
		engine.EvaluateNumber(
			"vangers.rules.trade.stock_quantity(3)", &helper_value, &error
		),
		"lua stock quantity",
		error
	);
	Check(
		NearlyEqual(helper_value, vangers::core::StockQuantity(3)),
		"stock quantity shadow"
	);

	for (int high = -1; high <= 3; ++high) {
		for (int low = -1; low <= 2; ++low) {
			const int word = vangers::core::MakePriceWord(high, low);
			for (int stage = -4; stage <= 5; ++stage) {
				const int expected = vangers::core::TradeCoef(word, stage);
				const std::string expression = "vangers.rules.trade.coef(" +
											   std::to_string(word) + ", " +
											   std::to_string(stage) + ")";
				double actual = 0;
				Check(
					engine.EvaluateNumber(expression, &actual, &error),
					"lua trade coef",
					error
				);
				Check(
					NearlyEqual(actual, expected),
					"trade coef shadow: " + expression,
					std::to_string(actual) + " != " + std::to_string(expected)
				);
			}
		}
	}

	const int sell_bases[] = {-100, -1, 0, 1, 50, 1000};
	const int sell_coefs[] = {-1, 0, 1, 2, 3};
	for (int base : sell_bases) {
		for (int coef : sell_coefs) {
			const int expected = vangers::core::SellPrice(base, coef);
			const std::string expression = "vangers.rules.trade.sell_price_coef(" +
										   std::to_string(base) + ", " +
										   std::to_string(coef) + ")";
			double actual = 0;
			Check(
				engine.EvaluateNumber(expression, &actual, &error),
				"lua sell price",
				error
			);
			Check(
				NearlyEqual(actual, expected),
				"sell price shadow: " + expression,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}
	}

	// First migrated rule: item stowage. C++ and Lua must agree for every
	// item in the data set.
	for (const ItemDefinition &item : data.Items()) {
		const int expected = item.size * std::max(1, item.count);
		double actual = 0;
		const std::string expression = "vangers.rules.items.stowage('" + item.name + "')";
		Check(engine.EvaluateNumber(expression, &actual, &error), "lua item rule", error);
		Check(
			NearlyEqual(actual, expected),
			"item rule shadow: " + item.name,
			std::to_string(actual) + " != " + std::to_string(expected)
		);
	}

	for (const MechDefinition &mech : data.Mechs()) {
		const int expected = mech.max_armor + mech.max_energy + mech.max_oxigen;
		double actual = 0;
		const std::string expression = "vangers.rules.mechs.durability('" + mech.name + "')";
		Check(engine.EvaluateNumber(expression, &actual, &error), "lua mech rule", error);
		Check(
			NearlyEqual(actual, expected),
			"mech rule shadow: " + mech.name,
			std::to_string(actual) + " != " + std::to_string(expected)
		);
	}

	for (const auto &town : data.Prices()) {
		for (const auto &item : town.second) {
			double buy = 0;
			double sell = 0;
			Check(
				engine.EvaluateNumber(
					"vangers.rules.trade.buy_price('" + town.first + "', '" + item.first + "')",
					&buy,
					&error
				),
				"lua buy price",
				error
			);
			Check(
				engine.EvaluateNumber(
					"vangers.rules.trade.sell_price('" + town.first + "', '" + item.first + "')",
					&sell,
					&error
				),
				"lua sell price",
				error
			);
			Check(
				NearlyEqual(buy, item.second.buy),
				"buy price shadow: " + town.first + "/" + item.first,
				std::to_string(buy) + " != " + std::to_string(item.second.buy)
			);
			Check(
				NearlyEqual(sell, item.second.sell),
				"sell price shadow: " + town.first + "/" + item.first,
				std::to_string(sell) + " != " + std::to_string(item.second.sell)
			);
		}
	}

	// Headless shop scenario (rules level): balance is enough for two guns
	// but not for three.
	double value = 0;
	Check(
		engine.EvaluateNumber(
			"vangers.rules.trade.total('TestTown', 'TEST_GUN', 2)", &value, &error
		),
		"shop total",
		error
	);
	Check(NearlyEqual(value, 200.0), "shop total value", std::to_string(value));
	Check(
		engine.EvaluateNumber(
			"(vangers.rules.trade.can_buy(250, 'TestTown', 'TEST_GUN', 2) and 1 or 0)",
			&value,
			&error
		),
		"shop purchase allowed",
		error
	);
	Check(NearlyEqual(value, 1.0), "shop purchase allowed value", std::to_string(value));
	Check(
		engine.EvaluateNumber(
			"(vangers.rules.trade.can_buy(250, 'TestTown', 'TEST_GUN', 3) and 1 or 0)",
			&value,
			&error
		),
		"shop purchase rejected",
		error
	);
	Check(NearlyEqual(value, 0.0), "shop purchase rejected value", std::to_string(value));

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
