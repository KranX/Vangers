#ifndef VANGERS_CORE_TRADE_RULES_H
#define VANGERS_CORE_TRADE_RULES_H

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
int TradeCoef(int price_word, int stage);
int StockQuantity(int random_offset);
int SellPrice(int base_sell_price, int coef);

} // namespace vangers::core

#endif // VANGERS_CORE_TRADE_RULES_H
