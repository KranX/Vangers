#include "shop.h"

#include "trade_rules.h"

#include <limits>
#include <utility>

namespace vangers::core {
namespace {

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

} // namespace

Shop::Shop(std::string name): name_(std::move(name)) {}

bool Shop::AddItem(
	std::string item,
	ShopPrice price,
	int stock,
	int price_word,
	std::string *error
) {
	if (item.empty()) {
		return Fail(error, "shop item name is empty");
	}
	if (price.buy < 0 || price.sell < 0) {
		return Fail(error, "shop price is negative");
	}
	if (stock < -1) {
		return Fail(error, "shop stock is invalid");
	}
	if (price_word < -1) {
		return Fail(error, "shop price word is invalid");
	}
	if (items_.find(item) != items_.end()) {
		return Fail(error, "duplicate shop item: " + item);
	}

	ShopItem shop_item;
	shop_item.price = price;
	shop_item.stock = stock;
	shop_item.price_word = price_word;
	items_.emplace(std::move(item), shop_item);
	return true;
}

bool Shop::AddMech(
	std::string mech,
	ShopPrice price,
	int stock,
	int variant,
	std::string *error
) {
	if (mech.empty()) {
		return Fail(error, "shop mech name is empty");
	}
	if (price.buy < 0 || price.sell < 0) {
		return Fail(error, "shop mech price is negative");
	}
	if (stock < -1) {
		return Fail(error, "shop mech stock is invalid");
	}
	if (variant < 0 || variant > 3) {
		return Fail(error, "shop mech variant is invalid");
	}
	if (mechs_.find(mech) != mechs_.end()) {
		return Fail(error, "duplicate shop mech: " + mech);
	}

	ShopMech shop_mech;
	shop_mech.price = price;
	shop_mech.stock = stock;
	shop_mech.variant = variant;
	mechs_.emplace(std::move(mech), shop_mech);
	return true;
}

bool Shop::SetStock(std::string_view item, int stock, std::string *error) {
	if (stock < -1) {
		return Fail(error, "shop stock is invalid");
	}
	ShopItem *shop_item = FindItemMutable(item);
	if (shop_item == nullptr) {
		return Fail(error, "unknown shop item: " + std::string(item));
	}
	shop_item->stock = stock;
	return true;
}

bool Shop::SetMechStock(std::string_view mech, int stock, std::string *error) {
	if (stock < -1) {
		return Fail(error, "shop mech stock is invalid");
	}
	ShopMech *shop_mech = FindMechMutable(mech);
	if (shop_mech == nullptr) {
		return Fail(error, "unknown shop mech: " + std::string(mech));
	}
	shop_mech->stock = stock;
	return true;
}

bool Shop::SetTradePriceWord(std::string_view item, int price_word, std::string *error) {
	if (price_word < -1) {
		return Fail(error, "trade price word is invalid");
	}
	ShopItem *shop_item = FindItemMutable(item);
	if (shop_item == nullptr) {
		return Fail(error, "unknown shop item: " + std::string(item));
	}
	shop_item->trade_price_word = price_word;
	return true;
}

bool Shop::SetDemanded(std::string_view item, bool demanded, std::string *error) {
	ShopItem *shop_item = FindItemMutable(item);
	if (shop_item == nullptr) {
		return Fail(error, "unknown shop item: " + std::string(item));
	}
	shop_item->demanded = demanded;
	return true;
}

const ShopItem *Shop::FindItem(std::string_view item) const {
	const auto found = items_.find(std::string(item));
	return found == items_.end() ? nullptr : &found->second;
}

const ShopMech *Shop::FindMech(std::string_view mech) const {
	const auto found = mechs_.find(std::string(mech));
	return found == mechs_.end() ? nullptr : &found->second;
}

ShopItem *Shop::FindItemMutable(std::string_view item) {
	const auto found = items_.find(std::string(item));
	return found == items_.end() ? nullptr : &found->second;
}

ShopMech *Shop::FindMechMutable(std::string_view mech) {
	const auto found = mechs_.find(std::string(mech));
	return found == mechs_.end() ? nullptr : &found->second;
}

void Shop::SetCycleStage(int stage) {
	cycle_stage_ = stage % 3;
	if (cycle_stage_ < 0) {
		cycle_stage_ += 3;
	}
}

int Shop::BuyPrice(std::string_view item) const {
	const ShopItem *shop_item = FindItem(item);
	return shop_item == nullptr ? 0 : shop_item->price.buy;
}

int Shop::SellingPrice(std::string_view item) const {
	const ShopItem *shop_item = FindItem(item);
	if (shop_item == nullptr) {
		return 0;
	}

	if (shop_item->demanded) {
		// Legacy Pgood branch: a town that demands a good pays double base.
		return shop_item->price.sell * 2;
	}
	if (shop_item->trade_price_word >= 0) {
		return SellPrice(
			shop_item->price.sell, TradeCoef(shop_item->trade_price_word, cycle_stage_)
		);
	}

	const int coef = shop_item->price_word < 0 ? kDefaultTradeCoef
											   : TradeCoef(shop_item->price_word, cycle_stage_);
	return SellPrice(shop_item->price.sell, coef);
}

bool Shop::Buy(
	std::string_view item,
	int count,
	int *credits,
	Inventory *inventory,
	std::string *error
) {
	if (count <= 0) {
		return Fail(error, "shop count must be positive");
	}
	if (credits == nullptr || inventory == nullptr) {
		return Fail(error, "shop transaction has no target");
	}

	ShopItem *shop_item = FindItemMutable(item);
	if (shop_item == nullptr) {
		return Fail(error, "unknown shop item: " + std::string(item));
	}

	const long long total =
		static_cast<long long>(shop_item->price.buy) * static_cast<long long>(count);
	if (static_cast<long long>(*credits) < total) {
		return Fail(error, "insufficient credits");
	}
	if (shop_item->stock >= 0 && shop_item->stock < count) {
		return Fail(error, "item is out of stock");
	}

	*credits -= static_cast<int>(total);
	if (shop_item->stock >= 0) {
		shop_item->stock -= count;
	}
	inventory->Add(item, count, error);
	return true;
}

bool Shop::Sell(
	std::string_view item,
	int count,
	int *credits,
	Inventory *inventory,
	std::string *error
) {
	if (count <= 0) {
		return Fail(error, "shop count must be positive");
	}
	if (credits == nullptr || inventory == nullptr) {
		return Fail(error, "shop transaction has no target");
	}

	ShopItem *shop_item = FindItemMutable(item);
	if (shop_item == nullptr) {
		return Fail(error, "unknown shop item: " + std::string(item));
	}

	if (inventory->Count(item) < count) {
		return Fail(error, "not enough items to sell");
	}

	const int unit_price = SellingPrice(item);
	const long long total = static_cast<long long>(unit_price) * static_cast<long long>(count);
	const long long max_credits = std::numeric_limits<int>::max();
	if (*credits < 0 || total > max_credits - *credits) {
		return Fail(error, "credit overflow");
	}

	inventory->Remove(item, count, error);
	if (shop_item->stock >= 0) {
		shop_item->stock += count;
	}
	*credits += static_cast<int>(total);
	return true;
}

bool Shop::BuyMech(
	std::string_view mech,
	int *credits,
	std::string *current_mech,
	std::string *error
) {
	if (credits == nullptr || current_mech == nullptr) {
		return Fail(error, "mech transaction has no target");
	}

	ShopMech *shop_mech = FindMechMutable(mech);
	if (shop_mech == nullptr) {
		return Fail(error, "unknown shop mech: " + std::string(mech));
	}
	if (shop_mech->price.buy <= 0) {
		return Fail(error, "shop mech has no valid price");
	}
	if (static_cast<long long>(*credits) < static_cast<long long>(shop_mech->price.buy)) {
		return Fail(error, "insufficient credits");
	}
	if (shop_mech->stock == 0) {
		return Fail(error, "mech is out of stock");
	}

	*credits -= shop_mech->price.buy;
	if (shop_mech->stock > 0) {
		--shop_mech->stock;
	}
	*current_mech = std::string(mech);
	return true;
}

bool Shop::SellMech(
	std::string_view mech,
	int *credits,
	std::string *current_mech,
	std::string *error
) {
	if (credits == nullptr || current_mech == nullptr) {
		return Fail(error, "mech transaction has no target");
	}
	if (current_mech->empty() || *current_mech != mech) {
		return Fail(error, "the actor does not own this mech");
	}

	ShopMech *shop_mech = FindMechMutable(mech);
	if (shop_mech == nullptr) {
		return Fail(error, "shop does not buy this mech: " + std::string(mech));
	}
	if (shop_mech->price.sell < 0) {
		return Fail(error, "shop mech has an invalid sell price");
	}

	const long long new_credits =
		static_cast<long long>(*credits) + static_cast<long long>(shop_mech->price.sell);
	if (new_credits < 0 || new_credits > std::numeric_limits<int>::max()) {
		return Fail(error, "credit total is out of range");
	}

	if (shop_mech->stock >= 0) {
		++shop_mech->stock;
	}
	*credits = static_cast<int>(new_credits);
	current_mech->clear();
	return true;
}

} // namespace vangers::core
