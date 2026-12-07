#include "core/bullet_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

int PlanBits(const vangers::core::BulletImpactPlan &plan) {
	return (plan.water_deform ? 1 : 0) |
		(plan.water_particles ? 2 : 0) |
		(plan.dust_particles ? 4 : 0) |
		(plan.touch_particles ? 8 : 0) |
		(plan.timed_dust_particles ? 16 : 0) |
		(plan.crater ? 32 : 0) |
		(plan.fireball_destroy ? 64 : 0) |
		(plan.fireball_linger ? 128 : 0) |
		(plan.fireball ? 256 : 0) |
		(plan.explosion ? 512 : 0);
}

std::string Bool(bool value) {
	return value ? "true" : "false";
}

std::string LuaContext(const vangers::core::BulletImpactContext &context) {
	return "{map_destruction_mode=" + Bool(context.map_destruction_mode) +
		",terrain_present=" + Bool(context.terrain_present) +
		",water=" + Bool(context.water) +
		",tnt_enabled=" + Bool(context.tnt_enabled) +
		",crater_available=" + Bool(context.crater_available) +
		",rnd_zero=" + Bool(context.rnd_zero) +
		",world_glorx=" + Bool(context.world_glorx) + "}";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/bullets.lua", &error), "load bullet rules", error);
	Check(
		engine.LoadString(
			"function bullet_impact(event, show, context) "
			"local p = vangers.rules.bullets.impact(event, show, context); "
			"bullet_bits = (p.water_deform and 1 or 0) + "
			"(p.water_particles and 2 or 0) + "
			"(p.dust_particles and 4 or 0) + "
			"(p.touch_particles and 8 or 0) + "
			"(p.timed_dust_particles and 16 or 0) + "
			"(p.crater and 32 or 0) + "
			"(p.fireball_destroy and 64 or 0) + "
			"(p.fireball_linger and 128 or 0) + "
			"(p.fireball and 256 or 0) + "
			"(p.explosion and 512 or 0) "
			"end "
			"function bullet_jumpball(control) "
			"local p = vangers.rules.bullets.jump_ball_impact(control) "
			"bullet_crater = p.crater "
			"bullet_water = p.water_only and 1 or 0 "
			"bullet_explosion = p.explosion and 1 or 0 "
			"bullet_fireball = p.fireball and 1 or 0 end "
			"function bullet_palladium(radius, distance) bullet_impulse = "
			"vangers.rules.bullets.palladium_impulse(radius, distance) end; "
			"function bullet_impulse_plan(mode, crater, power) local p = "
			"vangers.rules.bullets.plan_bullet_impulse(mode, crater, power) "
			"bullet_apply = p.apply and 1 or 0 "
			"bullet_crater_delta = p.crater_delta and 1 or 0 "
			"bullet_power = p.power bullet_arm = p.arm end; "
			"function bullet_jump_quant(visible, power, delta) local p = "
			"vangers.rules.bullets.plan_jump_ball_quant(visible, power, delta) "
			"bullet_power = p.power bullet_disconnect = p.disconnect and 1 or 0 end; "
			"function bullet_touch_gate(beeb, owner, crater, active, untouch) "
			"local p = vangers.rules.bullets.plan_bullet_vanger_touch("
			"beeb, owner, crater, active, untouch) "
			"bullet_hit = p.hit and 1 or 0 "
			"bullet_ai = p.ai_event and 1 or 0 "
			"bullet_camera = p.camera_impulse and 1 or 0 "
			"bullet_collision = p.collision and 1 or 0 "
			"bullet_touch_event = p.touch_event and 1 or 0 end; "
			"function bullet_jump_touch(beeb, control) local p = "
			"vangers.rules.bullets.plan_jump_ball_touch(beeb, control) "
			"bullet_hit = p.hit and 1 or 0 "
			"bullet_control = p.control and 1 or 0 "
			"bullet_impulse = p.impulse and 1 or 0 end",
			"bullet wrapper",
			&error
		),
		"define bullet wrapper",
		error
	);

	for (int event = 0; event <= 4; ++event) {
		for (int show = 0; show <= 6; ++show) {
			for (int mask = 0; mask < 128; ++mask) {
				core::BulletImpactContext context;
				context.map_destruction_mode = (mask & 1) != 0;
				context.terrain_present = (mask & 2) != 0;
				context.water = (mask & 4) != 0;
				context.tnt_enabled = (mask & 8) != 0;
				context.crater_available = (mask & 16) != 0;
				context.rnd_zero = (mask & 32) != 0;
				context.world_glorx = (mask & 64) != 0;

				const core::BulletImpactPlan expected = core::PlanBulletImpact(
					static_cast<core::BulletEvent>(event),
					static_cast<core::BulletShowType>(show),
					context
				);
				const std::string call = "bullet_impact(" + std::to_string(event) + ", " +
					std::to_string(show) + ", " + LuaContext(context) + ")";
				if (!engine.LoadString(call, "bullet decision", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(engine, "bullet_bits", &actual, &error)) {
					continue;
				}
				const int expected_bits = PlanBits(expected);
				Check(
					static_cast<int>(actual) == expected_bits,
					"bullet impact shadow " + call,
					std::to_string(static_cast<int>(actual)) + " != " +
						std::to_string(expected_bits)
				);
			}
		}
	}

	for (int control = 0; control < 2; ++control) {
		const core::JumpBallImpactPlan expected =
			core::PlanJumpBallImpact(control != 0);
		const std::string call =
			"bullet_jumpball(" + std::string(control ? "true" : "false") + ")";
		if (!engine.LoadString(call, "bullet jumpball", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double water = 0;
		double explosion = 0;
		double fireball = 0;
		if (!Eval(engine, "bullet_water", &water, &error) ||
			!Eval(engine, "bullet_explosion", &explosion, &error) ||
			!Eval(engine, "bullet_fireball", &fireball, &error)) {
			continue;
		}
		const char *crater =
			expected.crater == core::JumpBallCrater::Crater03 ? "crater03" : "crater10";
		double crater_ok = 0;
		if (!Eval(
				engine,
				"(bullet_crater == '" + std::string(crater) + "' and 1 or 0)",
				&crater_ok,
				&error
			)) {
			continue;
		}
		Check(
			crater_ok == 1.0 && (water != 0.0) == expected.water_only &&
				(explosion != 0.0) == expected.explosion &&
				(fireball != 0.0) == expected.fireball,
			"jumpball impact shadow " + call
		);
	}

	const int impulse_powers[] = {
		-1,
		0,
		1,
		core::kBulletImpulsePower - 1,
		core::kBulletImpulsePower,
		core::kBulletImpulsePower + 1,
		core::kBulletImpulseArm,
		4 * core::kBulletImpulsePower,
	};
	for (int mode = 0; mode < 2; ++mode) {
		for (int crater = 0; crater < 2; ++crater) {
			for (int power : impulse_powers) {
				const core::BulletImpulsePlan expected =
					core::PlanBulletImpulse(mode != 0, crater != 0, power);
				const std::string call = "bullet_impulse_plan(" +
					std::string(mode ? "true" : "false") + ", " +
					std::string(crater ? "true" : "false") + ", " +
					std::to_string(power) + ")";
				if (!engine.LoadString(call, "bullet impulse plan", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double apply = 0;
				double crater_delta = 0;
				double actual_power = 0;
				double actual_arm = 0;
				if (!Eval(engine, "bullet_apply", &apply, &error) ||
					!Eval(engine, "bullet_crater_delta", &crater_delta, &error) ||
					!Eval(engine, "bullet_power", &actual_power, &error) ||
					!Eval(engine, "bullet_arm", &actual_arm, &error)) {
					continue;
				}
				Check(
					(apply != 0.0) == expected.apply &&
						(crater_delta != 0.0) == expected.crater_delta &&
						actual_power == expected.power &&
						actual_arm == expected.arm,
					"bullet impulse shadow " + call
				);
			}
		}
	}

	for (int visible = 0; visible < 2; ++visible) {
		for (int power : {-5, 0, 3}) {
			for (int delta : {0, 2, 5}) {
				const core::JumpBallQuantPlan expected =
					core::PlanJumpBallQuant(visible != 0, power, delta);
				const std::string call = "bullet_jump_quant(" +
					std::string(visible ? "true" : "false") + ", " +
					std::to_string(power) + ", " + std::to_string(delta) + ")";
				if (!engine.LoadString(call, "bullet jump quant", &error)) {
					continue;
				}
				double actual_power = 0;
				double disconnect = 0;
				if (!Eval(engine, "bullet_power", &actual_power, &error) ||
					!Eval(engine, "bullet_disconnect", &disconnect, &error)) {
					continue;
				}
				Check(
					actual_power == expected.power &&
						(disconnect != 0.0) == expected.disconnect,
					"jump ball quant shadow " + call
				);
			}
		}
	}

	for (int mask = 0; mask < 32; ++mask) {
		const bool beebonation = (mask & 1) != 0;
		const bool has_owner = (mask & 2) != 0;
		const bool crater = (mask & 4) != 0;
		const bool active = (mask & 8) != 0;
		const bool untouch = (mask & 16) != 0;
		const core::BulletTouchPlan expected = core::PlanBulletVangerTouch(
			beebonation,
			has_owner,
			crater,
			active,
			untouch
		);
		const std::string call = "bullet_touch_gate(" + Bool(beebonation) + ", " +
			Bool(has_owner) + ", " + Bool(crater) + ", " + Bool(active) + ", " +
			Bool(untouch) + ")";
		if (!engine.LoadString(call, "bullet touch gate", &error)) {
			continue;
		}
		double hit = 0;
		double ai = 0;
		double camera = 0;
		double collision = 0;
		double touch = 0;
		if (!Eval(engine, "bullet_hit", &hit, &error) ||
			!Eval(engine, "bullet_ai", &ai, &error) ||
			!Eval(engine, "bullet_camera", &camera, &error) ||
			!Eval(engine, "bullet_collision", &collision, &error) ||
			!Eval(engine, "bullet_touch_event", &touch, &error)) {
			continue;
		}
		Check(
			(hit != 0.0) == expected.hit &&
				(ai != 0.0) == expected.ai_event &&
				(camera != 0.0) == expected.camera_impulse &&
				(collision != 0.0) == expected.collision &&
				(touch != 0.0) == expected.touch_event,
			"bullet touch gate shadow " + call
		);
	}

	for (int beeb = 0; beeb < 2; ++beeb) {
		for (int control = 0; control < 2; ++control) {
			const core::JumpBallTouchPlan expected =
				core::PlanJumpBallTouch(beeb != 0, control != 0);
			const std::string call = "bullet_jump_touch(" +
				std::string(beeb ? "true" : "false") + ", " +
				std::string(control ? "true" : "false") + ")";
			if (!engine.LoadString(call, "bullet jump touch", &error)) {
				continue;
			}
			double hit = 0;
			double actual_control = 0;
			double impulse = 0;
			if (!Eval(engine, "bullet_hit", &hit, &error) ||
				!Eval(engine, "bullet_control", &actual_control, &error) ||
				!Eval(engine, "bullet_impulse", &impulse, &error)) {
				continue;
			}
			Check(
				(hit != 0.0) == expected.hit &&
					(actual_control != 0.0) == expected.control &&
					(impulse != 0.0) == expected.impulse,
				"jump ball touch shadow " + call
			);
		}
	}

	for (int radius : {0, 1, 64, 512}) {
		for (int distance : {-10, 0, 1, 64, 512}) {
			const int expected = core::PalladiumImpulse(radius, distance);
			const std::string call = "bullet_palladium(" +
				std::to_string(radius) + ", " + std::to_string(distance) + ")";
			if (!engine.LoadString(call, "bullet palladium", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (Eval(engine, "bullet_impulse", &actual, &error)) {
				Check(actual == expected, "palladium impulse shadow " + call);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
