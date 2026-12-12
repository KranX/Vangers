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

-- Canonical host request kinds. The engine still creates objects, plays audio
-- and owns lifecycle; Lua only builds validated requests from the combat plans.
effects.request_kind = {
	effect = "effect",
	audio = "audio",
	deform = "deform",
	crater = "crater",
}

effects.audio_name = {
	explosion_cruster = "explosion_cruster",
	weapon_shot = "weapon_shot",
	collision = "collision",
	beeb_death = "beeb_death",
	door = "door",
	passage = "passage",
}

local function push_request(requests, request)
	requests[#requests + 1] = request
end

function effects.request(kind, name, options)
	assert(type(kind) == "string", "request kind must be a string")
	assert(effects.request_kind[kind] ~= nil, "unknown request kind: " .. kind)
	assert(type(name) == "string" and #name > 0, "request name must be a non-empty string")
	options = options or {}
	assert(type(options) == "table", "request options must be a table")

	local request = { kind = kind, name = name }
	if options.power ~= nil then
		assert(math.type(options.power) == "integer", "request power must be an integer")
		request.power = options.power
	end
	if options.effect_id ~= nil then
		assert(math.type(options.effect_id) == "integer", "request effect id must be an integer")
		request.effect_id = options.effect_id
	end
	if options.placement ~= nil then
		assert(type(options.placement) == "string", "request placement must be a string")
		request.placement = options.placement
	end
	if options.position ~= nil then
		assert(type(options.position) == "table", "request position must be a table")
		assert(math.type(options.position.x) == "integer", "request x must be an integer")
		assert(math.type(options.position.y) == "integer", "request y must be an integer")
		request.x = options.position.x
		request.y = options.position.y
	end
	return request
end

-- Converts a destroy media/effect plan into the ordered requests the host
-- executes. Media plans use booleans; phase plans also carry effect id, power
-- and placement.
function effects.collect_destroy_requests(plan, position)
	assert(type(plan) == "table", "destroy plan must be a table")
	local requests = {}
	if plan.deform and plan.deform ~= 0 then
		push_request(requests, effects.request("deform", "destroy_deform", {
			power = math.type(plan.deform) == "integer" and plan.deform or nil,
			position = position,
		}))
	end
	if plan.water_particles then
		push_request(requests, effects.request("effect", "water_particles", {
			position = position,
		}))
	elseif plan.explosion then
		push_request(requests, effects.request("effect", "explosion", {
			power = plan.power,
			effect_id = plan.effect,
			placement = plan.placement,
			position = position,
		}))
	elseif plan.fireball then
		push_request(requests, effects.request("effect", "fireball", {
			power = plan.power,
			effect_id = plan.effect,
			placement = plan.placement,
			position = position,
		}))
	end
	if plan.environment then
		push_request(requests, effects.request("effect", "environment", {
			position = position,
		}))
	end
	if plan.model_explosion then
		push_request(requests, effects.request("effect", "model_explosion", {
			position = position,
		}))
	end
	if plan.crater then
		push_request(requests, effects.request("crater", "destroy_crater", {
			position = position,
		}))
	end
	return requests
end

-- Audio intent with the legacy distance attenuation parameter. The host maps
-- the canonical name to its sound effect id.
function effects.audio_request(name, distance)
	assert(type(name) == "string", "audio name must be a string")
	assert(effects.audio_name[name] ~= nil, "unknown audio request: " .. tostring(name))
	assert(math.type(distance) == "integer", "audio distance must be an integer")
	assert(distance >= 0, "audio distance must be non-negative")
	return { kind = "audio", name = name, distance = distance }
end
