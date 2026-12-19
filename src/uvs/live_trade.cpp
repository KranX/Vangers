#include "live_trade.h"

#include "live_inventory.h"

#include <iostream>

#include "univang.h"

#include <vector>

// Legacy actint type -> item type mapping. Defined in univang.cpp for the
// game; tests provide the same small mapping.
int ActInt_to_Item(int type);

namespace vangers::uvs {
namespace {

void LinkActInt(uvsActInt *&head, uvsActInt *entry) {
	entry->next = nullptr;
	if (head == nullptr) {
		head = entry;
		entry->prev = entry;
		return;
	}
	uvsActInt *tail = static_cast<uvsActInt *>(head->prev);
	tail->next = entry;
	entry->prev = tail;
	head->prev = entry;
}

void UnlinkActInt(uvsActInt *&head, uvsActInt *entry) {
	if (head == nullptr || entry == nullptr) {
		return;
	}
	uvsActInt *tail = static_cast<uvsActInt *>(head->prev);
	if (head == entry) {
		head = static_cast<uvsActInt *>(entry->next);
		if (head != nullptr) {
			head->prev = tail;
		}
	} else {
		if (entry->prev != nullptr) {
			entry->prev->next = entry->next;
		}
		if (entry->next != nullptr) {
			entry->next->prev = entry->prev;
		} else {
			head->prev = entry->prev;
		}
	}
	entry->next = nullptr;
	entry->prev = nullptr;
}

bool ValidItemType(int item_type) noexcept {
	return item_type >= 0 && item_type < vangers::legacy::max_item_type() && vangers::legacy::item_table() != nullptr &&
		   vangers::legacy::item_table()[item_type] != nullptr;
}

void CollectMatching(uvsActInt *head, int item_type, int count, std::vector<uvsActInt *> *matches) {
	matches->clear();
	for (uvsActInt *entry = head; entry != nullptr && static_cast<int>(matches->size()) < count;
		entry = static_cast<uvsActInt *>(entry->next)) {
		if (ActInt_to_Item(entry->type) == item_type) {
			matches->push_back(entry);
		}
	}
}

void CollectUsedSlots(uvsActInt *head, int used[4]) {
	used[0] = used[1] = used[2] = used[3] = 0;
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		const int item_type = ActInt_to_Item(entry->type);
		if (!ValidItemType(item_type)) {
			continue;
		}
		const int size = vangers::legacy::item_table()[item_type]->size;
		if (size >= 0 && size < 4) {
			++used[size];
		}
	}
}

uvsActInt *FindMech(uvsActInt *head, int mech_type) {
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->type == mech_type) {
			return entry;
		}
	}
	return nullptr;
}

int CountMechs(uvsActInt *head) {
	int count = 0;
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		++count;
	}
	return count;
}

bool BuyFits(int mech_type, uvsActInt *player_items, int item_size, int count) {
	if (mech_type < 0 || mech_type >= vangers::legacy::max_mechos_type() || vangers::legacy::mechos_table() == nullptr ||
		vangers::legacy::mechos_table()[mech_type] == nullptr) {
		return false;
	}
	int used[4];
	CollectUsedSlots(player_items, used);
	return FitsItemBox(vangers::legacy::mechos_table()[mech_type]->box, used, item_size, count);
}

} // namespace

bool BuyItems(
	uvsActInt *&shop_items,
	uvsActInt *&player_items,
	int mech_type,
	int item_type,
	int count,
	int credits,
	TradeResult *result,
	std::string *error
) {
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (!ValidItemType(item_type)) {
		if (error != nullptr) {
			*error = "unknown item type";
		}
		return false;
	}

	std::vector<uvsActInt *> matches;
	CollectMatching(shop_items, item_type, count, &matches);
	if (static_cast<int>(matches.size()) < count) {
		if (error != nullptr) {
			*error = "shop does not have enough items";
		}
		return false;
	}

	if (!BuyFits(mech_type, player_items, vangers::legacy::item_table()[item_type]->size, count)) {
		if (error != nullptr) {
			*error = "the live mech has no room for these items";
		}
		return false;
	}

	int total = 0;
	long long total_wide = 0;
	for (uvsActInt *entry : matches) {
		if (entry->price <= 0) {
			if (error != nullptr) {
				*error = "shop item has no valid price";
			}
			return false;
		}
		total_wide += entry->price;
	}
	if (total_wide > 2000000000LL) {
		if (error != nullptr) {
			*error = "shop price total is too large";
		}
		return false;
	}
	total = static_cast<int>(total_wide);
	if (credits < total) {
		if (error != nullptr) {
			*error = "not enough credits";
		}
		return false;
	}

	for (uvsActInt *entry : matches) {
		UnlinkActInt(shop_items, entry);
		LinkActInt(player_items, entry);
	}

	if (result != nullptr) {
		result->total_price = total;
		result->new_credits = credits - total;
	}
	return true;
}

