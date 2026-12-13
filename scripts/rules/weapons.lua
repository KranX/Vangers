-- Weapon damage rules extracted from VangerUnit::BulletCollision and
-- VangerUnit::DestroyCollision. Damage is applied in integer game units.
vangers.rules = vangers.rules or {}
vangers.rules.weapons = vangers.rules.weapons or {}

-- C round(): nearest integer, halves away from zero.
local function round(number)
	if number >= 0 then
		return math.floor(number + 0.5)
	end
	return math.ceil(number - 0.5)
end

-- Scaled hit power:  power * 2 * original / (original - scale)
function vangers.rules.weapons.scale_damage(power, original_scale_size, scale_size)
	if original_scale_size - scale_size ~= 0 then
		return round(
			power * 2.0 * original_scale_size / (original_scale_size - scale_size)
		)
	end
	return power
end

-- Bullet hit: energy first, then armor. Active units clamp armor at zero.
-- Returns armor, energy.
function vangers.rules.weapons.bullet(
	armor,
	energy,
	power,
	original_scale_size,
	scale_size,
	clamp_armor
)
	local scaled = vangers.rules.weapons.scale_damage(
		power,
		original_scale_size,
		scale_size
	)
	energy = energy - scaled
	if energy < 0 then
		armor = armor + energy
		energy = 0
		if clamp_armor and armor < 0 then
			armor = 0
		end
	end
	return armor, energy
end

-- Collision damage goes straight to armor and is clamped at zero.
function vangers.rules.weapons.collision(armor, damage)
	armor = armor - damage
	if armor < 0 then
		armor = 0
	end
	return armor
end

local function trunc(number)
	if number >= 0 then
		return math.floor(number)
	end
	return math.ceil(number)
end

-- VangerUnit::GetAllert threat comparison. target_rate is the summed per-tick
-- rate of the target's guns; weapon_delta is the observer's own sum.
function vangers.rules.weapons.allert(
	armor,
	energy,
	target_armor,
	target_energy,
	weapon_delta,
	target_rate
)
	assert(math.type(armor) == "integer", "armor must be an integer")
	assert(math.type(energy) == "integer", "energy must be an integer")
	assert(math.type(target_armor) == "integer", "target_armor must be an integer")
	assert(math.type(target_energy) == "integer", "target_energy must be an integer")
	assert(math.type(weapon_delta) == "integer", "weapon_delta must be an integer")
	assert(math.type(target_rate) == "integer", "target_rate must be an integer")
	local s = target_rate
	if weapon_delta ~= 0 then
		if s == 0 then
			s = 1
		else
			s = trunc((armor + energy) / s) -
				trunc((target_armor + target_energy) / weapon_delta)
		end
	else
		if s ~= 0 then
			s = trunc(-(armor + energy) / s)
		else
			s = armor - target_armor
		end
	end
	return s
end

local function wrapped_distance(v0, v1, size)
	local d = v0 - v1
	local ad = math.abs(d)
	local dd = size - ad
	if ad <= dd then
		return d >= 0 and math.floor(d) or math.ceil(d)
	end
	local wrapped = d < 0 and d + size or d - size
	return wrapped >= 0 and math.floor(wrapped) or math.ceil(wrapped)
end

-- Shared nearest-visible-object scan used by Speetle and Terminator fire.
-- Coordinates wrap at the map size; ties keep the earlier candidate.
function vangers.rules.weapons.select_nearest_target(
	owner_x,
	owner_y,
	width,
	height,
	candidates
)
	assert(type(owner_x) == "number", "owner_x must be a number")
	assert(type(owner_y) == "number", "owner_y must be a number")
	assert(type(width) == "number", "width must be a number")
	assert(type(height) == "number", "height must be a number")
	assert(type(candidates) == "table", "candidates must be a table")

	local best_index = -1
	local best_distance = -1
	for i = 1, #candidates do
		local candidate = candidates[i]
		assert(type(candidate) == "table", "candidate must be a table")
		assert(type(candidate.visible) == "boolean", "candidate.visible must be a boolean")
		assert(type(candidate.is_owner) == "boolean", "candidate.is_owner must be a boolean")
		if candidate.visible and not candidate.is_owner then
			local dx = wrapped_distance(candidate.x, owner_x, width)
			local dy = wrapped_distance(candidate.y, owner_y, height)
			local distance = dx * dx + dy * dy
			if best_distance == -1 or distance < best_distance then
				best_index = i - 1
				best_distance = distance
			end
		end
	end
	return { index = best_index, distance = best_distance }
end

-- VangerUnit::Destroy water branch: phases with low bits set emit splash
-- particles and a water deform; phase 11 also explodes and destroys the
-- environment.
function vangers.rules.weapons.plan_water_destroy(phase)
	assert(math.type(phase) == "integer", "phase must be an integer")
	local plan = {
		particles = false,
		deform = false,
		explosion = false,
		environment = false,
	}
	if phase & 3 == 0 then
		return plan
	end
	plan.particles = true
	plan.deform = true
	plan.explosion = phase == 11
	plan.environment = phase == 11
	return plan
end

function vangers.rules.weapons.water_destroy_crater(ground_contact, roll15)
	assert(type(ground_contact) == "boolean", "ground_contact must be a boolean")
	assert(math.type(roll15) == "integer", "roll15 must be an integer")
	return ground_contact and roll15 < 5
end

-- VangerUnit::Touch vanger-vanger collision.
function vangers.rules.weapons.plan_vanger_collision(
	target_is_vanger,
	network,
	active,
	beebonation
)
	assert(type(target_is_vanger) == "boolean", "target_is_vanger must be a boolean")
	assert(type(network) == "boolean", "network must be a boolean")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(beebonation) == "boolean", "beebonation must be a boolean")
	local plan = { event = false, beeb_kill = false }
	if not target_is_vanger or (network and not active) then
		return plan
	end
	plan.event = true
	plan.beeb_kill = beebonation
	return plan
end

-- InsectUnit::CreateInsect type roll: zero gold roll selects type 2, else zero
-- middle roll selects type 1, otherwise type 0.
function vangers.rules.weapons.plan_insect_type(gold_roll, middle_roll)
	assert(math.type(gold_roll) == "integer", "gold_roll must be an integer")
	assert(math.type(middle_roll) == "integer", "middle_roll must be an integer")
	if gold_roll == 0 then
		return 2
	end
	if middle_roll == 0 then
		return 1
	end
	return 0
end

-- InsectUnit::Touch reward and event selection.
function vangers.rules.weapons.plan_insect_touch(active, beeb_type, price)
	assert(type(active) == "boolean", "active must be a boolean")
	assert(math.type(beeb_type) == "integer", "beeb_type must be an integer")
	assert(math.type(price) == "integer", "price must be an integer")
	local plan = {
		reward = active,
		hot_bug_delta = 0,
		gold_event = false,
		beeb_event = false,
	}
	if active then
		plan.hot_bug_delta = price
		plan.gold_event = beeb_type == 2
		plan.beeb_event = beeb_type ~= 2
	end
	return plan
end
