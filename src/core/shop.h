#ifndef VANGERS_CORE_SHOP_H
#define VANGERS_CORE_SHOP_H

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
	bool SetStock(std::string_view item, int stock, std::string *error = nullptr);
	bool SetTradePriceWord(std::string_view item, int price_word, std::string *error = nullptr);
	bool SetDemanded(std::string_view item, bool demanded, std::string *error = nullptr);

	const std::map<std::string, ShopItem> &Items() const noexcept {
		return items_;
	}
	const ShopItem *FindItem(std::string_view item) const;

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
		std::map<std::string, int> *inventory,
		std::string *error = nullptr);
	bool Sell(
		std::string_view item,
		int count,
		int *credits,
		std::map<std::string, int> *inventory,
		std::string *error = nullptr
	);

  private:
	ShopItem *FindItemMutable(std::string_view item);

	std::string name_;
	std::map<std::string, ShopItem> items_;
	int cycle_stage_ = 0;
};

} // namespace vangers::core

#endif // VANGERS_CORE_SHOP_H
