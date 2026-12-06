#include "armor_rules.h"

namespace vangers::core {

namespace {
constexpr int kGluekArmorStep = 10 << 16;
}

int ArmorAlarmThreshold(int max_armor) {
	return 2 * max_armor / 3;
}

bool IsLowArmor(int armor, int max_armor) {
	return armor < ArmorAlarmThreshold(max_armor);
}

int RepairArmor(int armor, int max_armor, int step) {
	armor += step;
	if (armor > max_armor) {
		return max_armor;
	}
	if (armor < 0) {
		return 0;
	}
	return armor;
}

int RepairGluekArmor(int armor, int max_armor) {
	return RepairArmor(armor, max_armor, kGluekArmorStep);
}

} // namespace vangers::core
