-- Armor alarm and repair rules extracted from VangerUnit.
-- Armor values are 16.16 fixed-point integers here.
vangers.rules = vangers.rules or {}
vangers.rules.armor = vangers.rules.armor or {}

local GLUEK_STEP = 10 * 65536

-- AI low-armor alarm: ArmorAlarm = 2 * MaxArmor / 3.
function vangers.rules.armor.alarm_threshold(max_armor)
	return (2 * max_armor) // 3
end

-- LowArmor is raised strictly below the alarm threshold.
function vangers.rules.armor.is_low(armor, max_armor)
	return armor < vangers.rules.armor.alarm_threshold(max_armor)
end

-- Repair by an explicit step, clamped to [0, max_armor].
function vangers.rules.armor.repair(armor, max_armor, step)
	armor = armor + step
	if armor > max_armor then
		return max_armor
	end
	if armor < 0 then
		return 0
	end
	return armor
end

-- Gluek restores 10 << 16 fixed-point armor per tick, capped at max.
function vangers.rules.armor.repair_gluek(armor, max_armor)
	return vangers.rules.armor.repair(armor, max_armor, GLUEK_STEP)
end
