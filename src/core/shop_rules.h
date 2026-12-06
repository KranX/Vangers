#ifndef VANGERS_CORE_SHOP_RULES_H
#define VANGERS_CORE_SHOP_RULES_H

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

} // namespace vangers::core

#endif // VANGERS_CORE_SHOP_RULES_H
