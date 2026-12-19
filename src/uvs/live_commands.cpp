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

#include "units/compas.h"
#include "units/hobj.h"

// uvsapi.h defines the uvsKernel base that mechos.h derives from; the blank
// line keeps clang-format from sorting it back after mechos.h.
#include "units/uvsapi.h"

#include "units/mechos.h"
#include "univang.h"

#include <iostream>

extern int lastMechos;
extern int MAX_MECHOS_MAIN;
extern int MAX_MECHOS_RAFFA;
extern int MAX_MECHOS_CONSTRACTOR;

namespace vangers::uvs {
namespace {

bool LiveMutationsAllowed(std::string *error) {
	if (vangers::legacy::network_on()) {
		if (error != nullptr) {
			*error = "live scripting commands are disabled in network games";
		}
		return false;
	}
	return true;
}

bool ValidItemType(int type) noexcept {
	return type >= 0 && type < vangers::legacy::max_item_type() && vangers::legacy::item_table() != nullptr &&
		   vangers::legacy::item_table()[type] != nullptr;
}

const uvsMechosType *MechType(const uvsVanger *vanger) noexcept {
	if (vanger == nullptr || vanger->Pmechos == nullptr || vangers::legacy::mechos_table() == nullptr) {
		return nullptr;
	}
	const int type = vanger->Pmechos->type;
	if (type < 0 || type >= vangers::legacy::max_mechos_type() || vangers::legacy::mechos_table()[type] == nullptr) {
		return nullptr;
	}
	return vangers::legacy::mechos_table()[type];
}

void CollectUsedSlots(const uvsVanger *vanger, int used[4]) noexcept {
	used[0] = used[1] = used[2] = used[3] = 0;
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (!ValidItemType(item->type)) {
			continue;
		}
		const int size = vangers::legacy::item_table()[item->type]->size;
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
	for (GeneralObject *object = vangers::legacy::action_dispatcher().Tail; object != nullptr; object = object->NextTypeList) {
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
	if (vangers::legacy::item_table() == nullptr || vangers::legacy::max_item_type() <= 0) {
		return -1;
	}
	for (int type = 0; type < vangers::legacy::max_item_type(); ++type) {
		const uvsItemType *entry = vangers::legacy::item_table()[type];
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
	if (vanger == vangers::legacy::gamer() && ShopSessionActive()) {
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
	if (vangers::legacy::item_table() == nullptr) {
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

	const int size = vangers::legacy::item_table()[type]->size;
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
	if (vanger == vangers::legacy::gamer() && ShopSessionActive()) {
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

namespace {

uvsItem *FindItemInstance(uvsVanger *vanger, int type) noexcept {
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		uvsItem *entry = static_cast<uvsItem *>(element);
		if (entry->type == type) {
			return entry;
		}
	}
	return nullptr;
}

StuffObject *FindDeviceInstance(VangerUnit *unit, int type) noexcept {
	for (StuffObject *device = unit->DeviceData; device != nullptr;
		device = device->NextDeviceList) {
		if (device->uvsDeviceType == type) {
			return device;
		}
	}
	return nullptr;
}

bool LifecycleAllowed(uvsVanger *vanger, std::string_view item, int type, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (vanger == vangers::legacy::gamer() && ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before editing items";
		}
		return false;
	}
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}
	if (vangers::legacy::item_table() == nullptr) {
		if (error != nullptr) {
			*error = "item table is not loaded";
		}
		return false;
	}
	return true;
}

} // namespace

bool DropItem(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	const int type = FindItemType(item);
	if (!LifecycleAllowed(vanger, item, type, error)) {
		return false;
	}
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (CountItems(vanger, type) < count) {
		if (error != nullptr) {
			*error = "live actor does not own enough items";
		}
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	for (int dropped = 0; dropped < count; ++dropped) {
		uvsItem *entry = FindItemInstance(vanger, type);
		if (entry == nullptr) {
			if (error != nullptr) {
				*error = "live actor does not own enough items";
			}
			return false;
		}
		StuffObject *world = addDevice(
			unit->R_curr.x,
			unit->R_curr.y,
			unit->R_curr.z,
			type,
			entry->param1,
			entry->param2,
			nullptr,
			STUFF_CREATE_NONE
		);
		if (world == nullptr) {
			if (error != nullptr) {
				*error = "failed to create the world item";
			}
			return false;
		}
		entry->delink(vanger->Pitem);
		delete entry;
	}
	return true;
}

bool AttachDevice(uvsVanger *vanger, std::string_view item, int slot, std::string *error) {
	const int type = FindItemType(item);
	if (!LifecycleAllowed(vanger, item, type, error)) {
		return false;
	}
	if (slot < 0 || slot > 15) {
		if (error != nullptr) {
			*error = "device slot must be in 0..15";
		}
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	uvsItem *entry = FindItemInstance(vanger, type);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "live actor does not own this item";
		}
		return false;
	}
	StuffObject *device = addDevice(
		unit->R_curr.x,
		unit->R_curr.y,
		unit->R_curr.z,
		type,
		entry->param1,
		entry->param2,
		unit,
		STUFF_CREATE_NONE
	);
	if (device == nullptr) {
		if (error != nullptr) {
			*error = "this item cannot be attached as a device";
		}
		return false;
	}
	entry->delink(vanger->Pitem);
	delete entry;
	return true;
}

bool DetachDevice(uvsVanger *vanger, std::string_view item, std::string *error) {
	const int type = FindItemType(item);
	if (!LifecycleAllowed(vanger, item, type, error)) {
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	StuffObject *device = FindDeviceInstance(unit, type);
	if (device == nullptr) {
		if (error != nullptr) {
			*error = "live actor does not have this device attached";
		}
		return false;
	}
	unit->CheckOutDevice(device);
	vangers::legacy::action_dispatcher().CheckDevice(device);
	device->DeviceOut(unit->R_curr + Vector(0, 0, unit->radius * 3));
	unit->DelDevice(device);
	return true;
}

bool UseItem(uvsVanger *vanger, std::string_view item, std::string *error) {
	const int type = FindItemType(item);
	if (!LifecycleAllowed(vanger, item, type, error)) {
		return false;
	}
	if (type != UVS_ITEM_TYPE::GLUEK) {
		if (error != nullptr) {
			*error = "this item is not usable from the inventory";
		}
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	uvsItem *entry = FindItemInstance(vanger, type);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "live actor does not own this item";
		}
		return false;
	}
	unit->RestoreGluekArmor();
	entry->delink(vanger->Pitem);
	delete entry;
	return true;
}

namespace {

GunSlot *ResolveGunSlot(uvsVanger *vanger, int slot, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return nullptr;
	}
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return nullptr;
	}
	if (vanger == vangers::legacy::gamer() && ShopSessionActive()) {
		if (error != nullptr) {
			*error = "close the live shop before using weapons";
		}
		return nullptr;
	}
	if (slot < 0 || slot >= MAX_ACTIVE_SLOT) {
		if (error != nullptr) {
			*error = "weapon slot must be in 0.." + std::to_string(MAX_ACTIVE_SLOT - 1);
		}
		return nullptr;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return nullptr;
	}
	GunSlot *gun = &unit->GunSlotData[slot];
	if (gun->pData == nullptr || gun->ItemData == nullptr) {
		if (error != nullptr) {
			*error = "weapon slot is empty";
		}
		return nullptr;
	}
	return gun;
}

} // namespace

bool FireWeapon(uvsVanger *vanger, int slot, std::string *error) {
	GunSlot *gun = ResolveGunSlot(vanger, slot, error);
	if (gun == nullptr) {
		return false;
	}
	gun->Fire();
	return true;
}

bool ReloadWeapon(uvsVanger *vanger, int slot, std::string *error) {
	GunSlot *gun = ResolveGunSlot(vanger, slot, error);
	if (gun == nullptr) {
		return false;
	}
	if (gun->ItemData->ActIntBuffer.data1 > 0) {
		if (error != nullptr) {
			*error = "weapon does not need reload";
		}
		return false;
	}
	gun->Fire();
	return true;
}

bool SetWeaponMode(uvsVanger *vanger, int slot, int mode, std::string *error) {
	if (mode < 0 || mode > 1) {
		if (error != nullptr) {
			*error = "weapon mode must be 0 or 1";
		}
		return false;
	}
	GunSlot *gun = ResolveGunSlot(vanger, slot, error);
	if (gun == nullptr) {
		return false;
	}
	gun->ControlFlag = mode;
	return true;
}

static uvsShop *ActiveShop() noexcept {
	if (vangers::legacy::gamer() == nullptr) {
		return nullptr;
	}
	if (vangers::legacy::gamer()->Pescave != nullptr) {
		return vangers::legacy::gamer()->Pescave->Pshop;
	}
	if (vangers::legacy::gamer()->Pspot != nullptr) {
		return vangers::legacy::gamer()->Pspot->Pshop;
	}
	return nullptr;
}

bool ShopSessionActive() noexcept {
	if (vangers::legacy::gamer() == nullptr || vangers::legacy::gamer()->Pitem != nullptr || vangers::legacy::g_gamer_mechos() == nullptr) {
		return false;
	}
	const uvsShop *shop = ActiveShop();
	return shop != nullptr && shop->locked != 0;
}

int PlayerMechType() noexcept {
	int type = vangers::legacy::g_gamer_mechos() != nullptr ? vangers::legacy::g_gamer_mechos()->type : lastMechos;
	if (type < 0) {
		return -1;
	}
	const int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	if (first_constr >= 0 && type >= first_constr) {
		const int packed = type - first_constr;
		type = first_constr + (packed >> 2);
	}
	if (type < 0 || type >= vangers::legacy::max_mechos_type() || vangers::legacy::mechos_table() == nullptr ||
		vangers::legacy::mechos_table()[type] == nullptr) {
		return -1;
	}
	return type;
}

int PreparedMechType(int actint_type) noexcept {
	if (actint_type < 0) {
		return -1;
	}
	if (MAX_MECHOS_CONSTRACTOR > 0) {
		const int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
		if (first_constr >= 0 && actint_type >= first_constr) {
			const int packed = actint_type - first_constr;
			const int base = first_constr + (packed >> 2);
			if (base < 0 || base >= vangers::legacy::max_mechos_type()) {
				return -1;
			}
			return base;
		}
	}
	if (actint_type >= vangers::legacy::max_mechos_type()) {
		return -1;
	}
	return actint_type;
}

int PreparedMechVariant(int actint_type) noexcept {
	if (actint_type < 0 || MAX_MECHOS_CONSTRACTOR <= 0) {
		return 0;
	}
	const int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	if (first_constr >= 0 && actint_type >= first_constr) {
		return (actint_type - first_constr) & 3;
	}
	return 0;
}

const char *PreparedMechName(int actint_type) noexcept {
	const int type = PreparedMechType(actint_type);
	if (type < 0 || vangers::legacy::mechos_table() == nullptr || vangers::legacy::mechos_table()[type] == nullptr) {
		return nullptr;
	}
	return vangers::legacy::mechos_table()[type]->name;
}

uvsActInt *FindPreparedMech(uvsActInt *head, std::string_view name) noexcept {
	if (name.empty()) {
		return nullptr;
	}
	for (uvsActInt *entry = head; entry != nullptr; entry = static_cast<uvsActInt *>(entry->next)) {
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
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	if (!BuyItems(vangers::legacy::g_item(), vangers::legacy::g_gamer(), mech_type, type, count, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool SellToShop(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	if (!SellItems(vangers::legacy::g_item(), vangers::legacy::g_gamer(), type, count, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool BuyMechFromShop(uvsVanger *vanger, std::string_view mech, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	uvsActInt *entry = FindPreparedMech(vangers::legacy::g_mechos(), mech);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech: " + std::string(mech);
		}
		return false;
	}

	TradeResult result;
	if (!BuyMech(vangers::legacy::g_mechos(), vangers::legacy::g_gamer_mechos(), entry->type, aciGetCurCredits(), &result, error)) {
		return false;
	}
	aciUpdateCurCredits(result.new_credits);
	return true;
}

bool SellMechToShop(uvsVanger *vanger, std::string_view mech, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	uvsActInt *current = FindPreparedMech(vangers::legacy::g_gamer_mechos(), mech);
	if (current == nullptr) {
		if (error != nullptr) {
			*error = "the live player does not own this mech: " + std::string(mech);
		}
		return false;
	}
	if (MAX_MECHOS_RAFFA <= 0 || MAX_MECHOS_MAIN <= 0 || MAX_MECHOS_MAIN >= vangers::legacy::max_mechos_type() ||
		vangers::legacy::mechos_table() == nullptr || vangers::legacy::mechos_table()[MAX_MECHOS_MAIN] == nullptr) {
		if (error != nullptr) {
			*error = "no free raffa mech is available";
		}
		return false;
	}

	TradeResult result;
	if (!SellMech(
			vangers::legacy::g_mechos(),
			vangers::legacy::g_gamer_mechos(),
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

bool RestockShopItem(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	return RestockItems(vangers::legacy::g_item(), type, count, &ignored, error);
}

bool AssortShopItem(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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
	const int base_sell = shop->Price[type + vangers::legacy::max_item_type()];
	if (base_buy <= 0 || base_sell <= 0) {
		if (error != nullptr) {
			*error = "the shop has no price for this item";
		}
		return false;
	}

	const uvsItemType *item_type = vangers::legacy::item_table()[type];
	const bool dead_world = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE;
	int cq = 1;
	int mq = 1;
	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		uvsBunch *bunch = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch;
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
	const int goods_coefficient = item_type->type == UVS_ITEM_STATUS::GOODS ? RND(11) : 0;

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
	price_input.dominance = vangers::legacy::gamer_result().dominance;
	price_input.add_dominance = vangers::legacy::gamer_result().add_dominance;
	const vangers::core::ShopItemPrice price = vangers::core::ComputeShopItemPrice(price_input);

	RestockResult ignored;
	return CreateShopItems(
		vangers::legacy::g_item(),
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

bool RestockShopMech(uvsVanger *vanger, std::string_view mech, int count, std::string *error) {
	if (!LiveMutationsAllowed(error)) {
		return false;
	}
	if (vanger == nullptr || vanger != vangers::legacy::gamer()) {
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

	uvsActInt *entry = FindPreparedMech(vangers::legacy::g_mechos(), mech);
	if (entry == nullptr) {
		if (error != nullptr) {
			*error = "the shop does not offer this mech";
		}
		return false;
	}

	RestockResult ignored;
	return RestockMechs(vangers::legacy::g_mechos(), entry->type, count, &ignored, error);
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
	if (vangers::legacy::gamer() != nullptr && vangers::legacy::gamer()->Pworld != nullptr && vangers::legacy::gamer()->Pworld->escTmax > 0 &&
		vangers::legacy::gamer()->Pworld->escT != nullptr && vangers::legacy::gamer()->Pworld->escT[0] != nullptr &&
		vangers::legacy::gamer()->Pworld->escT[0]->Pbunch == bunch) {
		vangers::legacy::current_cycle() = stage;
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

bool DamageUnit(uvsVanger *vanger, int amount, std::string *error) {
	if (amount <= 0 || amount > 100000000) {
		if (error != nullptr) {
			*error = "live damage must be 1..100000000";
		}
		return false;
	}
	if (vangers::legacy::network_on() && vanger != vangers::legacy::gamer()) {
		if (error != nullptr) {
			*error = "only the local player can be damaged in a network game";
		}
		return false;
	}
	VangerUnit *unit = FindLiveUnit(vanger);
	if (unit == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no unit (it is in a town or off-screen)";
		}
		return false;
	}
	// Mod damage is direct armor damage. It intentionally bypasses the energy
	// shield so a 10% hazard hit is visible on the armor bar instead of being
	// absorbed and regenerated. Let armor reach zero: the existing
	// VangerUnit::ItemQuant path calls Destroy() and runs the normal death,
	// explosion and respawn flow.
	unit->Armor -= amount;
	if (unit->Armor < 0) {
		unit->Armor = 0;
	}
	return true;
}

} // namespace vangers::uvs
