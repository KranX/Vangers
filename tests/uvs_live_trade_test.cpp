#include <iostream>

#include "uvs/live_trade.h"
#include "uvs/univang.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

uvsItemType *MakeItem(const char *name, int size, int actint_type) {
	uvsItemType *item = new uvsItemType;
	item->name = new char[std::strlen(name) + 1];
	std::strcpy(item->name, name);
	item->size = size;
	item->SteelerTypeFull = actint_type;
	item->SteelerTypeEmpty = actint_type;
	return item;
}

uvsMechosType *MakeMech(const int box[4]) {
	uvsMechosType *mech = new uvsMechosType;
	for (int i = 0; i < 4; ++i) {
		mech->box[i] = box[i];
	}
	return mech;
}

int Count(uvsActInt *head) {
	int count = 0;
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		++count;
	}
	return count;
}

void Append(uvsActInt *&head, int type, int price, int sell_price, int param1 = 0, int param2 = 0) {
	uvsActInt *entry = new uvsActInt;
	entry->type = type;
	entry->price = price;
	entry->sell_price = sell_price;
	entry->param1 = param1;
	entry->param2 = param2;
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

void Clear(uvsActInt *&head) {
	while (head != nullptr) {
		uvsActInt *next = static_cast<uvsActInt *>(head->next);
		delete head;
		head = next;
	}
}

uvsActInt *Find(uvsActInt *head, int param1) {
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->param1 == param1) {
			return entry;
		}
	}
	return nullptr;
}

} // namespace

uvsItemType *g_items[3] = {nullptr, nullptr, nullptr};
uvsItemType **uvsItemTable = g_items;
uvsMechosType *g_mechs[1] = {nullptr};
uvsMechosType **uvsMechosTable = g_mechs;
int MAX_ITEM_TYPE = 3;
int MAX_MECHOS_TYPE = 1;

int ActInt_to_Item(int type) {
	for (int i = 0; i < MAX_ITEM_TYPE; ++i) {
		if (uvsItemTable[i] != nullptr && (uvsItemTable[i]->SteelerTypeEmpty == type ||
											  uvsItemTable[i]->SteelerTypeFull == type)) {
			return i;
		}
	}
	return -1;
}

int main() {
	using vangers::uvs::BuyItems;
	using vangers::uvs::SellItems;
	using vangers::uvs::TradeResult;

	g_items[0] = MakeItem("TEST_GUN", 0, 100);
	g_items[1] = MakeItem("TEST_AMMO", 1, 101);
	g_items[2] = MakeItem("TEST_BIG", 3, 102);
	const int box[4] = {2, 2, 2, 2};
	g_mechs[0] = MakeMech(box);

	std::string error;
	TradeResult result;

	// Buy two items, checking that prices and params move with the instances.
	uvsActInt *shop = nullptr;
	uvsActInt *player = nullptr;
	Append(shop, 100, 100, 40, 7, 9);
	Append(shop, 100, 150, 40, 8, 10);
	Check(BuyItems(shop, player, 0, 0, 2, 250, &result, &error), "buy two items");
	Check(result.total_price == 250, "buy total price");
	Check(result.new_credits == 0, "buy new credits");
	Check(Count(shop) == 0, "shop is empty after buy");
	Check(Count(player) == 2, "player has two items");
	Check(Find(player, 7) != nullptr, "first item param is preserved");
	Check(Find(player, 8) != nullptr, "second item param is preserved");

	// A failed buy must not move anything.
	Append(shop, 100, 100, 40);
	const int shop_before = Count(shop);
	const int player_before = Count(player);
	error.clear();
	Check(!BuyItems(shop, player, 0, 0, 2, 1000, &result, &error), "buy needs enough stock");
	Check(Count(shop) == shop_before, "failed buy keeps shop stock");
	Check(Count(player) == player_before, "failed buy keeps player inventory");

	error.clear();
	Check(!BuyItems(shop, player, 0, 0, 1, 99, &result, &error), "buy needs enough credits");
	Check(Count(shop) == shop_before, "credit failure keeps shop stock");
	Check(Count(player) == player_before, "credit failure keeps player inventory");

	// Capacity is checked before any item is moved.
	Clear(player);
	Append(shop, 100, 100, 40);
	const int tight_box[4] = {1, 0, 0, 0};
	delete g_mechs[0];
	g_mechs[0] = MakeMech(tight_box);
	Append(shop, 100, 100, 40);
	error.clear();
	Check(!BuyItems(shop, player, 0, 0, 2, 1000, &result, &error), "buy respects mech box");
	Check(Count(player) == 0, "capacity failure does not move items");
	Check(Count(shop) == 3, "capacity failure keeps shop stock");

	delete g_mechs[0];
	g_mechs[0] = MakeMech(box);

	// Unknown item types and bad counts are rejected.
	error.clear();
	Check(!BuyItems(shop, player, 0, 99, 1, 1000, &result, &error), "buy rejects unknown item");
	error.clear();
	Check(!BuyItems(shop, player, 0, 0, 0, 1000, &result, &error), "buy rejects zero count");

	// Sell moves an item to the shop and adds its sell price.
	Clear(shop);
	Clear(player);
	Append(player, 100, 100, 40, 11, 12);
	Append(player, 100, 100, 40, 13, 14);
	Check(SellItems(shop, player, 0, 1, 100, &result, &error), "sell one item");
	Check(result.total_price == 40, "sell total");
	Check(result.new_credits == 140, "sell new credits");
	Check(Count(player) == 1, "player keeps one item");
	Check(Count(shop) == 1, "shop receives one item");
	Check(Find(shop, 11) != nullptr || Find(shop, 13) != nullptr, "sold item moved to shop");

	error.clear();
	Check(!SellItems(shop, player, 0, 2, 140, &result, &error), "sell needs enough items");
	Check(Count(player) == 1, "failed sell keeps player inventory");
	Check(Count(shop) == 1, "failed sell keeps shop stock");

	// Zero sell price is allowed; a negative price is rejected.
	Clear(player);
	Append(player, 100, 100, 0);
	Check(SellItems(shop, player, 0, 1, 100, &result, &error), "sell zero price");
	Check(result.new_credits == 100, "zero price keeps credits");
	Clear(player);
	Append(player, 100, 100, -1);
	error.clear();
	Check(!SellItems(shop, player, 0, 1, 100, &result, &error), "sell rejects negative price");
	Check(Count(player) == 1, "negative price keeps player item");

	Clear(shop);
	Clear(player);
	for (int i = 0; i < MAX_ITEM_TYPE; ++i) {
		delete g_items[i];
		g_items[i] = nullptr;
	}
	delete g_mechs[0];
	g_mechs[0] = nullptr;

	return failures == 0 ? 0 : 1;
}
