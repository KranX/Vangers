-- Bullet impact effect requests. The engine still owns particles, craters and
-- audio; this module only mirrors core::PlanBulletImpact.
vangers.rules = vangers.rules or {}
vangers.rules.bullets = vangers.rules.bullets or {}

local event = {
	map_destroy = 0,
	life_time_destroy = 1,
	touch = 2,
	hide_life_time_destroy = 3,
	hide_map_destroy = 4,
}

local show = {
	particle = 0,
	fireball = 1,
	deform = 2,
	dust = 3,
	crater = 4,
	jumpball = 5,
	laser = 6,
}

vangers.rules.bullets.event = event
vangers.rules.bullets.show = show

local function empty_plan()
	return {
		water_deform = false,
		water_particles = false,
		dust_particles = false,
		touch_particles = false,
		timed_dust_particles = false,
		crater = false,
		fireball_destroy = false,
		fireball_linger = false,
		fireball = false,
		explosion = false,
	}
end

local function water_or_dust(plan, context, timed)
	if context.water then
		-- Legacy RND(2) is evaluated in every world before the GLORX check.
		plan.water_deform = context.rnd_zero or not context.world_glorx
		plan.water_particles = true
	elseif timed then
		plan.timed_dust_particles = true
	else
		plan.dust_particles = true
	end
end

function vangers.rules.bullets.impact(event_id, show_id, context)
	assert(math.type(event_id) == "integer", "event_id must be an integer")
	assert(math.type(show_id) == "integer", "show_id must be an integer")
	assert(type(context) == "table", "context must be a table")

	local plan = empty_plan()
	if event_id == event.map_destroy then
		if context.tnt_enabled then
			return plan
		end
		if show_id == show.particle then
			if not context.terrain_present then
				return plan
			end
			water_or_dust(plan, context, false)
			plan.crater = context.crater_available
		elseif show_id == show.fireball then
			plan.fireball_destroy = true
		elseif show_id == show.laser then
			plan.crater = context.crater_available
		end
	elseif event_id == event.life_time_destroy then
		if context.map_destruction_mode then
			if show_id == show.particle and context.terrain_present then
				water_or_dust(plan, context, true)
			end
			plan.crater = context.crater_available
		elseif show_id == show.fireball then
			plan.fireball_linger = true
		end
	elseif event_id == event.touch then
		if show_id == show.particle then
			plan.touch_particles = true
		elseif show_id == show.fireball then
			plan.fireball = true
		elseif show_id == show.laser then
			plan.explosion = true
		elseif show_id == show.crater then
			plan.crater = context.crater_available
		end
	end
	return plan
end

vangers.rules.bullets.impulse_power = 9 * 16384
vangers.rules.bullets.impulse_arm = 5 * 65536

local function truncate(value)
	if value >= 0 then
		return math.floor(value)
	end
	return math.ceil(value)
end

-- BulletObject::Touch impulse mode: the tail delta carries
-- power/(9<<14) and power/(5<<16); crater bullets push straight up with four
-- times the impulse.
function vangers.rules.bullets.plan_bullet_impulse(impulse_mode, crater_show, power)
	assert(type(impulse_mode) == "boolean", "impulse_mode must be a boolean")
	assert(type(crater_show) == "boolean", "crater_show must be a boolean")
	assert(math.type(power) == "integer", "power must be an integer")
	local plan = { apply = false, crater_delta = false, power = 0, arm = 0 }
	if not impulse_mode then
		return plan
	end
	plan.apply = true
	plan.crater_delta = crater_show
	local power_div = vangers.rules.bullets.impulse_power
	local arm_div = vangers.rules.bullets.impulse_arm
	if crater_show then
		plan.power = truncate((4 * power) / power_div)
		plan.arm = truncate((4 * power) / arm_div)
	else
		plan.power = truncate(power / power_div)
		plan.arm = truncate(power / arm_div)
	end
	return plan
end

-- JumpBallObject::Quant: power decays by delta while positive; an invisible
-- ball disconnects.
function vangers.rules.bullets.plan_jump_ball_quant(visible, power, delta_power)
	assert(type(visible) == "boolean", "visible must be a boolean")
	assert(math.type(power) == "integer", "power must be an integer")
	assert(math.type(delta_power) == "integer", "delta_power must be an integer")
	local plan = { power = power, disconnect = not visible }
	if plan.power > delta_power then
		plan.power = plan.power - delta_power
	end
	return plan
end

-- JumpBallObject::Touch on a vanger.
function vangers.rules.bullets.plan_jump_ball_touch(beebonation, control_mode)
	assert(type(beebonation) == "boolean", "beebonation must be a boolean")
	assert(type(control_mode) == "boolean", "control_mode must be a boolean")
	local plan = { hit = not beebonation, control = false, impulse = false }
	if plan.hit then
		plan.control = control_mode
		plan.impulse = control_mode
	end
	return plan
end

-- BulletObject::Touch on a vanger.
function vangers.rules.bullets.plan_bullet_vanger_touch(
	beebonation,
	has_owner,
	crater_show,
	active,
	untouch_mode
)
	assert(type(beebonation) == "boolean", "beebonation must be a boolean")
	assert(type(has_owner) == "boolean", "has_owner must be a boolean")
	assert(type(crater_show) == "boolean", "crater_show must be a boolean")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(untouch_mode) == "boolean", "untouch_mode must be a boolean")
	local plan = {
		hit = not beebonation,
		ai_event = false,
		camera_impulse = false,
		collision = false,
		touch_event = false,
	}
	if plan.hit then
		plan.ai_event = has_owner
		plan.camera_impulse = crater_show and active
		plan.collision = true
		plan.touch_event = not untouch_mode
	end
	return plan
end

vangers.rules.bullets.jump_ball_crater = {
	small = "crater03",
	large = "crater10",
}

-- Control jump balls leave a small crater and a fireball; normal jump balls
-- leave a large crater and an explosion.
function vangers.rules.bullets.jump_ball_impact(control_mode)
	assert(type(control_mode) == "boolean", "control_mode must be a boolean")
	local crater = vangers.rules.bullets.jump_ball_crater
	if control_mode then
		return {
			crater = crater.small,
			water_only = true,
			explosion = false,
			fireball = true,
		}
	end
	return {
		crater = crater.large,
		water_only = true,
		explosion = true,
		fireball = false,
	}
end

-- Palladium pushes nearby jump balls with 30 * (radius - distance) / radius.
function vangers.rules.bullets.palladium_impulse(radius, distance)
	assert(math.type(radius) == "integer", "radius must be an integer")
	assert(math.type(distance) == "integer", "distance must be an integer")
	if radius == 0 then
		return 0
	end
	local value = 30 * (radius - distance) / radius
	if value >= 0 then
		return math.floor(value)
	end
	return math.ceil(value)
end
