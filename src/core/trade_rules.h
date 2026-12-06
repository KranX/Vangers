#ifndef VANGERS_CORE_TRADE_RULES_H
#define VANGERS_CORE_TRADE_RULES_H

#include <cstdint>

namespace vangers::core {

// The legacy shop stores a "price word" per item:
//
//   (RND(3) << 16) + RND(2)
//
// The low part selects a row of the price orientation table, the high part
// rotates the row by the current bunch stage. These are the exact values from
// the original uvsEscave/uvsSpot pricing code.
inline constexpr int kTradePriceTable[2][3] = {
	{1, 2, 3},
	{1, 3, 2},
};

// Default coefficient for an item that is not part of a town's trade list.
inline constexpr int kDefaultTradeCoef = 2;

int MakePriceWord(int high, int low);

// Legacy shop price word: draw RND(3), then RND(2) from the same legacy stream
// and pack them with MakePriceWord. The state changes exactly as two RND calls.
int RollPriceWord(std::uint32_t &legacy_state);

int TradeCoef(int price_word, int stage);
int StockQuantity(int random_offset);
int SellPrice(int base_sell_price, int coef);

} // namespace vangers::core

#endif // VANGERS_CORE_TRADE_RULES_H
