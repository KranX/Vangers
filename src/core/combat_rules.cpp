#include "combat_rules.h"

#include "gameplay_decisions.h"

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

int PlanInsectType(int gold_roll, int middle_roll) {
	if (gold_roll == 0) {
		return 2;
	}
	if (middle_roll == 0) {
		return 1;
	}
	return 0;
}

InsectTouchPlan PlanInsectTouch(bool active, int beeb_type, int price) {
	InsectTouchPlan plan;
	plan.reward = active;
	if (!active) {
		return plan;
	}
	plan.hot_bug_delta = price;
	plan.gold_event = beeb_type == 2;
	plan.beeb_event = beeb_type != 2;
	return plan;
}

VangerCollisionPlan PlanVangerCollision(
	bool target_is_vanger,
	bool network,
	bool active,
	bool beebonation
) {
	VangerCollisionPlan plan;
	if (!target_is_vanger || (network && !active)) {
		return plan;
	}
	plan.event = true;
	plan.beeb_kill = beebonation;
	return plan;
}

WaterDestroyEffectPlan PlanWaterDestroyEffect(int phase) {
	WaterDestroyEffectPlan plan;
	if ((phase & 3) == 0) {
		return plan;
	}
	plan.particles = true;
	plan.deform = true;
	plan.explosion = phase == 11;
	plan.environment = phase == 11;
	return plan;
}

bool WaterDestroyCrater(bool ground_contact, int roll15) {
	return ground_contact && roll15 < 5;
}

DamageResult ApplyBulletDamage(
	int armor,
	int energy,
	int power,
	int original_scale_size,
	int scale_size,
	bool clamp_armor
) {
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->apply_bullet_damage) {
		if (const auto damage = decisions->apply_bullet_damage(
				armor,
				energy,
				power,
				original_scale_size,
				scale_size,
				clamp_armor
			)) {
			return *damage;
		}
	}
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
	if (const GameplayDecisions *decisions = CurrentGameplayDecisions();
		decisions != nullptr && decisions->apply_collision_damage) {
		if (const auto result = decisions->apply_collision_damage(armor, damage)) {
			return *result;
		}
	}
	armor -= damage;
	if (armor < 0) {
		armor = 0;
	}
	return armor;
}

int WeaponAllert(
	int armor,
	int energy,
	int target_armor,
	int target_energy,
	int weapon_delta,
	int target_weapon_rate
) {
	int s = target_weapon_rate;
	if (weapon_delta != 0) {
		if (s == 0) {
			s = 1;
		} else {
			s = ((armor + energy) / s) -
				((target_armor + target_energy) / weapon_delta);
		}
	} else {
		if (s != 0) {
			s = -(armor + energy) / s;
		} else {
			s = armor - target_armor;
		}
	}
	return s;
}

DestroyEffectPlan PlanDestroyEffect(
	int phase,
	int destroy_class,
	bool ground_contact
) {
	DestroyEffectPlan plan;
	const auto explosion = [&plan](
		int effect,
		DestroyEffectPlacement placement,
		int power,
		int deform
	) {
		plan.explosion = true;
		plan.effect = effect;
		plan.placement = placement;
		plan.power = power;
		plan.deform = deform;
	};

	switch (phase) {
	case 0:
		explosion(1, DestroyEffectPlacement::Up, 1 << 15, 0);
		break;
	case 3:
		if (destroy_class > 1) {
			explosion(1, DestroyEffectPlacement::Down, 1 << 15, 0);
		}
		break;
	case 5:
		switch (destroy_class) {
		case 0:
			explosion(3, DestroyEffectPlacement::Center, 1 << 15, 0);
			break;
		case 1:
			explosion(3, DestroyEffectPlacement::Center, 2 << 15, 0);
			break;
		case 2:
			explosion(3, DestroyEffectPlacement::Center, 2 << 15, 1 << 10);
			break;
		case 3:
			explosion(3, DestroyEffectPlacement::Center, 3 << 15, 1 << 10);
			break;
		}
		break;
	case 10:
		explosion(1, DestroyEffectPlacement::Down, 1 << 14, 0);
		plan.environment = true;
		break;
	case 11:
		if (destroy_class > 1) {
			explosion(1, DestroyEffectPlacement::Up, 3 << 15, 0);
		}
		plan.model_explosion = true;
		break;
	case 17:
		if (destroy_class > 0) {
			explosion(1, DestroyEffectPlacement::Down, 1 << 14, 0);
		}
		break;
	case 18:
		if (destroy_class > 2) {
			explosion(1, DestroyEffectPlacement::Up, 1 << 15, 1 << 11);
		}
		break;
	case 21:
		if (destroy_class > 1) {
			explosion(1, DestroyEffectPlacement::Up, 1 << 14, 0);
		}
		break;
	case 22:
		if (destroy_class > 0) {
			explosion(1, DestroyEffectPlacement::Up, 1 << 15, 0);
		}
		break;
	case 24:
		if (destroy_class > 2) {
			explosion(3, DestroyEffectPlacement::Center, 1 << 13, 3 << 10);
		}
		break;
	default:
		plan.crater = ground_contact;
		break;
	}
	return plan;
}

namespace {

int WrappedDistance(double v0, double v1, double size) {
	double d = v0 - v1;
	double ad = d < 0.0 ? -d : d;
	double dd = size - ad;
	if (ad <= dd) {
		return static_cast<int>(d);
	}
	return static_cast<int>(d < 0.0 ? d + size : d - size);
}

} // namespace

TargetChoice SelectNearestVisibleTarget(
	double owner_x,
	double owner_y,
	double width,
	double height,
	const TargetCandidate *candidates,
	int count
) {
	TargetChoice choice;
	for (int i = 0; i < count; ++i) {
		const TargetCandidate &candidate = candidates[i];
		if (!candidate.visible || candidate.is_owner) {
			continue;
		}
		const int dx = WrappedDistance(candidate.x, owner_x, width);
		const int dy = WrappedDistance(candidate.y, owner_y, height);
		const int distance = dx * dx + dy * dy;
		if (choice.distance == -1 || distance < choice.distance) {
			choice.index = i;
			choice.distance = distance;
		}
	}
	return choice;
}

} // namespace vangers::core
