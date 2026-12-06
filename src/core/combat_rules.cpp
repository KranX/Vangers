#include "combat_rules.h"

#include <cmath>

namespace vangers::core {

int ScaleBulletPower(int power, int original_scale_size, int scale_size) {
	if (original_scale_size - scale_size) {
		return static_cast<int>(std::round(
			static_cast<double>(power) * 2.0 * original_scale_size /
			(original_scale_size - scale_size)
		));
	}
	return power;
}

DamageResult ApplyBulletDamage(
	int armor,
	int energy,
	int power,
	int original_scale_size,
	int scale_size,
	bool clamp_armor
) {
	const int scaled = ScaleBulletPower(power, original_scale_size, scale_size);
	DamageResult result;
	result.armor = armor;
	result.energy = energy - scaled;
	if (result.energy < 0) {
		result.armor += result.energy;
		result.energy = 0;
		if (clamp_armor && result.armor < 0) {
			result.armor = 0;
		}
	}
	return result;
}

int ApplyCollisionDamage(int armor, int damage) {
	armor -= damage;
	if (armor < 0) {
		armor = 0;
	}
	return armor;
}

} // namespace vangers::core