bool SellItems(
	uvsActInt *&shop_items,
	uvsActInt *&player_items,
	int item_type,
	int count,
	int credits,
	TradeResult *result,
	std::string *error
) {
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (!ValidItemType(item_type)) {
		if (error != nullptr) {
			*error = "unknown item type";
		}
		return false;
	}

	std::vector<uvsActInt *> matches;
	CollectMatching(player_items, item_type, count, &matches);
	if (static_cast<int>(matches.size()) < count) {
		if (error != nullptr) {
			*error = "the player does not own enough items";
		}
		return false;
	}

	int total = 0;
	long long total_wide = 0;
	for (uvsActInt *entry : matches) {
		if (entry->sell_price < 0) {
			if (error != nullptr) {
				*error = "shop item has an invalid sell price";
			}
			return false;
		}
		total_wide += entry->sell_price;
	}
	if (total_wide > 2000000000LL) {
		if (error != nullptr) {
			*error = "sell price total is too large";
		}
		return false;
	}
	total = static_cast<int>(total_wide);
	const long long new_credits = static_cast<long long>(credits) + total;
	if (new_credits < 0 || new_credits > 2000000000LL) {
		if (error != nullptr) {
			*error = "credit total is out of range";
		}
		return false;
	}

	for (uvsActInt *entry : matches) {
		UnlinkActInt(player_items, entry);
		LinkActInt(shop_items, entry);
	}

	if (result != nullptr) {
		result->total_price = total;
		result->new_credits = static_cast<int>(new_credits);
	}
	return true;
}

bool RestockItems(
	uvsActInt *&shop_items,
	int item_type,
	int count,
	RestockResult *result,
	std::string *error
) {
	constexpr int kMaxShopStock = 1000;
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (!ValidItemType(item_type)) {
		if (error != nullptr) {
			*error = "unknown item type";
		}
		return false;
	}

	uvsActInt *source = nullptr;
	int stock = 0;
	for (uvsActInt *entry = shop_items; entry != nullptr;
		entry = static_cast<uvsActInt *>(entry->next)) {
		if (ActInt_to_Item(entry->type) == item_type) {
			if (source == nullptr) {
				source = entry;
			}
			++stock;
		}
	}
	if (source == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this item";
		}
		return false;
	}
	if (count > kMaxShopStock - stock) {
		if (error != nullptr) {
			*error = "shop stock limit is 1000";
		}
		return false;
	}

	for (int i = 0; i < count; ++i) {
		uvsActInt *copy = new uvsActInt;
		copy->pos_x = source->pos_x;
		copy->pos_y = source->pos_y;
		copy->type = source->type;
		copy->price = source->price;
		copy->sell_price = source->sell_price;
		copy->param1 = source->param1;
		copy->param2 = source->param2;
		LinkActInt(shop_items, copy);
	}

	if (result != nullptr) {
		result->stock_before = stock;
		result->stock_after = stock + count;
	}
	return true;
}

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
) {
	constexpr int kMaxShopStock = 1000;
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (actint_type < 0) {
		if (error != nullptr) {
			*error = "unknown ActInt item type";
		}
		return false;
	}
	if (price < 0 || sell_price < 0 || sell_price > price) {
		if (error != nullptr) {
			*error = "item prices are invalid";
		}
		return false;
	}

	int stock = 0;
	for (uvsActInt *entry = shop_items; entry != nullptr;
		entry = static_cast<uvsActInt *>(entry->next)) {
		if (ActInt_to_Item(entry->type) == item_type) {
			++stock;
		}
	}
	if (count > kMaxShopStock - stock) {
		if (error != nullptr) {
			*error = "shop stock limit is 1000";
		}
		return false;
	}

	for (int i = 0; i < count; ++i) {
		uvsActInt *entry = new uvsActInt;
		entry->pos_x = 0;
		entry->pos_y = 0;
		entry->type = actint_type;
		entry->price = price;
		entry->sell_price = sell_price;
		entry->param1 = param1;
		entry->param2 = param2;
		LinkActInt(shop_items, entry);
	}

	if (result != nullptr) {
		result->stock_before = stock;
		result->stock_after = stock + count;
	}
	return true;
}

