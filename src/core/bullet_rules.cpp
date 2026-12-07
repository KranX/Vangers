#include "bullet_rules.h"

namespace vangers::core {

namespace {

BulletImpactPlan WaterOrDust(const BulletImpactContext &context, bool timed) {
	BulletImpactPlan plan;
	if (context.water) {
		// Legacy RND(2) is evaluated in every world, then the GLORX check is
		// applied; callers pass those two facts separately.
		plan.water_deform = context.rnd_zero || !context.world_glorx;
		plan.water_particles = true;
	} else {
		plan.dust_particles = !timed;
		plan.timed_dust_particles = timed;
	}
	return plan;
}

} // namespace

BulletImpactPlan PlanBulletImpact(
	BulletEvent event,
	BulletShowType show,
	const BulletImpactContext &context
) {
	BulletImpactPlan plan;
	switch (event) {
	case BulletEvent::MapDestroy:
		if (context.tnt_enabled) {
			return plan;
		}
		switch (show) {
		case BulletShowType::Particle:
			if (!context.terrain_present) {
				return plan;
			}
			plan = WaterOrDust(context, false);
			plan.crater = context.crater_available;
			return plan;
		case BulletShowType::FireBall:
			plan.fireball_destroy = true;
			return plan;
		case BulletShowType::Laser:
			plan.crater = context.crater_available;
			return plan;
		default:
			return plan;
		}
	case BulletEvent::LifeTimeDestroy:
		if (context.map_destruction_mode) {
			if (show == BulletShowType::Particle && context.terrain_present) {
				plan = WaterOrDust(context, true);
			}
			plan.crater = context.crater_available;
			return plan;
		}
		if (show == BulletShowType::FireBall) {
			plan.fireball_linger = true;
		}
		return plan;
	case BulletEvent::Touch:
		switch (show) {
		case BulletShowType::Particle:
			plan.touch_particles = true;
			break;
		case BulletShowType::FireBall:
			plan.fireball = true;
			break;
		case BulletShowType::Laser:
			plan.explosion = true;
			break;
		case BulletShowType::Crater:
			plan.crater = context.crater_available;
			break;
		default:
			break;
		}
		return plan;
	case BulletEvent::HideLifeTimeDestroy:
	case BulletEvent::HideMapDestroy:
		return plan;
	}
	return plan;
}

JumpBallImpactPlan PlanJumpBallImpact(bool control_mode) {
	JumpBallImpactPlan plan;
	if (control_mode) {
		plan.crater = JumpBallCrater::Crater03;
		plan.fireball = true;
	} else {
		plan.crater = JumpBallCrater::Crater10;
		plan.explosion = true;
	}
	return plan;
}

BulletImpulsePlan PlanBulletImpulse(
	bool impulse_mode,
	bool crater_show,
	int power
) {
	BulletImpulsePlan plan;
	if (!impulse_mode) {
		return plan;
	}
	plan.apply = true;
	plan.crater_delta = crater_show;
	if (crater_show) {
		plan.power = 4 * power / kBulletImpulsePower;
		plan.arm = 4 * power / kBulletImpulseArm;
	} else {
		plan.power = power / kBulletImpulsePower;
		plan.arm = power / kBulletImpulseArm;
	}
	return plan;
}

JumpBallQuantPlan PlanJumpBallQuant(
	bool visible,
	int power,
	int delta_power
) {
	JumpBallQuantPlan plan;
	plan.power = power;
	if (plan.power > delta_power) {
		plan.power -= delta_power;
	}
	plan.disconnect = !visible;
	return plan;
}

JumpBallTouchPlan PlanJumpBallTouch(bool beebonation, bool control_mode) {
	JumpBallTouchPlan plan;
	if (beebonation) {
		return plan;
	}
	plan.hit = true;
	plan.control = control_mode;
	plan.impulse = control_mode;
	return plan;
}

BulletTouchPlan PlanBulletVangerTouch(
	bool beebonation,
	bool has_owner,
	bool crater_show,
	bool active,
	bool untouch_mode
) {
	BulletTouchPlan plan;
	if (beebonation) {
		return plan;
	}
	plan.hit = true;
	plan.ai_event = has_owner;
	plan.camera_impulse = crater_show && active;
	plan.collision = true;
	plan.touch_event = !untouch_mode;
	return plan;
}

int PalladiumImpulse(int radius, int distance) {
	if (radius == 0) {
		return 0;
	}
	return 30 * (radius - distance) / radius;
}

DestroyEffectMediaPlan PlanDestroyEffectMedia(
	bool water,
	bool has_deform,
	bool has_explosion,
	bool has_fireball,
	bool has_crater
) {
	DestroyEffectMediaPlan plan;
	plan.crater = has_crater;
	if (water) {
		plan.deform = has_deform;
		plan.water_particles = true;
	} else {
		plan.explosion = has_explosion;
		plan.fireball = !has_explosion && has_fireball;
	}
	return plan;
}

} // namespace vangers::core
