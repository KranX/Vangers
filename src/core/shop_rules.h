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
