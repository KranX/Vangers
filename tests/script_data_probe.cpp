#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace {

void PrintUsage() {
	std::cerr << "Usage: script_data_probe --data-dir <directory> [--scripts <directory>]\n";
	std::cerr << "  <directory> must contain item.prm, car.prm, worlds.prm and price.prm;\n";
	std::cerr << "  escaves.prm, spots.prm and bunches.prm are loaded when present.\n";
}

bool NearlyEqual(double left, double right) {
	return std::fabs(left - right) < 1e-9;
}

} // namespace

int main(int argc, char **argv) {
	std::string data_directory;
	std::string scripts_directory = "scripts";

	for (int i = 1; i < argc; ++i) {
		const std::string argument = argv[i];
		if (argument == "--data-dir" && i + 1 < argc) {
			data_directory = argv[++i];
		} else if (argument == "--scripts" && i + 1 < argc) {
			scripts_directory = argv[++i];
		} else if (argument == "--help" || argument == "-h") {
			PrintUsage();
			return 0;
		} else {
			PrintUsage();
			return 2;
		}
	}

	if (data_directory.empty()) {
		PrintUsage();
		return 2;
	}

	using namespace vangers::script;

	GameData data;
	std::string error;
	if (!data.LoadDirectory(data_directory, &error)) {
		std::cerr << "data load failed: " << error << '\n';
		return 1;
	}
	if (!data.SealTypes(&error)) {
		std::cerr << "type catalog seal failed: " << error << '\n';
		return 1;
	}

	std::cout << "items: " << data.Items().size() << ", mechs: " << data.Mechs().size()
			  << ", worlds: " << data.Worlds().size() << ", towns: " << data.Towns().size()
			  << ", passages: " << data.Passages().size() << '\n';
	if (!data.TypeCatalogError().empty()) {
		std::cerr << "type catalog: " << data.TypeCatalogError() << '\n';
	} else {
		std::cout << "types: items=" << data.Types().Count(TypeCategory::Item)
				  << ", mechs=" << data.Types().Count(TypeCategory::Mech)
				  << ", worlds=" << data.Types().Count(TypeCategory::World)
				  << ", towns=" << data.Types().Count(TypeCategory::Town)
				  << ", passages=" << data.Types().Count(TypeCategory::Passage)
				  << ", bunches=" << data.Types().Count(TypeCategory::Bunch) << '\n';
	}

	ScriptEngine engine;
	if (!engine.Initialize(&error)) {
		std::cerr << "engine init failed: " << error << '\n';
		return 1;
	}
	if (!data.RegisterLua(engine, &error)) {
		std::cerr << "data registration failed: " << error << '\n';
		return 1;
	}

	ScriptHost host(engine, scripts_directory);
	if (!host.Load("rules/items.lua", &error) || !host.Load("rules/mechs.lua", &error) ||
		!host.Load("rules/trade.lua", &error)) {
		std::cerr << "rule load failed: " << error << '\n';
		return 1;
	}

	int mismatches = 0;
	for (const ItemDefinition &item : data.Items()) {
		const int expected = item.size * std::max(1, item.count);
		double actual = 0;
		const std::string expression = "vangers.rules.items.stowage('" + item.name + "')";
		if (!engine.EvaluateNumber(expression, &actual, &error) || !NearlyEqual(actual, expected)) {
			std::cerr << "item mismatch: " << item.name << " lua=" << actual << " cpp=" << expected
					  << " " << error << '\n';
			++mismatches;
		}
	}

	for (const MechDefinition &mech : data.Mechs()) {
		const int expected = mech.max_armor + mech.max_energy + mech.max_oxigen;
		double actual = 0;
		const std::string expression = "vangers.rules.mechs.durability('" + mech.name + "')";
		if (!engine.EvaluateNumber(expression, &actual, &error) || !NearlyEqual(actual, expected)) {
			std::cerr << "mech mismatch: " << mech.name << " lua=" << actual << " cpp=" << expected
					  << " " << error << '\n';
			++mismatches;
		}
	}

	std::string shop_town;
	std::string shop_item;
	int shop_buy = 0;
	for (const auto &town : data.Prices()) {
		for (const auto &item : town.second) {
			if (item.second.buy <= 0) {
				continue;
			}
			if (shop_town.empty() || town.first < shop_town ||
				(town.first == shop_town && item.first < shop_item)) {
				shop_town = town.first;
				shop_item = item.first;
				shop_buy = item.second.buy;
			}
		}
	}

	for (const auto &town : data.Prices()) {
		for (const auto &item : town.second) {
			double buy = 0;
			double sell = 0;
			if (!engine.EvaluateNumber(
					"vangers.rules.trade.buy_price('" + town.first + "', '" + item.first + "')",
					&buy,
					&error
				) ||
				!engine.EvaluateNumber(
					"vangers.rules.trade.sell_price('" + town.first + "', '" + item.first + "')",
					&sell,
					&error
				) ||
				!NearlyEqual(buy, item.second.buy) || !NearlyEqual(sell, item.second.sell)) {
				std::cerr << "price mismatch: " << town.first << "/" << item.first << " lua=" << buy
						  << "/" << sell << " cpp=" << item.second.buy << "/" << item.second.sell
						  << " " << error << '\n';
				++mismatches;
			}
		}
	}

	if (shop_buy > 0) {
		double total = 0;
		double can_buy_two = 0;
		double can_buy_three = 0;
		if (!engine.EvaluateNumber(
				"vangers.rules.trade.total('" + shop_town + "', '" + shop_item + "', 2)",
				&total,
				&error
			)) {
			std::cerr << "shop total failed: " << error << '\n';
			++mismatches;
		} else if (!NearlyEqual(total, shop_buy * 2.0)) {
			std::cerr << "shop total mismatch: lua=" << total << " cpp=" << shop_buy * 2 << '\n';
			++mismatches;
		}

		const std::string buy_two = "(vangers.rules.trade.can_buy(" + std::to_string(shop_buy * 2) +
									", '" + shop_town + "', '" + shop_item + "', 2) and 1 or 0)";
		const std::string buy_three = "(vangers.rules.trade.can_buy(" +
									  std::to_string(shop_buy * 2) + ", '" + shop_town + "', '" +
									  shop_item + "', 3) and 1 or 0)";
		if (!engine.EvaluateNumber(buy_two, &can_buy_two, &error) ||
			!engine.EvaluateNumber(buy_three, &can_buy_three, &error) ||
			!NearlyEqual(can_buy_two, 1.0) || !NearlyEqual(can_buy_three, 0.0)) {
			std::cerr << "shop affordability mismatch: " << error << '\n';
			++mismatches;
		}

		std::cout << "shop scenario: " << shop_town << "/" << shop_item << " total(2)=" << total
				  << '\n';
	}

	if (mismatches != 0) {
		std::cerr << "shadow mismatches: " << mismatches << '\n';
		return 1;
	}

	std::cout << "shadow rules: OK\n";
	engine.Shutdown();
	return 0;
}
