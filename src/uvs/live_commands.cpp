// Keep _ROAD_ and the uvsTarget layout identical to univang.cpp/mechos.cpp.
#include "../global.h"

#include "live_commands.h"

#include "live_inventory.h"
#include "live_trade.h"

#include "../3d/3d_math.h"
#include "../3d/3dobject.h"
#include "../actint/credits.h"
#include "../actint/item_api.h"
#include "../core/shop_rules.h"
#include "../network.h"

#include "units/uvsapi.h"
#include "units/compas.h"
#include "units/hobj.h"
#include "units/mechos.h"
#include "univang.h"

#include <iostream>

extern uvsVanger *Gamer;
extern int lastMechos;
extern int MAX_MECHOS_MAIN;
extern int MAX_MECHOS_RAFFA;
extern int MAX_MECHOS_CONSTRACTOR;
extern int NetworkON;

namespace vangers::uvs {
namespace {

bool LiveMutationsAllowed(std::string *error) {
	if (NetworkON) {
		if (error != nullptr) {
			*error = "live scripting commands are disabled in network games";
		}
		return false;
	}
	return true;
}

bool ValidItemType(int type) noexcept {
	return type >= 0 && type < MAX_ITEM_TYPE && uvsItemTable != nullptr &&
		   uvsItemTable[type] != nullptr;
}

const uvsMechosType *MechType(const uvsVanger *vanger) noexcept {
	if (vanger == nullptr || vanger->Pmechos == nullptr || uvsMechosTable == nullptr) {
		return nullptr;
	}
	const int type = vanger->Pmechos->type;
	if (type < 0 || type >= MAX_MECHOS_TYPE || uvsMechosTable[type] == nullptr) {
		return nullptr;
	}
	return uvsMechosTable[type];
}

void CollectUsedSlots(const uvsVanger *vanger, int used[4]) noexcept {
	used[0] = used[1] = used[2] = used[3] = 0;
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (!ValidItemType(item->type)) {
			continue;
		}
		const int size = uvsItemTable[item->type]->size;
		if (size >= 0 && size < 4) {
			++used[size];
		}
	}
}

int CountItems(const uvsVanger *vanger, int type) noexcept {
	int count = 0;
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (item->type == type) {
			++count;
		}
	}
	return count;
}

VangerUnit *FindLiveUnit(const uvsVanger *vanger) noexcept {
	if (vanger == nullptr) {
		return nullptr;
	}
	for (GeneralObject *object = ActD.Tail; object != nullptr; object = object->NextTypeList) {
		if (object->ID != ID_VANGER) {
			continue;
		}
		VangerUnit *unit = static_cast<VangerUnit *>(object);
		if (unit->uvsPoint == vanger && !(unit->Status & SOBJ_DISCONNECT)) {
			return unit;
		}
	}
	return nullptr;
}

} // namespace

int FindItemType(std::string_view name) noexcept {
	if (uvsItemTable == nullptr || MAX_ITEM_TYPE <= 0) {
		return -1;
	}
	for (int type = 0; type < MAX_ITEM_TYPE; ++type) {
		const uvsItemType *entry = uvsItemTable[type];
		if (entry != nullptr && entry->name != nullptr && name == entry->name) {
			return type;
		}
	}
	return -1;
}

bool AddItems(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (vanger == Gamer && ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before editing items";
		}
		return false;
	}
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (uvsItemTable == nullptr) {
		if (error != nullptr) {
			*error = "item table is not loaded";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}

	const uvsMechosType *mech = MechType(vanger);
	if (mech == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no mech";
		}
		return false;
	}

	const int size = uvsItemTable[type]->size;
	if (size < 0 || size >= 4) {
		if (error != nullptr) {
			*error = "invalid item slot size";
		}
		return false;
	}

	int used[4];
	CollectUsedSlots(vanger, used);
	if (!FitsItemBox(mech->box, used, size, count)) {
		if (error != nullptr) {
			*error = "live inventory is full";
		}
		return false;
	}

	for (int i = 0; i < count; ++i) {
		uvsItem *created = new uvsItem(type);
		vanger->addItem(created, 1);
	}
	return true;
}

bool RemoveItems(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (vanger == Gamer && ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before editing items";
		}
		return false;
	}
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}
	if (CountItems(vanger, type) < count) {
		if (error != nullptr) {
			*error = "live actor does not own enough items";
		}
		return false;
	}

	int remaining = count;
	listElem *element = vanger->Pitem;
	while (element != nullptr && remaining > 0) {
		listElem *next = element->next;
		uvsItem *entry = static_cast<uvsItem *>(element);
		if (entry->type == type) {
			entry->delink(vanger->Pitem);
			delete entry;
			--remaining;
		}
		element = next;
	}
	return true;
}

