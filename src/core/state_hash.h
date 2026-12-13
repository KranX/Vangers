#ifndef VANGERS_CORE_STATE_HASH_H
#define VANGERS_CORE_STATE_HASH_H

#include "universe.h"

#include <cstdint>
#include <string_view>

namespace vangers::core {

// Stable FNV-1a 64-bit hasher for replay and state-diff diagnostics. It is
// deliberately independent of the RNG streams and never feeds gameplay
// decisions. Integers are mixed little-endian so hashes match on every
// supported platform.
class StateHasher {
  public:
	void Reset() noexcept {
		value_ = kOffsetBasis;
	}
	void AddByte(std::uint8_t byte) noexcept {
		value_ ^= byte;
		value_ *= kPrime;
	}
	void AddBool(bool value) noexcept {
		AddByte(value ? 1 : 0);
	}
	void AddInt(int value) noexcept {
		AddUInt32(static_cast<std::uint32_t>(value));
	}
	void AddUInt32(std::uint32_t value) noexcept;
	void AddUInt64(std::uint64_t value) noexcept;
	void AddString(std::string_view value) noexcept;

	std::uint64_t Value() const noexcept {
		return value_;
	}

  private:
	static constexpr std::uint64_t kOffsetBasis = 14695981039346656037ull;
	static constexpr std::uint64_t kPrime = 1099511628211ull;

	std::uint64_t value_ = kOffsetBasis;
};

void HashInventory(StateHasher &hash, const Inventory &inventory);
void HashShop(StateHasher &hash, const Shop &shop);
void HashActor(StateHasher &hash, const ActorState &actor);

} // namespace vangers::core

#endif // VANGERS_CORE_STATE_HASH_H
