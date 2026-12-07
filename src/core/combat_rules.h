#ifndef VANGERS_CORE_COMBAT_RULES_H
#define VANGERS_CORE_COMBAT_RULES_H

namespace vangers::core {

struct DamageResult {
	int armor = 0;
	int energy = 0;
};

// BulletCollision scaling: when the unit is scaled, damage grows as
//   power * 2 * original_scale_size / (original_scale_size - scale_size)
// rounded to the nearest integer. Equal sizes skip the scaling entirely.
int ScaleBulletPower(int power, int original_scale_size, int scale_size);

// BulletCollision: energy absorbs damage first, the remainder spills into
// armor. Active units clamp armor at zero; sleeping units keep the negative
// value so the item tick can destroy them.
DamageResult ApplyBulletDamage(
	int armor,
	int energy,
	int power,
	int original_scale_size,
	int scale_size,
	bool clamp_armor
);

// DestroyCollision: direct armor damage, always clamped at zero.
int ApplyCollisionDamage(int armor, int damage);

// VangerUnit::GetAllert threat comparison. target_weapon_rate is the summed
// per-tick rate of the target's guns; weapon_delta is the observer's own sum.
int WeaponAllert(
	int armor,
	int energy,
	int target_armor,
	int target_energy,
	int weapon_delta,
	int target_weapon_rate
);

enum class DestroyEffectPlacement {
	None,
	Center,
	Up,
	Down,
};

// Effect intents for one VangerUnit::Destroy phase while the unit is in the
// air. `effect` is 0, 1 (EFF_EXPLOSION01) or 3 (EFF_EXPLOSION03).
struct DestroyEffectPlan {
	bool explosion = false;
	int effect = 0;
	DestroyEffectPlacement placement = DestroyEffectPlacement::None;
	int power = 0;
	int deform = 0;
	bool environment = false;
	bool model_explosion = false;
	bool crater = false;
};

DestroyEffectPlan PlanDestroyEffect(
	int phase,
	int destroy_class,
	bool ground_contact
);

} // namespace vangers::core

#endif // VANGERS_CORE_COMBAT_RULES_H
