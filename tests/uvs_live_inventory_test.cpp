#include "uvs/live_inventory.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

} // namespace

int main() {
	using vangers::uvs::FitsItemBox;

	const int box[4] = {2, 2, 2, 2};
	const int empty[4] = {0, 0, 0, 0};
	Check(FitsItemBox(box, empty, 0, 2), "two small items fit");
	Check(!FitsItemBox(box, empty, 0, 3), "three small items do not fit");
	Check(FitsItemBox(box, empty, 3, 2), "large items use the largest box");

	const int spill_box[4] = {2, 2, 0, 0};
	Check(FitsItemBox(spill_box, empty, 1, 4), "unused small slots spill into the next box");
	Check(!FitsItemBox(spill_box, empty, 1, 5), "spilled capacity is bounded");
	const int full_small[4] = {2, 0, 0, 0};
	Check(FitsItemBox(spill_box, full_small, 1, 2), "only the next box remains");
	Check(!FitsItemBox(spill_box, full_small, 1, 3), "a full small box does not spill");

	const int zero_large[4] = {2, 2, 0, 0};
	const int used_small[4] = {1, 0, 0, 0};
	Check(FitsItemBox(zero_large, used_small, 0, 1), "used slots are accounted for");
	Check(!FitsItemBox(zero_large, used_small, 0, 2), "used slots cannot be exceeded");

	const int full[4] = {1, 0, 0, 0};
	const int one_used[4] = {1, 0, 0, 0};
	Check(FitsItemBox(full, one_used, 0, 0), "zero items fit in a full box");
	Check(!FitsItemBox(full, one_used, 0, 1), "no room in a full box");

	Check(!FitsItemBox(box, empty, -1, 1), "negative slot size is invalid");
	Check(!FitsItemBox(box, empty, 4, 1), "slot size above three is invalid");
	Check(!FitsItemBox(box, empty, 0, -1), "negative count is invalid");

	return failures == 0 ? 0 : 1;
}
