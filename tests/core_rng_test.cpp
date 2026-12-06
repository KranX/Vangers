#include "core/rng.h"

#include <cstdint>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

} // namespace

int main() {
	using vangers::core::NextRandom;
	using vangers::core::RandomSeedForName;

	// Fixed legacy-compatible vectors. These guard the shared algorithm used by
	// the Lua host and any future renderer-free caller.
	std::uint32_t state = 42;
	const std::uint32_t expected[] = {
		11355432u,
		2836018348u,
		476557059u,
		3648046016u,
		3759983556u,
	};
	for (std::uint32_t value : expected) {
		Check(NextRandom(state) == value, "xorshift vector", std::to_string(value));
	}

	Check(RandomSeedForName("shop") == 2823282857u, "shop seed");
	Check(RandomSeedForName("") == 2166136261u, "empty seed");
	Check(RandomSeedForName("script") == 540962730u, "script seed");

	std::uint32_t zero = 0;
	Check(NextRandom(zero) != 0, "zero state is normalized");

	// Independent streams must not share state.
	std::uint32_t left_first_seed = RandomSeedForName("left");
	std::uint32_t right_first_seed = RandomSeedForName("right");
	const std::uint32_t left_first = NextRandom(left_first_seed);
	const std::uint32_t right_first = NextRandom(right_first_seed);
	Check(left_first != right_first, "independent streams differ");
	std::uint32_t left_replay = RandomSeedForName("left");
	Check(left_first == NextRandom(left_replay), "left stream order is stable");
	std::uint32_t right_replay = RandomSeedForName("right");
	Check(right_first == NextRandom(right_replay), "right stream order is stable");

	return failures == 0 ? 0 : 1;
}
