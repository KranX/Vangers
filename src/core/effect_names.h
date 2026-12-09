#ifndef VANGERS_CORE_EFFECT_NAMES_H
#define VANGERS_CORE_EFFECT_NAMES_H

#include <cstddef>

namespace vangers::core {

// Script-facing names for the legacy particle effects. The numeric ids are the
// EFFECT_VALUE values from sound/hsound.h; the live intents unit asserts that
// mapping against the enum so this table cannot drift silently.
struct NamedEffect {
	const char *name;
	int legacy_id;
};

inline constexpr NamedEffect kNamedEffects[] = {
	{"explosion_cruster", 9},
	{"explosion", 7},
	{"collision", 10},
	{"shot", 11},
	{"pick", 29},
	{"drop", 30},
	{"crash", 44},
	{"thunder", 56},
	{"checkpoint", 60},
};

inline constexpr std::size_t kNamedEffectCount =
	sizeof(kNamedEffects) / sizeof(kNamedEffects[0]);

} // namespace vangers::core

#endif // VANGERS_CORE_EFFECT_NAMES_H
