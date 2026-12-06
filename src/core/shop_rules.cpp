#include "shop_rules.h"

namespace vangers::core {

int PoponkaQuantity(int poponka_max) {
	return poponka_max > 0 ? poponka_max - 1 : 0;
}

int NextPoponkaIndex(int index, int skip, int poponka_max) {
	if (poponka_max <= 0) {
		return 0;
	}
	++index;
	if (index == skip) {
		++index;
	}
	if (index >= poponka_max) {
		index = 0;
	}
	return index;
}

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
) {
	if (network) {
		return false;
	}
	int may_tabu = all_items ? 2 : 0;
	switch (world) {
	case 0:
		may_tabu += nymbos_total + phlegma_total;
		break;
	case 1:
		may_tabu += heroin_total + shrub_total;
		break;
	case 2:
		may_tabu += poponka_total + toxick_total;
		break;
	default:
		break;
	}
	return may_tabu > 1;
}

bool MayOfferPassenger(bool all_items, int tabu_task_good, bool passenger_wait) {
	if (passenger_wait) {
		return false;
	}
	return all_items || tabu_task_good > 0;
}

int PassengerItemForWorld(int world) {
	switch (world) {
	case 0:
		return PassengerItemEleepod;
	case 1:
		return PassengerItemBeeboorat;
	case 2:
		return PassengerItemZeex;
	default:
		return PassengerItemNone;
	}
}

} // namespace vangers::core
