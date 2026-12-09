#ifndef VANGERS_CORE_TABUTASK_NAMES_H
#define VANGERS_CORE_TABUTASK_NAMES_H

#include <cstddef>

namespace vangers::core {

// Script-facing names for UVS_TABUTASK_WORK handlers. These are the work/
// condition slots the tabutask driver dispatches on; concrete task offers stay
// in the legacy tabutask.prm data.
struct NamedTabutask {
	const char *name;
	int legacy_id;
};

inline constexpr NamedTabutask kNamedTabutasks[] = {
	{"kill", 0},
	{"defense", 1},
	{"go_out", 2},
	{"deliver", 3},
	{"deliver_one", 4},
	{"go_without_damage", 5},
	{"go_without_grib", 6},
	{"go_fly", 7},
	{"change_cycle", 8},
	{"shot_any", 9},
	{"end_race_raffa", 10},
	{"end_race", 11},
	{"end_race_weapon", 12},
	{"kill_beeb", 13},
	{"kill_gold_beeb", 14},
	{"deliver_or", 15},
	{"deliver_bad_cirt", 16},
	{"ark_noy", 17},
	{"end_cycle_in_water", 18},
	{"none", 19},
};

inline constexpr std::size_t kNamedTabutaskCount =
	sizeof(kNamedTabutasks) / sizeof(kNamedTabutasks[0]);

} // namespace vangers::core

#endif // VANGERS_CORE_TABUTASK_NAMES_H
