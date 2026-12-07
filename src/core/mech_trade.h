#ifndef VANGERS_CORE_MECH_TRADE_H
#define VANGERS_CORE_MECH_TRADE_H

namespace vangers::core {

struct MechTradePrice {
	int buy = 0;
	int sell = 0;
};

// Applies the legacy mech price bracket:
//   buy  = (buy * 1.5 * cirtQ + buy * (cirtMax - cirtQ)) / cirtMax
//   sell = (sell * cirtQ + sell * 0.5 * (cirtMax - cirtQ)) / cirtMax
// then the clamped dominance adjustment. The caller keeps the legacy
// sell<=buy cap at its original point (after optional armor adjustment).
//
// apply_cycle is false for the uvsVanger path when the world has no escave;
// cirtQ/cirtMax are ignored in that case. cirtMax <= 0 also skips the bracket
// instead of dividing by zero.
//
// integer_dt preserves two legacy call sites that computed the dominance half
// step with integer division instead of 2.0.
MechTradePrice AdjustMechTradePrice(
	int base_buy,
	int base_sell,
	int cirt_q,
	int cirt_max,
	int dominance,
	bool apply_cycle,
	bool integer_dt = false
);

struct MechConstructorEncode {
	int type = 0;
	int price = 0;
};

// ActInt mech export packs the constructor index above the base type. Only
// constructor 3 keeps the base price; other constructors export price 1.
MechConstructorEncode EncodeMechosConstructor(
	int type,
	int first_constructor,
	int constructor,
	int base_price
);

// Legacy mech export: sell is capped by buy, and a dead world zeroes both.
MechTradePrice ClampMechTradePrice(int buy, int sell, bool dead_world);

// uvsShop::sellMechos status-mask branch: start at the first regular candidate
// whose status matches, then pick the highest-priced regular mech from that
// point to the end of the list. Returns -1 when nothing matches.
template <
	typename IsConstructor,
	typename Price,
	typename MatchesStatus>
int SelectStatusMechForSale(
	int count,
	IsConstructor is_constructor,
	Price price,
	MatchesStatus matches_status
) {
	int first = -1;
	for (int i = 0; i < count; ++i) {
		if (!is_constructor(i) && matches_status(i)) {
			first = i;
			break;
		}
	}
	if (first < 0) {
		return -1;
	}
	int best = first;
	for (int i = first; i < count; ++i) {
		if (!is_constructor(i) && price(i) > price(best)) {
			best = i;
		}
	}
	return best;
}

} // namespace vangers::core

#endif // VANGERS_CORE_MECH_TRADE_H
