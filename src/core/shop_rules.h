#ifndef VANGERS_CORE_SHOP_RULES_H
#define VANGERS_CORE_SHOP_RULES_H

#include <vector>

namespace vangers::core {

// Poponka is a special bottle set: all bottles except the one reserved by the
// current world/dolly id are stocked. A non-positive maximum means no bottles.
int PoponkaQuantity(int poponka_max);

// Advances the bottle index used while filling the shop, skipping the reserved
// `skip` id and wrapping at `poponka_max`.
int NextPoponkaIndex(int index, int skip, int poponka_max);

// Draws a random bottle id, re-rolling while it equals the reserved `skip` id.
// `next_roll(max)` must return 0..max-1 and `max` must be positive.
template <typename NextRoll>
int SelectRandomPoponkaIndex(NextRoll next_roll, int skip, int max) {
	int index = next_roll(max);
	while (index == skip) {
		index = next_roll(max);
	}
	return index;
}

// uvsVanger::get_shop buy counter after collecting goods: subtract the gained
// count, clamping the result at the shop quantity.
int ClampBuyCounter(int buy, int count, int quantity);

// Tabutask offers need a non-network game and more than one "may tabu" point.
// Points are the world-specific delivery totals; `all_items` is the debug
// ALL_ITEM_IN_SHOP build.
bool MayOfferTabuTask(
	int world,
	int nymbos_total,
	int phlegma_total,
	int heroin_total,
	int shrub_total,
	int poponka_total,
	int toxick_total,
	bool all_items,
	bool network
);

// First pass starts at `task_id + roll`, then the whole range is retried.
// Returns the task index or -1. `roll` is the legacy RND(task_count) value.
template <typename IsAvailable>
int FindTabuTask(int task_id, int task_count, int roll, IsAvailable is_available) {
	if (task_count <= 0) {
		return -1;
	}
	int offset = roll % task_count;
	if (offset < 0) {
		offset += task_count;
	}
	const int end = task_id + task_count;
	for (int i = task_id + offset; i < end; ++i) {
		if (is_available(i)) {
			return i;
		}
	}
	for (int i = task_id; i < end; ++i) {
		if (is_available(i)) {
			return i;
		}
	}
	return -1;
}

// The passenger item is offered once: when a tabutask was completed or in the
// ALL_ITEM_IN_SHOP debug build.
bool MayOfferPassenger(bool all_items, int tabu_task_good, bool passenger_wait);

enum PassengerWorldItem : int {
	PassengerItemNone = -1,
	PassengerItemEleepod = 0,
	PassengerItemBeeboorat = 1,
	PassengerItemZeex = 2,
};

int PassengerItemForWorld(int world);

enum class PassengerTargetKind {
	None,
	FirstSpot,
	RandomSpot,
	EscaveOrSpot,
};

PassengerTargetKind PassengerTargetKindForWorld(int world);

// World 2 passengers prefer an escave unless the second roll is zero or the
// chosen world is world 2.
bool PassengerTargetPrefersEscave(int world_id, bool second_roll);

// uvsShop::get_list_from_ActInt constructor mechs pack the constructor index in
// the low two bits above MAX_MECHOS_TYPE - MAX_MECHOS_CONSTRACTOR.
struct MechosConstructorDecode {
	int type = 0;
	int constructor = 0;
	bool is_constructor = false;
};

MechosConstructorDecode DecodeMechosConstructor(int type, int first_constructor);

// Import one ActInt shop entry: non-goods become items, conlarver/dead-world
// items keep their prepared params, and passenger goods reset the town wait.
struct ShopImportDecision {
	bool create_item = false;
	bool copy_params = false;
	bool reset_passenger_wait = false;
};

ShopImportDecision PlanShopImport(
	bool goods,
	bool conlarver,
	bool dead_world,
	bool passenger_good
);

// ActInt item export trade coefficient: nonzero coef halves the sell price per
// step; zero doubles it.
int ApplyExportTradeCoefficient(int sell, int coef);

struct ExportPrice {
	int buy = 0;
	int sell = 0;
};

// ActInt device/weapon export: terminator scales both prices by its prepared
// param; other devices lose value when param2 is below the item default. The
// optional cycle bracket uses cirtQ/cirtMax.
ExportPrice AdjustDeviceExportPrice(
	int buy,
	int sell,
	int param2,
	int default_param2,
	bool terminator,
	bool network,
	int cirt_q,
	int cirt_max
);

// ActInt ammo export: prepared count scale and the same optional cycle bracket.
ExportPrice AdjustAmmoExportPrice(
	int buy,
	int sell,
	int param2,
	bool network,
	int cirt_q,
	int cirt_max
);

// Single-player dominance adjustment for exported items, followed by legacy
// zero clamps, rotten/dead zeroing and the dead-world zero.
ExportPrice AdjustExportDominance(int buy, int sell, int dominance);
ExportPrice FinalizeExportPrice(int buy, int sell, bool rotten, bool dead_world);

// uvsShop::updateResource weapon restock: a missing weapon with a zero RND(3)
// and a world-stocked item is added.
bool ShopWeaponRestock(bool missing, bool item_here, bool roll3_zero);

// Ammo restock count is 4 + RND(10).
int ShopAmmoRestockCount(int roll10);

// UVS_ITEM_STATUS values used by the shop price formula. The numeric values
// match the legacy tables.
enum ShopItemStatus : int {
	ShopItemArtifact = 1,
	ShopItemWeapon = 2,
	ShopItemDevice = 3,
	ShopItemAmmo = 4,
	ShopItemGoods = 5,
	ShopItemThing = 6,
	ShopItemTreasure = 7,
	ShopItemMechosPart = 8,
};

struct ShopItemPriceInput {
	int base_buy = 0;
	int base_sell = 0;
	int status = 0;
	int param2 = 1;
	bool terminator = false;
	bool dead_world = false;
	bool network = false;
	int cq = 1;
	int mq = 1;
	int goods_coefficient = 0;
	int dominance = 0;
	int add_dominance = 0;
};

struct ShopItemPrice {
	int buy = 0;
	int sell = 0;
};

// Item price after the per-status coefficient and the single-player dominance
// adjustment. `param2` must already be the effective prepared parameter.
ShopItemPrice ComputeShopItemPrice(const ShopItemPriceInput &input);

// Resolved trade-list stock before the live shop creates uvsItem objects.
struct ShopStockRequest {
	int type = 0;
	int count = 0;
	bool poponka = false;
};

// One generated shop item. `param2` is -1 when the item table default must be
// preserved; poponka bottles carry their sequential bottle id instead.
struct ShopStockEntry {
	int type = 0;
	int param1 = 0;
	int param2 = -1;
};

// Expands per-trade-item quantities into item entries. `param1` receives the
// world index in the high word; poponka entries get sequential param2 values,
// skipping the reserved bottle id.
std::vector<ShopStockEntry> BuildShopStockPlan(
	const std::vector<ShopStockRequest> &requests,
	int world_index,
	int poponka_max,
	int poponka_id
);

} // namespace vangers::core

#endif // VANGERS_CORE_SHOP_RULES_H