bool RestockMechs(
	uvsActInt *&shop_mechs,
	int mech_type,
	int count,
	RestockResult *result,
	std::string *error
) {
	constexpr int kMaxShopStock = 1000;
	if (count <= 0) {
		if (error != nullptr) {
			*error = "mech count must be positive";
		}
		return false;
	}
	if (mech_type < 0) {
		if (error != nullptr) {
			*error = "unknown mech type";
		}
		return false;
	}

	uvsActInt *source = nullptr;
	int stock = 0;
	for (uvsActInt *entry = shop_mechs; entry != nullptr;
		entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->type == mech_type) {
			if (source == nullptr) {
				source = entry;
			}
			++stock;
		}
	}
	if (source == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech";
		}
		return false;
	}
	if (count > kMaxShopStock - stock) {
		if (error != nullptr) {
			*error = "shop stock limit is 1000";
		}
		return false;
	}

	for (int i = 0; i < count; ++i) {
		uvsActInt *copy = new uvsActInt;
		copy->pos_x = source->pos_x;
		copy->pos_y = source->pos_y;
		copy->type = source->type;
		copy->price = source->price;
		copy->sell_price = source->sell_price;
		copy->param1 = source->param1;
		copy->param2 = source->param2;
		LinkActInt(shop_mechs, copy);
	}

	if (result != nullptr) {
		result->stock_before = stock;
		result->stock_after = stock + count;
	}
	return true;
}

bool BuyMech(
	uvsActInt *&shop_mechs,
	uvsActInt *&player_mechs,
	int mech_type,
	int credits,
	TradeResult *result,
	std::string *error
) {
	if (mech_type < 0) {
		if (error != nullptr) {
			*error = "unknown mech type";
		}
		return false;
	}
	if (CountMechs(player_mechs) > 1) {
		if (error != nullptr) {
			*error = "the live player owns more than one mech";
		}
		return false;
	}

	uvsActInt *purchased = FindMech(shop_mechs, mech_type);
	if (purchased == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech";
		}
		return false;
	}
	if (purchased->price <= 0) {
		if (error != nullptr) {
			*error = "shop mech has no valid price";
		}
		return false;
	}
	if (credits < purchased->price) {
		if (error != nullptr) {
			*error = "not enough credits";
		}
		return false;
	}

	UnlinkActInt(shop_mechs, purchased);
	if (player_mechs != nullptr) {
		uvsActInt *traded_in = player_mechs;
		UnlinkActInt(player_mechs, traded_in);
		LinkActInt(shop_mechs, traded_in);
	}
	LinkActInt(player_mechs, purchased);
	player_mechs = purchased;

	if (result != nullptr) {
		result->total_price = purchased->price;
		result->new_credits = credits - purchased->price;
	}
	return true;
}

bool SellMech(
	uvsActInt *&shop_mechs,
	uvsActInt *&player_mechs,
	int mech_type,
	int replacement_type,
	int credits,
	TradeResult *result,
	std::string *error
) {
	if (mech_type < 0 || replacement_type < 0) {
		if (error != nullptr) {
			*error = "unknown mech type";
		}
		return false;
	}
	if (CountMechs(player_mechs) != 1 || player_mechs == nullptr) {
		if (error != nullptr) {
			*error = "the live player does not have exactly one mech";
		}
		return false;
	}
	if (player_mechs->type != mech_type) {
		if (error != nullptr) {
			*error = "the live player does not own this mech";
		}
		return false;
	}
	if (player_mechs->sell_price < 0) {
		if (error != nullptr) {
			*error = "shop mech has an invalid sell price";
		}
		return false;
	}

	const long long new_credits =
		static_cast<long long>(credits) + static_cast<long long>(player_mechs->sell_price);
	if (new_credits < 0 || new_credits > 2000000000LL) {
		if (error != nullptr) {
			*error = "credit total is out of range";
		}
		return false;
	}

	uvsActInt *sold = player_mechs;
	UnlinkActInt(player_mechs, sold);
	LinkActInt(shop_mechs, sold);

	uvsActInt *replacement = new uvsActInt;
	replacement->type = replacement_type;
	replacement->price = 1;
	replacement->sell_price = 1;
	replacement->param1 = sold->param1;
	replacement->param2 = sold->param2;
	LinkActInt(player_mechs, replacement);

	if (result != nullptr) {
		result->total_price = sold->sell_price;
		result->new_credits = static_cast<int>(new_credits);
	}
	return true;
}

} // namespace vangers::uvs
