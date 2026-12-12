-- Energy, armor-spill and oxygen rules extracted from VangerUnit/uvsUnitType.
vangers.rules = vangers.rules or {}
vangers.rules.energy = vangers.rules.energy or {}

-- Legacy oxygen regeneration: one unit every GAME_TIME_COEFF ticks, and only
-- while the resource is below max - 10. Returns the new resource and the new
-- tick quant.
function vangers.rules.energy.oxygen_add(resource, maximum, quant, coeff)
	quant = quant + 1
	if quant < coeff then
		return resource, quant
	end
	quant = 0
	if resource < maximum - 10 then
		resource = resource + 10
	end
	return resource, quant
end

-- Legacy oxygen use: one unit every GAME_TIME_COEFF ticks. When the resource is
-- already zero, the caller starts armor/energy damage; the third return value
-- reports that depletion. Returns resource, quant, depleted.
function vangers.rules.energy.oxygen_use(resource, quant, coeff)
	quant = quant + 1
	if quant < coeff then
		return resource, quant, false
	end
	quant = 0
	if resource > 0 then
		return resource - 1, quant, false
	end
	return resource, quant, true
end

-- Energy damage spills into armor after energy reaches zero:
--   energy -= damage
--   if energy < 0 then armor += energy; energy = 0
-- Armor is clamped at zero because the legacy caller also clamps it.
function vangers.rules.energy.apply_damage(armor, energy, damage)
	energy = energy - damage
	if energy < 0 then
		armor = armor + energy
		energy = 0
		if armor < 0 then
			armor = 0
		end
	end
	return armor, energy
end

-- Legacy energy regeneration: add round(delta * frame_normal), capped at max.
-- Lua 5.4 math.floor is used because the legacy value is positive here.
function vangers.rules.energy.regen(energy, maximum, delta, frame_normal)
	local step = math.floor(delta * frame_normal + 0.5)
	energy = energy + step
	if energy >= maximum then
		return maximum
	end
	return energy
end
