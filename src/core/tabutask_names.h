#ifndef VANGERS_CORE_TABUTASK_NAMES_H
#define VANGERS_CORE_TABUTASK_NAMES_H

#include <cstddef>
#include <string_view>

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

inline const char *TabutaskWorkName(int work_id) {
	for (const NamedTabutask &task : kNamedTabutasks) {
		if (task.legacy_id == work_id) {
			return task.name;
		}
	}
	return nullptr;
}

inline int TabutaskWorkId(std::string_view name) {
	for (const NamedTabutask &task : kNamedTabutasks) {
		if (name == task.name) {
			return task.legacy_id;
		}
	}
	return -1;
}

// Script-facing names for UVS_TARGET values. They are only used to describe a
// task in hook contexts; they are not registered as type records.
struct NamedTabutaskTarget {
	const char *name;
	int legacy_id;
};

inline constexpr NamedTabutaskTarget kNamedTabutaskTargets[] = {
	{"escave", 1},
	{"spot", 2},
	{"passage", 3},
	{"dolly", 4},
	{"vanger", 5},
	{"item", 6},
	{"fly_farmer", 7},
	{"beeb", 8},
	{"grib", 9},
	{"raffa", 10},
	{"hive", 11},
	{"crypt", 12},
	{"vangers", 13},
	{"race", 14},
	{"whirlpool", 15},
	{"swamp", 16},
	{"shield", 17},
	{"none", 18},
};

inline constexpr std::size_t kNamedTabutaskTargetCount =
	sizeof(kNamedTabutaskTargets) / sizeof(kNamedTabutaskTargets[0]);

inline const char *TabutaskTargetName(int target_id) {
	for (const NamedTabutaskTarget &target : kNamedTabutaskTargets) {
		if (target.legacy_id == target_id) {
			return target.name;
		}
	}
	return nullptr;
}

inline int TabutaskTargetId(std::string_view name) {
	for (const NamedTabutaskTarget &target : kNamedTabutaskTargets) {
		if (name == target.name) {
			return target.legacy_id;
		}
	}
	return -1;
}

} // namespace vangers::core

#endif // VANGERS_CORE_TABUTASK_NAMES_H
