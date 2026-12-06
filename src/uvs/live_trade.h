#ifndef VANGERS_UVS_LIVE_TRADE_H
#define VANGERS_UVS_LIVE_TRADE_H

#include <string>

struct uvsActInt;

namespace vangers::uvs {

struct TradeResult {
	int total_price = 0;
	int new_credits = 0;
};

struct RestockResult {
	int stock_before = 0;
	int stock_after = 0;
};

// Applies a buy/sell transaction to prepared shop and player ActInt lists.
// The lists already contain the final prices computed by the legacy
// prepare_list_for_ActInt path; this helper only validates stock, credits and
// mech capacity before moving instances between the lists. Both lists are
// updated only after the whole transaction has been validated.
bool BuyItems(
	uvsActInt *&shop_items,
	uvsActInt *&player_items,
	int mech_type,
	int item_type,
	int count,
	int credits,
	TradeResult *result,
	std::string *error
);

bool SellItems(
	uvsActInt *&shop_items,
	uvsActInt *&player_items,
	int item_type,
	int count,
	int credits,
	TradeResult *result,
	std::string *error
);

// Adds `count` copies of an item already present in the prepared shop list.
// The existing entry supplies the final price, sell price and parameters; the
// operation is all-or-nothing and bounded by a total stock cap. It never
// creates an item that the legacy assortment did not already offer.
bool RestockItems(
	uvsActInt *&shop_items,
	int item_type,
	int count,
	RestockResult *result,
	std::string *error
);

// Creates `count` new prepared entries for an item type that the prepared
// shop list does not offer yet. The caller supplies the ActInt type, final
// prices, parameters and item-table type used for the stock cap.
bool CreateShopItems(
	uvsActInt *&shop_items,
	int item_type,
	int actint_type,
	int count,
	int price,
	int sell_price,
	int param1,
	int param2,
	RestockResult *result,
	std::string *error
);

// Adds `count` copies of a prepared mech entry. Like item restock, the source
// entry supplies the final price and parameters; the operation is atomic and
// bounded by the same total stock cap.
bool RestockMechs(
	uvsActInt *&shop_mechs,
	int mech_type,
	int count,
	RestockResult *result,
	std::string *error
);

// Live mech trade keeps the legacy single-current-mech invariant: the player
// list contains exactly one entry while the shop screen is open. Buying trades
// the current mech back to the shop without a credit refund and installs the
// purchased entry as the current mech. Selling sells the current mech and
// installs a free raffa replacement so closing the shop still produces a valid
// `Pmechos`.
bool BuyMech(
	uvsActInt *&shop_mechs,
	uvsActInt *&player_mechs,
	int mech_type,
	int credits,
	TradeResult *result,
	std::string *error
);

bool SellMech(
	uvsActInt *&shop_mechs,
	uvsActInt *&player_mechs,
	int mech_type,
	int replacement_type,
	int credits,
	TradeResult *result,
	std::string *error
);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_TRADE_H
