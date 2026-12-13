#include "trade_rules.h"

#include "rng.h"

namespace vangers::core {
namespace {

int NormalizeStage(int stage) {
	int result = stage % 3;
	if (result < 0) {
		result += 3;
	}
	return result;
}

} // namespace

int MakePriceWord(int high, int low) {
	return (high << 16) + low;
}

int RollPriceWord(std::uint32_t &legacy_state) {
	const int high = static_cast<int>(LegacyRandom(legacy_state, 3));
	const int low = static_cast<int>(LegacyRandom(legacy_state, 2));
	return MakePriceWord(high, low);
}

int TradeCoef(int price_word, int stage) {
	// Generated price words always have a low part of 0 or 1. Clamp instead of
	// indexing out of bounds if a corrupt save contains anything else.
	const int raw_row = price_word & 0xFFFF;
	const int row = raw_row == 1 ? 1 : 0;
	const int offset = (price_word >> 16) & 0xFFFF;
	return kTradePriceTable[row][NormalizeStage(stage + offset)];
}

int StockQuantity(int random_offset) {
	// Legacy: 4 + RND(5) + 4, where random_offset is the RND(5) result.
	return 4 + random_offset + 4;
}

int SellPrice(int base_sell_price, int coef) {
	// Legacy integer arithmetic: sell_price *= coef; sell_price /= 2.
	return (base_sell_price * coef) / 2;
}

} // namespace vangers::core
