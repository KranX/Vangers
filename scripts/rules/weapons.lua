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
