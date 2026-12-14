#ifndef VANGERS_UVS_ITEM_PRICE_H
#define VANGERS_UVS_ITEM_PRICE_H

namespace vangers::trade {

inline int destination_resale(int base, unsigned age) {
	if (age == 0)
		return base * 2;
	// At 32 cycles even the largest positive 32-bit price has decayed to zero.
	// The age field is 16 bits; never shift by an unbounded saved value.
	if (age >= 32)
		return 0;
	return base / (1 << (age - 1));
}

} // namespace vangers::trade

#endif
