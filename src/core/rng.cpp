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

std::uint32_t LegacyNextRandom(std::uint32_t &state) noexcept {
	state ^= state >> 3;
	state ^= state << 28;
	state &= 0x7FFFFFFFu;
	return state;
}

std::uint32_t LegacyRandom(std::uint32_t &state, std::uint32_t limit) noexcept {
	const std::uint32_t value = LegacyNextRandom(state);
	return limit == 0 ? 0 : value % limit;
}

std::uint32_t LegacySeedForName(std::string_view name) noexcept {
	const std::uint32_t seed = RandomSeedForName(name) & 0x7FFFFFFFu;
	return seed != 0 ? seed : 0x1234567u;
}

} // namespace vangers::core