static uvsShop *ActiveShop() noexcept {
	if (Gamer == nullptr) {
		return nullptr;
	}
	if (Gamer->Pescave != nullptr) {
		return Gamer->Pescave->Pshop;
	}
	if (Gamer->Pspot != nullptr) {
		return Gamer->Pspot->Pshop;
	}
	return nullptr;
}

bool ShopSessionActive() noexcept {
	if (Gamer == nullptr || Gamer->Pitem != nullptr || GGamerMechos == nullptr) {
		return false;
	}
	const uvsShop *shop = ActiveShop();
	return shop != nullptr && shop->locked != 0;
}

int PlayerMechType() noexcept {
	int type = GGamerMechos != nullptr ? GGamerMechos->type : lastMechos;
	if (type < 0) {
		return -1;
	}
	const int first_constr = MAX_MECHOS_TYPE - MAX_MECHOS_CONSTRACTOR;
	if (first_constr >= 0 && type >= first_constr) {
		const int packed = type - first_constr;
		type = first_constr + (packed >> 2);
	}
	if (type < 0 || type >= MAX_MECHOS_TYPE || uvsMechosTable == nullptr ||
		uvsMechosTable[type] == nullptr) {
		return -1;
	}
	return type;
}

int PreparedMechType(int actint_type) noexcept {
	if (actint_type < 0) {
		return -1;
	}
	if (MAX_MECHOS_CONSTRACTOR > 0) {
		const int first_constr = MAX_MECHOS_TYPE - MAX_MECHOS_CONSTRACTOR;
		if (first_constr >= 0 && actint_type >= first_constr) {
			const int packed = actint_type - first_constr;
			const int base = first_constr + (packed >> 2);
			if (base < 0 || base >= MAX_MECHOS_TYPE) {
				return -1;
			}
			return base;
		}
	}
	if (actint_type >= MAX_MECHOS_TYPE) {
		return -1;
	}
	return actint_type;
}

int PreparedMechVariant(int actint_type) noexcept {
	if (actint_type < 0 || MAX_MECHOS_CONSTRACTOR <= 0) {
		return 0;
	}
	const int first_constr = MAX_MECHOS_TYPE - MAX_MECHOS_CONSTRACTOR;
	if (first_constr >= 0 && actint_type >= first_constr) {
		return (actint_type - first_constr) & 3;
	}
	return 0;
}

const char *PreparedMechName(int actint_type) noexcept {
	const int type = PreparedMechType(actint_type);
	if (type < 0 || uvsMechosTable == nullptr || uvsMechosTable[type] == nullptr) {
		return nullptr;
	}
	return uvsMechosTable[type]->name;
}

uvsActInt *FindPreparedMech(uvsActInt *head, std::string_view name) noexcept {
	if (name.empty()) {
		return nullptr;
	}
	for (uvsActInt *entry = head; entry != nullptr;
		 entry = static_cast<uvsActInt *>(entry->next)) {
		const char *entry_name = PreparedMechName(entry->type);
		if (entry_name != nullptr && name == entry_name) {
			return entry;
		}
	}
	return nullptr;
}

