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
uvsMechosType *g_mechs[1] = {nullptr};

namespace vangers::legacy {
LegacyRuntime &runtime() {
	static LegacyRuntime state;
	return state;
}
} // namespace vangers::legacy

uvsItemType **&uvsItemTable = vangers::legacy::item_table();
uvsMechosType **&uvsMechosTable = vangers::legacy::mechos_table();
int &MAX_ITEM_TYPE = vangers::legacy::max_item_type();
int &MAX_MECHOS_TYPE = vangers::legacy::max_mechos_type();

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
	uvsItemTable = g_items;
	uvsMechosTable = g_mechs;
	MAX_ITEM_TYPE = 3;
	MAX_MECHOS_TYPE = 1;
	using vangers::uvs::BuyMech;
	using vangers::uvs::CreateShopItems;
	using vangers::uvs::RestockItems;
	using vangers::uvs::RestockMechs;
	using vangers::uvs::RestockResult;
	using vangers::uvs::SellItems;
	using vangers::uvs::SellMech;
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

	// Live mech trade keeps one current mech and trades the old one back.
	uvsActInt *shop_mechs = nullptr;
	uvsActInt *player_mechs = nullptr;
	Append(shop_mechs, 0, 1000, 300, 5, 6);
	error.clear();
	Check(BuyMech(shop_mechs, player_mechs, 0, 5000, &result, &error), "buy mech");
	Check(result.total_price == 1000, "mech buy total");
	Check(result.new_credits == 4000, "mech buy credits");
	Check(Count(shop_mechs) == 0, "mech leaves shop");
	Check(Count(player_mechs) == 1 && player_mechs->type == 0, "mech becomes current");

	error.clear();
	Check(!BuyMech(shop_mechs, player_mechs, 99, 5000, &result, &error), "buy unknown mech");
	Check(Count(player_mechs) == 1 && player_mechs->type == 0, "unknown mech keeps current");
	error.clear();
	Check(!BuyMech(shop_mechs, player_mechs, 0, 5000, &result, &error), "buy missing mech");
	Check(Count(player_mechs) == 1, "missing mech keeps current");

	// A second purchase trades the current mech back and installs the new one.
	Append(shop_mechs, 1, 2000, 500, 7, 8);
	error.clear();
	Check(BuyMech(shop_mechs, player_mechs, 1, 5000, &result, &error), "trade mech");
	Check(result.new_credits == 3000, "trade mech credits");
	Check(Count(player_mechs) == 1 && player_mechs->type == 1, "traded-in mech replaced");
	Check(Count(shop_mechs) == 1 && shop_mechs->type == 0, "old mech returned to shop");

	// Selling pays the current mech's sell price and installs a free raffa.
	error.clear();
	Check(SellMech(shop_mechs, player_mechs, 1, 2, 3000, &result, &error), "sell mech");
	Check(result.total_price == 500, "mech sell total");
	Check(result.new_credits == 3500, "mech sell credits");
	Check(Count(player_mechs) == 1 && player_mechs->type == 2, "raffa replacement installed");
	Check(player_mechs->price == 1 && player_mechs->sell_price == 1, "raffa is free");
	Check(Count(shop_mechs) == 2, "sold mech returned to shop");

	error.clear();
	Check(
		!SellMech(shop_mechs, player_mechs, 1, 2, 3500, &result, &error), "sell current mech only"
	);
	Check(Count(player_mechs) == 1 && player_mechs->type == 2, "failed sell keeps raffa");
	error.clear();
	Check(
		!SellMech(shop_mechs, player_mechs, 2, -1, 3500, &result, &error), "sell needs replacement"
	);
	Check(Count(player_mechs) == 1 && player_mechs->type == 2, "missing replacement keeps raffa");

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

	// Restock clones an existing assortment entry with its final price/params.
	Clear(shop);
	Clear(player);
	Append(shop, 100, 120, 45, 7, 9);
	RestockResult restock;
	error.clear();
	Check(RestockItems(shop, 0, 2, &restock, &error), "restock item");
	Check(restock.stock_before == 1, "restock initial stock");
	Check(restock.stock_after == 3, "restock final stock");
	Check(Count(shop) == 3, "restock adds entries");
	int restocked = 0;
	for (uvsActInt *entry = shop; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->type == 100 && entry->price == 120 && entry->sell_price == 45 &&
			entry->param1 == 7 && entry->param2 == 9) {
			++restocked;
		}
	}
	Check(restocked == 3, "restock preserves price and params");

	error.clear();
	Check(!RestockItems(shop, 99, 1, &restock, &error), "restock rejects unknown item");
	error.clear();
	Check(!RestockItems(shop, 1, 1, &restock, &error), "restock requires offered item");
	error.clear();
	Check(!RestockItems(shop, 0, 0, &restock, &error), "restock rejects zero count");
	error.clear();
	Check(!RestockItems(shop, 0, 998, &restock, &error), "restock respects stock cap");
	Check(Count(shop) == 3, "failed restock keeps stock");

	// Assortment creation starts a new prepared entry for an unlisted type.
	Clear(shop);
	Clear(player);
	error.clear();
	Check(
		CreateShopItems(shop, 0, 100, 2, 150, 60, 7, 9, &restock, &error), "create assortment item"
	);
	Check(restock.stock_before == 0, "assortment initial stock");
	Check(restock.stock_after == 2, "assortment final stock");
	Check(Count(shop) == 2, "assortment adds entries");
	int assorted = 0;
	for (uvsActInt *entry = shop; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->type == 100 && entry->price == 150 && entry->sell_price == 60 &&
			entry->param1 == 7 && entry->param2 == 9) {
			++assorted;
		}
	}
	Check(assorted == 2, "assortment preserves price and params");
	error.clear();
	Check(
		!CreateShopItems(shop, 0, -1, 1, 150, 60, 7, 9, &restock, &error),
		"assortment rejects bad ActInt type"
	);
	error.clear();
	Check(
		!CreateShopItems(shop, 0, 100, 1, -1, 0, 7, 9, &restock, &error),
		"assortment rejects negative price"
	);
	error.clear();
	Check(
		!CreateShopItems(shop, 0, 100, 1, 10, 20, 7, 9, &restock, &error),
		"assortment rejects sell above buy"
	);
	error.clear();
	Check(
		!CreateShopItems(shop, 0, 100, 0, 150, 60, 7, 9, &restock, &error),
		"assortment rejects zero count"
	);
	error.clear();
	Check(
		!CreateShopItems(shop, 0, 100, 999, 150, 60, 7, 9, &restock, &error),
		"assortment respects stock cap"
	);
	Check(Count(shop) == 2, "failed assortment keeps stock");

	// Mech restock clones a prepared entry and keeps its price/params.
	Clear(shop_mechs);
	Clear(player_mechs);
	Append(shop_mechs, 1, 2000, 500, 7, 8);
	error.clear();
	Check(RestockMechs(shop_mechs, 1, 2, &restock, &error), "restock mech");
	Check(restock.stock_before == 1, "restock mech initial stock");
	Check(restock.stock_after == 3, "restock mech final stock");
	Check(Count(shop_mechs) == 3, "restock mech adds entries");
	int restocked_mechs = 0;
	for (uvsActInt *entry = shop_mechs; entry != nullptr;
		entry = static_cast<uvsActInt *>(entry->next)) {
		if (entry->type == 1 && entry->price == 2000 && entry->sell_price == 500 &&
			entry->param1 == 7 && entry->param2 == 8) {
			++restocked_mechs;
		}
	}
	Check(restocked_mechs == 3, "restock mech preserves price and params");

	error.clear();
	Check(!RestockMechs(shop_mechs, 99, 1, &restock, &error), "restock rejects unknown mech");
	error.clear();
	Check(!RestockMechs(shop_mechs, 0, 1, &restock, &error), "restock requires offered mech");
	error.clear();
	Check(!RestockMechs(shop_mechs, 1, 0, &restock, &error), "restock rejects zero mech count");
	error.clear();
	Check(!RestockMechs(shop_mechs, 1, 998, &restock, &error), "restock mech stock cap");
	Check(Count(shop_mechs) == 3, "failed mech restock keeps stock");

	Clear(shop);
	Clear(player);
	Clear(shop_mechs);
	Clear(player_mechs);
	for (int i = 0; i < MAX_ITEM_TYPE; ++i) {
		delete g_items[i];
		g_items[i] = nullptr;
	}
	delete g_mechs[0];
	g_mechs[0] = nullptr;

	return failures == 0 ? 0 : 1;
}
