#include "live_inventory.h"

namespace vangers::uvs {

bool FitsItemBox(const int box[4], const int used[4], int item_size, int count) noexcept {
	if (item_size < 0 || item_size >= 4 || count < 0) {
		return false;
	}

	int capacity[4] = {box[0], box[1], box[2], box[3]};
	int occupied[4] = {used[0], used[1], used[2], used[3]};
	occupied[item_size] += count;

	for (int i = 0; i < 4; ++i) {
		if (occupied[i] > capacity[i]) {
			return false;
		}
		if (i != 3) {
			capacity[i + 1] += capacity[i] - occupied[i];
		}
	}
	return true;
}

} // namespace vangers::uvs
