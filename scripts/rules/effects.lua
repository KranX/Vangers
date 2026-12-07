-- Combat effect intents. The engine still owns explosion/crater objects; these
-- helpers only decide which requests happen.
vangers.rules = vangers.rules or {}
local effects = vangers.rules.effects or {}
vangers.rules.effects = effects

-- CreateDestroyEffect medium split.
function effects.plan_destroy_media(water, has_deform, has_explosion, has_fireball, has_crater)
	assert(type(water) == "boolean", "water must be a boolean")
	assert(type(has_deform) == "boolean", "has_deform must be a boolean")
	assert(type(has_explosion) == "boolean", "has_explosion must be a boolean")
	assert(type(has_fireball) == "boolean", "has_fireball must be a boolean")
	assert(type(has_crater) == "boolean", "has_crater must be a boolean")
	local plan = {
		deform = false,
		water_particles = false,
		explosion = false,
		fireball = false,
		crater = has_crater,
	}
	if water then
		plan.deform = has_deform
		plan.water_particles = true
	else
		plan.explosion = has_explosion
		plan.fireball = not has_explosion and has_fireball
	end
	return plan
end

effects.destroy_placement = {
	none = "none",
	center = "center",
	up = "up",
	down = "down",
}

-- VangerUnit::Destroy phase effects while the unit is in the air. `effect` is
-- 0, 1 (EFF_EXPLOSION01) or 3 (EFF_EXPLOSION03).
function effects.plan_destroy_effect(phase, destroy_class, ground_contact)
	assert(math.type(phase) == "integer", "phase must be an integer")
	assert(math.type(destroy_class) == "integer", "destroy_class must be an integer")
	assert(type(ground_contact) == "boolean", "ground_contact must be a boolean")

	local placement = effects.destroy_placement
	local plan = {
		explosion = false,
		effect = 0,
		placement = placement.none,
		power = 0,
		deform = 0,
		environment = false,
		model_explosion = false,
		crater = false,
	}
	local function explosion(effect, where, power, deform)
		plan.explosion = true
		plan.effect = effect
		plan.placement = where
		plan.power = power
		plan.deform = deform
	end

	if phase == 0 then
		explosion(1, placement.up, 1 << 15, 0)
	elseif phase == 3 then
		if destroy_class > 1 then
			explosion(1, placement.down, 1 << 15, 0)
		end
	elseif phase == 5 then
		if destroy_class == 0 then
			explosion(3, placement.center, 1 << 15, 0)
		elseif destroy_class == 1 then
			explosion(3, placement.center, 2 << 15, 0)
		elseif destroy_class == 2 then
			explosion(3, placement.center, 2 << 15, 1 << 10)
		elseif destroy_class == 3 then
			explosion(3, placement.center, 3 << 15, 1 << 10)
		end
	elseif phase == 10 then
		explosion(1, placement.down, 1 << 14, 0)
		plan.environment = true
	elseif phase == 11 then
		if destroy_class > 1 then
			explosion(1, placement.up, 3 << 15, 0)
		end
		plan.model_explosion = true
	elseif phase == 17 then
		if destroy_class > 0 then
			explosion(1, placement.down, 1 << 14, 0)
		end
	elseif phase == 18 then
		if destroy_class > 2 then
			explosion(1, placement.up, 1 << 15, 1 << 11)
		end
	elseif phase == 21 then
		if destroy_class > 1 then
			explosion(1, placement.up, 1 << 14, 0)
		end
	elseif phase == 22 then
		if destroy_class > 0 then
			explosion(1, placement.up, 1 << 15, 0)
		end
	elseif phase == 24 then
		if destroy_class > 2 then
			explosion(3, placement.center, 1 << 13, 3 << 10)
		end
	else
		plan.crater = ground_contact
	end
	return plan
end