bool BuyFromShop(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can trade";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}
	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}
	const int mech_type = PlayerMechType();
	if (mech_type < 0) {
		if (error != nullptr) {
			*error = "the player has no valid mech";
		}
		return false;
	}

	TradeResult result;
	if (!BuyItems(GItem, GGamer, mech_type, type, count, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool SellToShop(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can trade";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}
	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}

	TradeResult result;
	if (!SellItems(GItem, GGamer, type, count, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool BuyMechFromShop(uvsVanger *vanger, std::string_view mech, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can trade";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}
	uvsActInt *entry = FindPreparedMech(GMechos, mech);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech: " + std::string(mech);
		}
		return false;
	}

	TradeResult result;
	if (!BuyMech(GMechos, GGamerMechos, entry->type, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool SellMechToShop(uvsVanger *vanger, std::string_view mech, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can trade";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}
	uvsActInt *current = FindPreparedMech(GGamerMechos, mech);
	if (current == nullptr) {
		if (error != nullptr) {
			*error = "the live player does not own this mech: " + std::string(mech);
		}
		return false;
	}
	if (MAX_MECHOS_RAFFA <= 0 || MAX_MECHOS_MAIN <= 0 ||
		MAX_MECHOS_MAIN >= MAX_MECHOS_TYPE || uvsMechosTable == nullptr ||
		uvsMechosTable[MAX_MECHOS_MAIN] == nullptr) {
		if (error != nullptr) {
			*error = "no free raffa mech is available";
		}
		return false;
	}

	TradeResult result;
	if (!SellMech(
			GMechos,
			GGamerMechos,
			current->type,
			MAX_MECHOS_MAIN,
			aciGetCurCredits(),
			&result,
			error
		)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool RestockShopItem(
	uvsVanger *vanger,
	std::string_view item,
	int count,
	std::string *error
) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can restock the shop";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}

	RestockResult ignored;
	return RestockItems(GItem, type, count, &ignored, error);
}

bool AssortShopItem(
	uvsVanger *vanger,
	std::string_view item,
	int count,
	std::string *error
) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can edit the shop assortment";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}
	uvsShop *shop = ActiveShop();
	if (shop == nullptr || shop->Price == nullptr) {
		if (error != nullptr) {
			*error = "the live shop has no price table";
		}
		return false;
	}
	const int base_buy = shop->Price[type];
	const int base_sell = shop->Price[type + MAX_ITEM_TYPE];
	if (base_buy <= 0 || base_sell <= 0) {
		if (error != nullptr) {
			*error = "the shop has no price for this item";
		}
		return false;
	}

	const uvsItemType *item_type = uvsItemTable[type];
	const bool dead_world =
		Gamer->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE;
	int cq = 1;
	int mq = 1;
	if (WorldTable[CurrentWorld]->escTmax) {
		uvsBunch *bunch = WorldTable[CurrentWorld]->escT[0]->Pbunch;
		cq = bunch->cycleTable[bunch->currentStage].cirtQ;
		mq = bunch->cycleTable[bunch->currentStage].cirtMAX;
	}

	const int param1 = item_type->param1;
	const int param2 = item_type->param2;
	uvsItem instance(type);
	instance.param1 = param1;
	instance.param2 = param2;

	// The legacy prepare pass rolls the goods coefficient once per shop visit.
	// A scripted entry only needs it for GOODS items.
	const int goods_coefficient =
		item_type->type == UVS_ITEM_STATUS::GOODS ? RND(11) : 0;

	vangers::core::ShopItemPriceInput price_input;
	price_input.base_buy = base_buy;
	price_input.base_sell = base_sell;
	price_input.status = item_type->type;
	price_input.param2 = param2;
	price_input.terminator =
		type == UVS_ITEM_TYPE::TERMINATOR || type == UVS_ITEM_TYPE::TERMINATOR2;
	price_input.dead_world = dead_world;
	price_input.network = false;
	price_input.cq = cq;
	price_input.mq = mq;
	price_input.goods_coefficient = goods_coefficient;
	price_input.dominance = GamerResult.dominance;
	price_input.add_dominance = GamerResult.add_dominance;
	const vangers::core::ShopItemPrice price =
		vangers::core::ComputeShopItemPrice(price_input);

	RestockResult ignored;
	return CreateShopItems(
		GItem,
		type,
		instance.ActIntType(),
		count,
		price.buy,
		price.sell,
		param1,
		param2,
		&ignored,
		error
	);
}

bool RestockShopMech(
	uvsVanger *vanger,
	std::string_view mech,
	int count,
	std::string *error
) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != Gamer) {
		if (error != nullptr) {
			*error = "only the player can restock the shop";
		}
		return false;
	}
	if (!ShopSessionActive()) {
		if (error != nullptr) {
			*error = "the live shop screen is not open";
		}
		return false;
	}

	uvsActInt *entry = FindPreparedMech(GMechos, mech);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech";
		}
		return false;
	}

	RestockResult ignored;
	return RestockMechs(GMechos, entry->type, count, &ignored, error);
}

bool SetTownStage(uvsVanger *vanger, int stage, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before changing the bunch stage";
		}
		return false;
	}

	uvsBunch *bunch = nullptr;
	if (vanger->Pescave != nullptr) {
		bunch = vanger->Pescave->Pbunch;
	} else if (vanger->Pspot != nullptr && vanger->Pspot->Pworld != nullptr &&
			   vanger->Pspot->Pworld->escTmax > 0 && vanger->Pspot->Pworld->escT != nullptr &&
			   vanger->Pspot->Pworld->escT[0] != nullptr) {
		bunch = vanger->Pspot->Pworld->escT[0]->Pbunch;
	}
	if (bunch == nullptr) {
		if (error != nullptr) {
			*error = "actor is not in a town";
		}
		return false;
	}
	if (bunch->cycleN <= 0) {
		if (error != nullptr) {
			*error = "town has no bunch stages";
		}
		return false;
	}
	if (stage < 0 || stage >= bunch->cycleN) {
		if (error != nullptr) {
			*error = "bunch stage is out of range";
		}
		return false;
	}
	bunch->currentStage = stage;
	if (Gamer != nullptr && Gamer->Pworld != nullptr && Gamer->Pworld->escTmax > 0 &&
		Gamer->Pworld->escT != nullptr && Gamer->Pworld->escT[0] != nullptr &&
		Gamer->Pworld->escT[0]->Pbunch == bunch) {
		uvsCurrentCycle = stage;
	}
	return true;
}

bool SetUnitEnergy(uvsVanger *vanger, int value, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	unit->Energy = ClampResource(value, unit->MaxEnergy);
	return true;
}

bool SetUnitOxygen(uvsVanger *vanger, int value, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	unit->OxigenResource = ClampResource(value, unit->MaxOxigenResource);
	return true;
}

} // namespace vangers::uvs
