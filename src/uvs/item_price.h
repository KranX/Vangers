#ifndef VANGERS_UVS_ITEM_PRICE_H
#define VANGERS_UVS_ITEM_PRICE_H

#include <algorithm>
#include <optional>

namespace vangers::trade {

// Both prices are from the player's perspective, in whole credits.
struct ItemPrice {
	int buy;
	int sell;
};

// UVS draws once per shop list, not once per item.
inline ItemPrice shop_goods(ItemPrice base, int roll) {
	const int percent = 95 + roll;
	return {base.buy * percent / 100, base.sell * percent / 100};
}

inline int destination_resale(int base, unsigned age) {
	if (age == 0)
		return base * 2;
	// At 32 cycles even the largest positive 32-bit price has decayed to zero.
	// The age field is 16 bits; never shift by an unbounded saved value.
	if (age >= 32)
		return 0;
	return base / (1 << (age - 1));
}

inline int off_route_resale(int base, int producer_coefficient) {
	return base * producer_coefficient / 2;
}

inline ItemPrice apply_dominance(ItemPrice price, int dominance) {
	const double t = std::clamp(dominance, -100, 100) / 100.0;
	if (t > 0) {
		// Integer division before scaling is intentional, even for a negative spread.
		const int half_spread = (price.buy - price.sell) / 2;
		price.buy = static_cast<int>(price.buy - t * half_spread);
		price.sell = static_cast<int>(price.sell + t * half_spread);
	} else {
		price.buy = static_cast<int>(price.buy * (1.0 - t));
		price.sell = static_cast<int>(price.sell * (1.0 + t));
	}
	return price;
}

// A missing dominance (task token or network cargo) skips the resale cap.
// Zero dominance still applies the cap. Network stock bypasses this step entirely.
inline ItemPrice finalize_quote(ItemPrice price, std::optional<int> dominance, bool worthless) {
	if (worthless)
		return {0, 0};
	if (dominance) {
		price = apply_dominance(price, *dominance);
		price.sell = std::min(price.sell, price.buy);
	}
	return {price.buy == 0 ? 1 : price.buy, price.sell == 0 ? 1 : price.sell};
}

} // namespace vangers::trade

#endif
