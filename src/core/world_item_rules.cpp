#include "world_item_rules.h"

namespace vangers::core {

int ResolveWorldItemCount(
	bool is_treasure,
	bool is_ammo,
	bool is_weapon,
	int base_count
) {
	if (is_treasure || base_count <= 0) {
		return 0;
	}
	if (is_ammo) {
		return 20;
	}
	if (is_weapon) {
		return 1;
	}
	return base_count;
}

bool WorldItemAtEscave(int index, int count) {
	return index >= 0 && index >= count / 2;
}

bool ShouldReleaseBoorawchick(int world_index, int treasure_param, int in_wait) {
	return world_index == 1 && treasure_param == in_wait;
}

} // namespace vangers::core
