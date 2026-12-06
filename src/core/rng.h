#ifndef VANGERS_CORE_RNG_H
#define VANGERS_CORE_RNG_H

#include <cstdint>
#include <string_view>

namespace vangers::core {

// Shared deterministic xorshift generator used by the scripting host and
// renderer-free systems. Zero states are normalized so a stream never stalls.
std::uint32_t NextRandom(std::uint32_t &state) noexcept;

// FNV-1a seed for a named stream. Zero is normalized to a nonzero constant.
std::uint32_t RandomSeedForName(std::string_view name) noexcept;

// Legacy Vangers `RND()` generator: 31-bit xorshift, state masked after every
// draw, and zero is a valid absorbing state. Use these when a migrated domain
// must reproduce the original `RND()` call order exactly.
std::uint32_t LegacyNextRandom(std::uint32_t &state) noexcept;

// Legacy `RND(limit)`: advances the state even when `limit` is zero and then
// returns zero. Limits are treated as unsigned.
std::uint32_t LegacyRandom(std::uint32_t &state, std::uint32_t limit) noexcept;

// FNV-1a seed reduced to 31 bits for a legacy stream name. Zero is replaced by
// a nonzero constant so a fresh named legacy stream always advances.
std::uint32_t LegacySeedForName(std::string_view name) noexcept;

} // namespace vangers::core

#endif // VANGERS_CORE_RNG_H
