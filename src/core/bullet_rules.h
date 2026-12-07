#ifndef VANGERS_CORE_BULLET_RULES_H
#define VANGERS_CORE_BULLET_RULES_H

namespace vangers::core {

// Mirrors BULLET_EVENT_ID handled by BulletObject::Event.
enum class BulletEvent {
	MapDestroy = 0,
	LifeTimeDestroy,
	Touch,
	HideLifeTimeDestroy,
	HideMapDestroy,
};

// Mirrors BULLET_SHOW_TYPE_ID.
enum class BulletShowType {
	Particle = 0,
	FireBall,
	Deform,
	Dust,
	Crater,
	JumpBall,
	Laser,
};

struct BulletImpactContext {
	bool map_destruction_mode = false;
	bool terrain_present = false;
	bool water = false;
	bool tnt_enabled = false;
	bool crater_available = false;
	bool rnd_zero = false;
	bool world_glorx = false;
};

// Effect requests produced by one bullet impact. The engine still owns the
// particle/crater/audio objects; this plan only decides which requests happen.
struct BulletImpactPlan {
	bool water_deform = false;
	bool water_particles = false;
	bool dust_particles = false;
	bool touch_particles = false;
	bool timed_dust_particles = false;
	bool crater = false;
	bool fireball_destroy = false;
	bool fireball_linger = false;
	bool fireball = false;
	bool explosion = false;
};

BulletImpactPlan PlanBulletImpact(
	BulletEvent event,
	BulletShowType show,
	const BulletImpactContext &context
);

enum class JumpBallCrater {
	Crater03,
	Crater10,
};

struct JumpBallImpactPlan {
	JumpBallCrater crater = JumpBallCrater::Crater10;
	bool water_only = true;
	bool explosion = false;
	bool fireball = false;
};

// Control jump balls leave a small crater and a fireball; normal jump balls
// leave a large crater and an explosion.
JumpBallImpactPlan PlanJumpBallImpact(bool control_mode);

// BulletObject::Touch impulse mode divisors.
constexpr int kBulletImpulsePower = 9 << 14;
constexpr int kBulletImpulseArm = 5 << 16;

struct BulletImpulsePlan {
	bool apply = false;
	bool crater_delta = false;
	int power = 0;
	int arm = 0;
};

// BulletObject::Touch impulse mode: the tail delta carries power/(9<<14) and
// power/(5<<16); crater bullets push straight up with four times the impulse.
BulletImpulsePlan PlanBulletImpulse(
	bool impulse_mode,
	bool crater_show,
	int power
);

struct JumpBallQuantPlan {
	int power = 0;
	bool disconnect = false;
};

// JumpBallObject::Quant: power decays by DeltaPower while positive; an
// invisible ball disconnects.
JumpBallQuantPlan PlanJumpBallQuant(
	bool visible,
	int power,
	int delta_power
);

struct JumpBallTouchPlan {
	bool hit = false;
	bool control = false;
	bool impulse = false;
};

// JumpBallObject::Touch on a vanger: control balls use explosion 02 and push
// the target with a random impulse; normal balls use explosion 03.
JumpBallTouchPlan PlanJumpBallTouch(bool beebonation, bool control_mode);

struct BulletTouchPlan {
	bool hit = false;
	bool ai_event = false;
	bool camera_impulse = false;
	bool collision = false;
	bool touch_event = false;
};

// BulletObject::Touch on a vanger: beebonated targets ignore the hit. Every
// hit raises the AI collision event when the bullet has an owner, damages the
// target, requests camera impulse for an active crater and raises the touch
// event unless UNTOUCH is set.
BulletTouchPlan PlanBulletVangerTouch(
	bool beebonation,
	bool has_owner,
	bool crater_show,
	bool active,
	bool untouch_mode
);

// Palladium pushes nearby jump balls with 30 * (radius - distance) / radius.
int PalladiumImpulse(int radius, int distance);

struct DestroyEffectMediaPlan {
	bool deform = false;
	bool water_particles = false;
	bool explosion = false;
	bool fireball = false;
	bool crater = false;
};

// CreateDestroyEffect medium split: water gets a deform and splash particles;
// land prefers an explosion over a fireball; a crater is independent.
DestroyEffectMediaPlan PlanDestroyEffectMedia(
	bool water,
	bool has_deform,
	bool has_explosion,
	bool has_fireball,
	bool has_crater
);

} // namespace vangers::core

#endif // VANGERS_CORE_BULLET_RULES_H
