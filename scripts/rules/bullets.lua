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
