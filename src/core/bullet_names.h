#ifndef VANGERS_CORE_BULLET_NAMES_H
#define VANGERS_CORE_BULLET_NAMES_H

#include <cstddef>

namespace vangers::core {

// Script-facing names for the legacy BULLET_TYPE_ID values. Keep the order and
// ids in sync with units/items.h; the ids are part of the base save/network
// contract.
struct NamedBullet {
	const char *name;
	int legacy_id;
};

inline constexpr NamedBullet kNamedBullets[] = {
	{"chain_gun", 0},
	{"rocket", 1},
	{"fireball", 2},
	{"terminator", 3},
	{"jumpball", 4},
	{"laser", 5},
	{"horde", 6},
	{"hypnotise", 7},
};

inline constexpr std::size_t kNamedBulletCount =
	sizeof(kNamedBullets) / sizeof(kNamedBullets[0]);

} // namespace vangers::core

#endif // VANGERS_CORE_BULLET_NAMES_H
