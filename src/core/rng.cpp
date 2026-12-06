#include "rng.h"

namespace vangers::core {

std::uint32_t NextRandom(std::uint32_t &state) noexcept {
	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	if (state == 0) {
		state = 0x9E3779B9u;
	}
	return state;
}

std::uint32_t RandomSeedForName(std::string_view name) noexcept {
	std::uint32_t hash = 2166136261u;
	for (char character : name) {
		hash ^= static_cast<unsigned char>(character);
		hash *= 16777619u;
	}
	return hash != 0 ? hash : 0x9E3779B9u;
}

} // namespace vangers::core
