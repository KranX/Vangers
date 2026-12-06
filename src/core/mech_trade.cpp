#include "mech_trade.h"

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

} // namespace vangers::core
