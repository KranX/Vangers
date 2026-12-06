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

} // namespace vangers::core

#endif // VANGERS_CORE_RNG_H
