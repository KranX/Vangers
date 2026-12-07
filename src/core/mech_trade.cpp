#include "mech_trade.h"

#include "gameplay_decisions.h"

namespace vangers::core {

MechTradePrice AdjustMechTradePrice(
	int base_buy,
	int base_sell,
	int cirt_q,
	int cirt_max,
	int dominance,
	bool apply_cycle,
	bool integer_dt
) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->adjust_mech_trade_price) {
		if (const auto price = decisions->adjust_mech_trade_price(
				base_buy,
				base_sell,
				cirt_q,
				cirt_max,
				dominance,
				apply_cycle,
				integer_dt
			)) {
			return *price;
		}
	}
	int buy = base_buy;
	int sell = base_sell;

	if (apply_cycle && cirt_max > 0) {
		buy = static_cast<int>((buy * 1.5 * cirt_q + buy * (cirt_max - cirt_q)) / cirt_max);
		sell = static_cast<int>((sell * cirt_q + sell * 0.5 * (cirt_max - cirt_q)) / cirt_max);
	}

	double t = static_cast<double>(dominance) / 100.0;
	if (t > 1.0) {
		t = 1.0;
	}
	if (t < -1.0) {
		t = -1.0;
	}

	if (t > 0.0) {
		const double dt = integer_dt ? static_cast<double>((buy - sell) / 2) : (buy - sell) / 2.0;
		buy = static_cast<int>(buy - t * dt);
		sell = static_cast<int>(sell + t * dt);
	} else {
		buy = static_cast<int>(buy * (1.0 - t));
		sell = static_cast<int>(sell * (1.0 + t));
	}

	MechTradePrice price;
	price.buy = buy;
	price.sell = sell;
	return price;
}

MechConstructorEncode EncodeMechosConstructor(
	int type,
	int first_constructor,
	int constructor,
	int base_price
) {
	MechConstructorEncode encode;
	encode.type = type;
	encode.price = base_price;
	if (type < first_constructor) {
		return encode;
	}
	const int packed = type - first_constructor;
	encode.type = first_constructor + (packed << 2) + constructor;
	encode.price = constructor == 3 ? base_price : 1;
	return encode;
}

MechTradePrice ClampMechTradePrice(int buy, int sell, bool dead_world) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->clamp_mech_trade_price) {
		if (const auto price = decisions->clamp_mech_trade_price(buy, sell, dead_world)) {
			return *price;
		}
	}
	MechTradePrice price;
	price.buy = buy;
	price.sell = sell > buy ? buy : sell;
	if (dead_world) {
		price.buy = 0;
		price.sell = 0;
	}
	return price;
}

} // namespace vangers::core
