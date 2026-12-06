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
