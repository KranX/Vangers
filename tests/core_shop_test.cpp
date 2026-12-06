#include "core/inventory.h"
#include "core/mech_trade.h"
#include "core/rng.h"
#include "core/shop.h"
#include "core/trade_rules.h"

#include <iostream>
#include <map>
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

} // namespace

int main() {
	using namespace vangers::core;

	// Exact values from the legacy uvsPriceList and ItemCoef implementations.
	Check(MakePriceWord(0, 0) == 0, "price word 0");
	Check(MakePriceWord(2, 1) == (2 << 16) + 1, "price word high/low");

	std::uint32_t roll_state = 123456789u;
	std::uint32_t reference_state = roll_state;
	const int roll_high = static_cast<int>(LegacyRandom(reference_state, 3));
	const int roll_low = static_cast<int>(LegacyRandom(reference_state, 2));
	Check(
		RollPriceWord(roll_state) == MakePriceWord(roll_high, roll_low),
		"roll price word"
	);
	Check(roll_state == reference_state, "roll price word advances twice");

	Check(TradeCoef(MakePriceWord(0, 0), 0) == 1, "coef row0 stage0");
	Check(TradeCoef(MakePriceWord(0, 0), 1) == 2, "coef row0 stage1");
	Check(TradeCoef(MakePriceWord(0, 0), 2) == 3, "coef row0 stage2");
	Check(TradeCoef(MakePriceWord(0, 1), 0) == 1, "coef row1 stage0");
	Check(TradeCoef(MakePriceWord(0, 1), 1) == 3, "coef row1 stage1");
	Check(TradeCoef(MakePriceWord(0, 1), 2) == 2, "coef row1 stage2");
	Check(TradeCoef(MakePriceWord(1, 0), 0) == 2, "coef rotated row0");
	Check(TradeCoef(MakePriceWord(2, 0), 2) == 2, "coef wrapped stage");

	Check(StockQuantity(0) == 8, "stock minimum");
	Check(StockQuantity(4) == 12, "stock maximum");
	Check(SellPrice(50, 2) == 50, "sell default coef");
	Check(SellPrice(51, 1) == 25, "sell truncation");
	Check(SellPrice(51, 3) == 76, "sell triple");

	Shop shop("TestTown");
	std::string error;
	Check(
		shop.AddItem("TEST_GUN", ShopPrice{100, 50}, 3, MakePriceWord(0, 0), &error),
		"add shop item",
		error
	);
	Check(shop.BuyPrice("TEST_GUN") == 100, "buy price");
	Check(shop.SellingPrice("TEST_GUN") == 25, "sell price stage 0");
	shop.SetCycleStage(1);
	Check(shop.SellingPrice("TEST_GUN") == 50, "sell price stage 1");

	Inventory inventory;
	int credits = 250;
	error.clear();
	Check(shop.Buy("TEST_GUN", 2, &credits, &inventory, &error), "buy two", error);
	Check(credits == 50, "credits after buy", std::to_string(credits));
	Check(inventory.Count("TEST_GUN") == 2, "inventory after buy");
	const ShopItem *gun = shop.FindItem("TEST_GUN");
	Check(gun != nullptr && gun->stock == 1, "stock after buy");

	error.clear();
	int rich = 1000;
	Check(!shop.Buy("TEST_GUN", 2, &rich, &inventory, &error), "stock limit");
	Check(error.find("stock") != std::string::npos, "stock error", error);
	Check(rich == 1000, "credits unchanged after stock error");
	Check(inventory.Count("TEST_GUN") == 2, "inventory unchanged after stock error");

	error.clear();
	Check(shop.Sell("TEST_GUN", 1, &credits, &inventory, &error), "sell one", error);
	Check(credits == 100, "credits after sell", std::to_string(credits));
	Check(inventory.Count("TEST_GUN") == 1, "inventory after sell");
	Check(gun != nullptr && gun->stock == 2, "stock after sell");

	error.clear();
	Check(!shop.Sell("TEST_GUN", 2, &credits, &inventory, &error), "sell missing item");
	Check(error.find("enough") != std::string::npos, "sell error", error);

	Shop unlimited("Unlimited");
	Check(unlimited.AddItem("ORE", ShopPrice{10, 5}, -1, -1, &error), "unlimited item", error);
	credits = 20;
	inventory.Clear();
	Check(unlimited.Buy("ORE", 2, &credits, &inventory, &error), "unlimited buy", error);
	Check(unlimited.FindItem("ORE")->stock == -1, "unlimited stock stays");
	Check(inventory.Count("ORE") == 2, "unlimited inventory");

	error.clear();
	Check(!shop.Buy("MISSING", 1, &credits, &inventory, &error), "unknown item buy");
	Check(error.find("unknown") != std::string::npos, "unknown item error", error);

	// Mech trade uses the same validate-then-mutate rules. The actor has one
	// current mech; buying replaces it and selling clears it.
	Shop mech_shop("MechTown");
	Check(
		mech_shop.AddMech("TEST_MECH", ShopPrice{1000, 400}, 2, 0, &error),
		"add shop mech",
		error
	);
	Check(
		!mech_shop.AddMech("TEST_MECH", ShopPrice{1, 1}, 1, 0, &error),
		"duplicate shop mech"
	);
	std::string current_mech;
	credits = 1500;
	error.clear();
	Check(mech_shop.BuyMech("TEST_MECH", &credits, &current_mech, &error), "buy mech", error);
	Check(credits == 500, "credits after mech buy", std::to_string(credits));
	Check(current_mech == "TEST_MECH", "current mech after buy");
	Check(mech_shop.FindMech("TEST_MECH")->stock == 1, "mech stock after buy");

	error.clear();
	Check(
		!mech_shop.BuyMech("TEST_MECH", &credits, &current_mech, &error),
		"mech buy needs credits"
	);
	Check(credits == 500, "failed mech buy keeps credits");
	Check(current_mech == "TEST_MECH", "failed mech buy keeps current mech");
	Check(mech_shop.FindMech("TEST_MECH")->stock == 1, "failed mech buy keeps stock");

	error.clear();
	Check(mech_shop.SellMech("TEST_MECH", &credits, &current_mech, &error), "sell mech", error);
	Check(credits == 900, "credits after mech sell", std::to_string(credits));
	Check(current_mech.empty(), "current mech cleared after sell");
	Check(mech_shop.FindMech("TEST_MECH")->stock == 2, "mech stock after sell");

	error.clear();
	Check(
		!mech_shop.SellMech("TEST_MECH", &credits, &current_mech, &error),
		"sell mech needs ownership"
	);
	Check(error.find("own") != std::string::npos, "mech ownership error", error);
	Check(credits == 900, "failed mech sell keeps credits");
	error.clear();
	current_mech = "OTHER_MECH";
	Check(
		!mech_shop.SellMech("TEST_MECH", &credits, &current_mech, &error),
		"sell wrong mech"
	);
	Check(current_mech == "OTHER_MECH", "failed wrong-mech sell keeps mech");
	error.clear();
	Check(!mech_shop.BuyMech("MISSING", &credits, &current_mech, &error), "unknown mech buy");
	Check(error.find("unknown") != std::string::npos, "unknown mech error", error);
	Check(!mech_shop.AddMech("", ShopPrice{1, 1}, 1, 0, &error), "empty mech name");
	Check(!mech_shop.AddMech("BAD", ShopPrice{1, 1}, 1, 4, &error), "bad mech variant");
	Check(!mech_shop.SetMechStock("TEST_MECH", -2, &error), "bad mech stock");
	Check(!mech_shop.SetMechStock("MISSING", 1, &error), "unknown mech stock");

	Shop limited_mech("LimitedMech");
	Check(
		limited_mech.AddMech("ONLY", ShopPrice{10, 5}, 0, 1, &error), "zero stock mech", error
	);
	current_mech.clear();
	credits = 100;
	error.clear();
	Check(
		!limited_mech.BuyMech("ONLY", &credits, &current_mech, &error),
		"mech out of stock"
	);
	Check(credits == 100, "out of stock keeps credits");
	Check(current_mech.empty(), "out of stock keeps current mech");

	Shop traded("TradeTown");
	Check(traded.AddItem("TEST_AMMO", ShopPrice{5, 2}, 10, -1, &error), "traded item", error);
	Check(
		traded.SetTradePriceWord("TEST_AMMO", MakePriceWord(0, 0), &error),
		"trade price word",
		error
	);
	Check(traded.SellingPrice("TEST_AMMO") == 1, "trade coef stage 0");
	traded.SetCycleStage(1);
	Check(traded.SellingPrice("TEST_AMMO") == 2, "trade coef stage 1");
	traded.SetCycleStage(2);
	Check(traded.SellingPrice("TEST_AMMO") == 3, "trade coef stage 2");
	Check(traded.SetDemanded("TEST_AMMO", true, &error), "set demand", error);
	Check(traded.SellingPrice("TEST_AMMO") == 4, "demanded price");
	Check(traded.SetDemanded("TEST_AMMO", false, &error), "clear demand", error);
	Check(traded.SellingPrice("TEST_AMMO") == 3, "price after demand cleared");

	error.clear();
	Check(!traded.SetTradePriceWord("TEST_AMMO", -2, &error), "invalid trade price word");
	Check(error.find("price word") != std::string::npos, "invalid trade price word error", error);

	MechTradePrice mech = AdjustMechTradePrice(100, 50, 8, 10, 0, true);
	Check(mech.buy == 140, "mech cycle buy", std::to_string(mech.buy));
	Check(mech.sell == 45, "mech cycle sell", std::to_string(mech.sell));

	mech = AdjustMechTradePrice(100, 50, 8, 10, 100, true);
	Check(mech.buy == 92, "mech positive dominance buy", std::to_string(mech.buy));
	Check(mech.sell == 92, "mech positive dominance sell", std::to_string(mech.sell));

	mech = AdjustMechTradePrice(100, 50, 8, 10, -100, true);
	Check(mech.buy == 280, "mech negative dominance buy", std::to_string(mech.buy));
	Check(mech.sell == 0, "mech negative dominance sell", std::to_string(mech.sell));

	mech = AdjustMechTradePrice(101, 50, 1, 1, 100, false);
	Check(mech.buy == 75 && mech.sell == 75, "mech double half step");
	mech = AdjustMechTradePrice(101, 50, 1, 1, 100, false, true);
	Check(mech.buy == 76 && mech.sell == 75, "mech integer half step");

	mech = AdjustMechTradePrice(100, 50, 8, 10, 0, false);
	Check(mech.buy == 100 && mech.sell == 50, "mech without cycle");

	mech = AdjustMechTradePrice(100, 50, 8, 0, 0, true);
	Check(mech.buy == 100 && mech.sell == 50, "mech zero cycle max");

	inventory.Clear();
	Check(inventory.Empty(), "inventory starts empty");
	Check(inventory.Add("TEST_GUN", 2, &error), "inventory add", error);
	Check(inventory.Count("TEST_GUN") == 2, "inventory count");
	Check(inventory.Add("TEST_GUN", 1, &error), "inventory stack", error);
	Check(inventory.Count("TEST_GUN") == 3, "inventory stacked count");
	Check(inventory.Remove("TEST_GUN", 3, &error), "inventory remove", error);
	Check(inventory.Empty(), "inventory empty after remove");
	error.clear();
	Check(!inventory.Remove("TEST_GUN", 1, &error), "inventory remove missing");
	Check(error.find("enough") != std::string::npos, "inventory remove error", error);
	error.clear();
	Check(!inventory.Add("", 1, &error), "inventory empty name");
	Check(!inventory.Add("TEST_GUN", 0, &error), "inventory zero count");

	return failures == 0 ? 0 : 1;
}
