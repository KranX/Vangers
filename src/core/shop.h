#ifndef VANGERS_CORE_SHOP_H
#define VANGERS_CORE_SHOP_H

#include "inventory.h"

#include <map>
#include <string>
#include <string_view>

namespace vangers::core {

struct ShopPrice {
	int buy = 0;
	int sell = 0;
};

struct ShopItem {
	ShopPrice price;
	int stock = 0;			   // -1 means unlimited
	int price_word = -1;	   // local shop price word, -1 means default
	int trade_price_word = -1; // global trade price word, -1 means no trade
	bool demanded = false;
};

// Mech assortment entry. The renderer-free model keeps one variant per name;
// `variant` mirrors the legacy constructor variant (0..3) and is informational
// outside constructor mechs.
struct ShopMech {
	ShopPrice price;
	int stock = 0; // -1 means unlimited
	int variant = 0;
};

// Renderer-free shop model extracted from the legacy uvsShop/uvsEscave
// economy. Prices come from price.prm, stock is explicit and all operations
// validate before changing state.
class Shop {
  public:
	explicit Shop(std::string name);

	const std::string &Name() const noexcept {
		return name_;
	}

	bool AddItem(
		std::string item,
		ShopPrice price,
		int stock,
		int price_word = -1,
		std::string *error = nullptr
	);
	bool AddMech(
		std::string mech,
		ShopPrice price,
		int stock,
		int variant = 0,
		std::string *error = nullptr
	);
	bool SetStock(std::string_view item, int stock, std::string *error = nullptr);
	bool SetMechStock(std::string_view mech, int stock, std::string *error = nullptr);
	bool SetTradePriceWord(std::string_view item, int price_word, std::string *error = nullptr);
	bool SetDemanded(std::string_view item, bool demanded, std::string *error = nullptr);

	const std::map<std::string, ShopItem> &Items() const noexcept {
		return items_;
	}
	const std::map<std::string, ShopMech> &Mechs() const noexcept {
		return mechs_;
	}
	const ShopItem *FindItem(std::string_view item) const;
	const ShopMech *FindMech(std::string_view mech) const;

	void SetCycleStage(int stage);
	int CycleStage() const noexcept {
		return cycle_stage_;
	}

	int BuyPrice(std::string_view item) const;
	int SellingPrice(std::string_view item) const;

	bool
	Buy(std::string_view item,
		int count,
		int *credits,
		Inventory *inventory,
		std::string *error = nullptr);
	bool Sell(
		std::string_view item,
		int count,
		int *credits,
		Inventory *inventory,
		std::string *error = nullptr
	);

	// Mech trade swaps the actor's single current mech. A successful buy
	// overwrites `current_mech`; a successful sell clears it. The headless
	// model does not keep a list of previously owned mechs.
	bool BuyMech(
		std::string_view mech,
		int *credits,
		std::string *current_mech,
		std::string *error = nullptr
	);
	bool SellMech(
		std::string_view mech,
		int *credits,
		std::string *current_mech,
		std::string *error = nullptr
	);

  private:
	ShopItem *FindItemMutable(std::string_view item);
	ShopMech *FindMechMutable(std::string_view mech);

	std::string name_;
	std::map<std::string, ShopItem> items_;
	std::map<std::string, ShopMech> mechs_;
	int cycle_stage_ = 0;
};

} // namespace vangers::core

#endif // VANGERS_CORE_SHOP_H
