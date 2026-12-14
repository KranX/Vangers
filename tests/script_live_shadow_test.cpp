#include "core/shop.h"
#include "core/trade_rules.h"
#include "script/live_session.h"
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
	const bool ok = value == expected;
	if (!ok) {
		Check(false, expression, std::to_string(value) + " != " + std::to_string(expected));
	}
	return ok;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	std::string error;
	Check(session.Initialize(&error), "initialize live session", error);
	if (!session.IsInitialized()) {
		return 1;
	}

	ScriptHost rules(session.Engine(), TEST_SCRIPTS_DIR);
	Check(rules.Load("rules/trade.lua", &error), "load trade rules", error);

	core::ActorState player;
	player.id = 1;
	player.name = "Player";
	player.kind = "player";
	player.world = "TestWorld";
	player.town = "TestTown";
	player.credits = 200;
	player.armor = 100;
	Check(player.inventory.Add("TEST_GUN", 2, &error), "player inventory", error);
	session.SetActors({player}, &error);

	LiveShop shop;
	shop.open = true;
	shop.town = "TestTown";
	shop.stage = 2;
	shop.items.push_back(LiveShopItem{"TEST_GUN", 100, 40, 7, 9});
	shop.items[0].stock = 3;
	shop.mechs.push_back(LiveShopMech{"TEST_MECH", 5, 1000, 400, 0, 1, 2, false});
	shop.owned_mechs.push_back(LiveShopMech{"TEST_MECH_OLD", 5, 1, 250, 0, 1, 2, true});
	session.SetShop(shop);
	Check(session.Tick(1, &error), "tick live shadow", error);

	// The live snapshot is the oracle for the Lua shadow rules.
	const LiveShop &live = session.Shop();
	Check(live.open && live.items.size() == 1 && live.mechs.size() == 1, "live shop shape");
	Check(live.items.size() == 1 && live.items[0].stock == 3, "live shop stock");
	Check(live.stage == 2, "live shop stage");
	if (!live.open || live.items.size() != 1 || live.mechs.size() != 1 ||
		live.owned_mechs.empty()) {
		session.Shutdown();
		return 1;
	}
	const int item_price = live.items.empty() ? -1 : live.items[0].price;
	const int mech_price = live.mechs.empty() ? -1 : live.mechs[0].price;
	const int owned_sell = live.owned_mechs.empty() ? -1 : live.owned_mechs[0].sell_price;

	core::Shop oracle("TestTown");
	Check(
		oracle.AddItem(
			"TEST_GUN", core::ShopPrice{item_price, live.items[0].sell_price}, -1, -1, &error
		),
		"oracle item",
		error
	);
	Check(oracle.BuyPrice("TEST_GUN") == item_price, "oracle item price");

	Check(
		NumberIs(
			session.Engine(),
			"vangers.rules.trade.live_item_stock(vangers.world.shop(), 'TEST_GUN')",
			3
		),
		"live stock shadow"
	);

	const int stage_word = vangers::core::MakePriceWord(0, 1);
	const int stage_coef = vangers::core::TradeCoef(stage_word, 2);
	Check(
		NumberIs(
			session.Engine(),
			"vangers.rules.trade.live_coef(vangers.world.shop(), " + std::to_string(stage_word) +
				")",
			stage_coef
		),
		"live stage coef shadow"
	);

	const int expected_total = oracle.BuyPrice("TEST_GUN") * 2;
	Check(
		NumberIs(
			session.Engine(),
			"vangers.rules.trade.live_item_total(vangers.world.shop(), 2)",
			expected_total
		),
		"live item total shadow"
	);
	Check(
		NumberIs(
			session.Engine(),
			"(vangers.rules.trade.live_can_buy(200, vangers.world.shop(), 2) and 1 or 0)",
			1
		),
		"live affordable shadow"
	);
	Check(
		NumberIs(
			session.Engine(),
			"(vangers.rules.trade.live_can_buy(199, vangers.world.shop(), 2) and 1 or 0)",
			0
		),
		"live unaffordable shadow"
	);
	Check(
		NumberIs(
			session.Engine(),
			"vangers.rules.trade.live_mech_net(vangers.world.shop())",
			mech_price - owned_sell
		),
		"live mech net shadow"
	);

	// Snapshot values used by the rules match the C++ actor state verbatim.
	Check(
		NumberIs(session.Engine(), "vangers.world.get(1).credits", player.credits), "live credits"
	);
	Check(NumberIs(session.Engine(), "vangers.world.get(1).armor", player.armor), "live armor");
	Check(
		NumberIs(session.Engine(), "vangers.world.get(1).inventory.TEST_GUN", 2), "live inventory"
	);

	// The data-based rule still agrees with the fixture price table.
	double buy = 0;
	Check(
		session.Engine().EvaluateNumber(
			"vangers.rules.trade.buy_price('TestTown', 'TEST_GUN')", &buy, &error
		),
		"live data buy price",
		error
	);
	Check(buy == 100, "live data buy price value", std::to_string(buy));

	// The shop revision changes when prepared lists change, so scripts can
	// detect a stale snapshot after a manual or script trade.
	double revision_before = 0;
	double revision_same = 0;
	double revision_after = 0;
	Check(
		session.Engine().EvaluateNumber("vangers.world.shop().revision", &revision_before, &error),
		"shop revision",
		error
	);
	Check(revision_before != 0.0, "shop revision is nonzero");
	LiveShop unchanged = session.Shop();
	session.SetShop(unchanged);
	Check(
		session.Engine().EvaluateNumber("vangers.world.shop().revision", &revision_same, &error),
		"shop revision same",
		error
	);
	Check(revision_same == revision_before, "shop revision is stable");
	LiveShop changed = session.Shop();
	changed.items[0].price += 1;
	session.SetShop(changed);
	Check(
		session.Engine().EvaluateNumber("vangers.world.shop().revision", &revision_after, &error),
		"shop revision changed",
		error
	);
	Check(revision_after != revision_before, "shop revision detects changes");

	session.Shutdown();
	return failures == 0 ? 0 : 1;
}
