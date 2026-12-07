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

struct WaterDestroyEffectPlan {
	bool particles = false;
	bool deform = false;
	bool explosion = false;
	bool environment = false;
};

// VangerUnit::Destroy water branch: phases with low bits set emit splash
// particles and a water deform; phase 11 also explodes and destroys the
// environment. Ground-contact cratering is rolled separately by the engine.
WaterDestroyEffectPlan PlanWaterDestroyEffect(int phase);

// VangerUnit::Destroy water crater: RND(15) < 5 only while touching ground.
bool WaterDestroyCrater(bool ground_contact, int roll15);

struct TargetCandidate {
	double x = 0.0;
	double y = 0.0;
	bool visible = false;
	bool is_owner = false;
};

struct TargetChoice {
	int index = -1;
	int distance = -1;
};

// InsectUnit::CreateInsect type roll: a zero gold roll selects type 2, else a
// zero middle roll selects type 1, otherwise type 0. The engine draws the
// middle roll only when the gold roll is nonzero, preserving legacy RNG order.
int PlanInsectType(int gold_roll, int middle_roll);

struct InsectTouchPlan {
	bool reward = false;
	int hot_bug_delta = 0;
	bool gold_event = false;
	bool beeb_event = false;
};

// InsectUnit::Touch vanger branch: only active vangers collect hot bugs; type 2
// beebs trigger GOLD_BEEB and every other type triggers BEEB.
InsectTouchPlan PlanInsectTouch(bool active, int beeb_type, int price);

struct VangerCollisionPlan {
	bool event = false;
	bool beeb_kill = false;
};

// VangerUnit::Touch: vanger-vanger collisions raise the AI event unless a
// remote inactive unit is ignored; a beebonated target loses energy, armor and
// external draw.
VangerCollisionPlan PlanVangerCollision(
	bool target_is_vanger,
	bool network,
	bool active,
	bool beebonation
);

// Shared nearest-visible-object scan used by Speetle and Terminator fire.
// Coordinates wrap at the map size; ties keep the earlier candidate.
TargetChoice SelectNearestVisibleTarget(
	double owner_x,
	double owner_y,
	double width,
	double height,
	const TargetCandidate *candidates,
	int count
);

} // namespace vangers::core

#endif // VANGERS_CORE_COMBAT_RULES_H
