-- Tabutask and cult-game helpers shared by headless quest code and UI scripts.
-- The values mirror UVS_KRON_FLAG and UVS_TABUTASK_STATUS from the legacy
-- headers; C++ remains the authority until the quest domain is enabled.
vangers.universe = vangers.universe or {}
local quests = vangers.universe.quests or {}
vangers.universe.quests = quests

quests.kron = {
	spetle = 0x00000001,
	fly = 0x00000002,
	ritual = 0x00000004,
	raffa = 0x00000008,
	elipod = 0x00000010,
	beebo = 0x00000020,
	zeex = 0x00000040,
	alien = 0x00000080,
	elerec = 0x00000100,
	pip = 0x00000200,
	kern = 0x00000400,
	zeexl = 0x00000800,
}

quests.tabu_status = {
	active = 1,
	good = 2,
	bad = 4,
	sleep = 8,
	ok = 16,
}

-- Mask built when a vanger is killed. Race status wins over the world/cycle
-- origin; the mech color then adds the origin flag.
function quests.kill_flag_mask(is_race, is_race_hunter, color, world, cycle)
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(is_race_hunter) == "boolean", "is_race_hunter must be a boolean")
	assert(math.type(color) == "integer", "color must be an integer")
	assert(math.type(world) == "integer", "world must be an integer")
	assert(math.type(cycle) == "integer", "cycle must be an integer")

	local mask = 0
	if is_race then
		mask = mask | quests.kron.elerec
	elseif is_race_hunter then
		mask = mask | quests.kron.zeexl
	elseif world == 1 and cycle == 1 then
		mask = mask | quests.kron.pip
	elseif world == 1 and cycle == 2 then
		mask = mask | quests.kron.kern
	end

	if color == 0 then
		mask = mask | quests.kron.elipod
	elseif color == 1 then
		mask = mask | quests.kron.beebo
	elseif color == 2 then
		mask = mask | quests.kron.zeex
	end
	return mask
end

-- KILL tabutasks compare only the 0x000000F0 and 0x00000F00 groups. A zero
-- group in the requirement matches every kill.
function quests.kill_flags_match(need_flags, kill_mask)
	assert(math.type(need_flags) == "integer", "need flags must be an integer")
	assert(math.type(kill_mask) == "integer", "kill mask must be an integer")
	local mech = 0x000000F0
	local origin = 0x00000F00
	if need_flags & mech ~= 0 and kill_mask & mech == 0 then
		return false
	end
	if need_flags & origin ~= 0 and kill_mask & origin == 0 then
		return false
	end
	return true
end

-- Adds `delta` to a tabutask counter. Returns the new value and whether the
-- task completed; a completed counter resets to zero.
function quests.advance(real_count, item_count, delta)
	assert(math.type(real_count) == "integer", "real count must be an integer")
	assert(math.type(item_count) == "integer", "item count must be an integer")
	assert(math.type(delta) == "integer", "delta must be an integer")
	local next_count = real_count + delta
	if next_count >= item_count then
		return 0, true
	end
	return next_count, false
end

function quests.tabu_luck(luck, task_luck, good)
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(task_luck) == "integer", "task luck must be an integer")
	assert(type(good) == "boolean", "good must be a boolean")
	if good then
		luck = luck + task_luck
		if luck > 100 then
			luck = 100
		end
	else
		luck = luck - task_luck
		if luck < 0 then
			luck = 0
		end
	end
	return luck
end

function quests.mark(param2, status)
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(math.type(status) == "integer", "status must be an integer")
	return param2 | (status << 16)
end

function quests.harvest_goods(base_count, special_count)
	assert(math.type(base_count) == "integer", "base count must be an integer")
	assert(math.type(special_count) == "integer", "special count must be an integer")
	return base_count + 5 * special_count
end

function quests.harvest_reward(count)
	assert(math.type(count) == "integer", "count must be an integer")
	return 10 * count
end

function quests.race_credits(count, sell_price)
	assert(math.type(count) == "integer", "count must be an integer")
	assert(math.type(sell_price) == "integer", "sell price must be an integer")
	return (count - 1) * sell_price
end
