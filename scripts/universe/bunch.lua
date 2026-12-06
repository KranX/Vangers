-- Bunch/cycle rules extracted from uvsBunch::Quant and nextCycle.
vangers.universe = vangers.universe or {}
vangers.universe.bunch = vangers.universe.bunch or {}

-- One bunch tick. `unavailable` and `games` are 1-based arrays; stage numbers
-- stay zero-based like the C++ tables. Stage selection and world callbacks
-- remain in the caller.
function vangers.universe.bunch.tick(
	unable,
	resource,
	cirt_q,
	cirt_max,
	dolly_unavailable,
	has_game,
	network,
	current_stage,
	cycle_count,
	unavailable,
	games
)
	local result = {
		resource = resource,
		reroll = false,
		cirt_q = cirt_q,
		cycle_complete = false,
		update_resource = false,
		end_game = false,
		next_stage = -1,
		current_stage = current_stage,
		became_unable = false,
		change_goods = false,
		begin_game = false,
	}
	if unable then
		return result
	end

	result.resource = resource - 1
	result.reroll = result.resource < 0

	local cv = cirt_q
	if dolly_unavailable then
		cv = cirt_max + 1
	end
	if cv >= cirt_max then
		result.cycle_complete = true
		result.update_resource = true
		result.end_game = has_game and not network
		cv = cv - cirt_max

		local next = vangers.universe.bunch.next_stage(
			current_stage,
			cycle_count,
			unavailable
		)
		if next == nil then
			result.became_unable = true
			result.current_stage = 0
		else
			result.next_stage = next
			result.current_stage = next
			result.change_goods = true
			result.begin_game = games ~= nil
				and games[next + 1] == true
				and not network
		end
	end
	result.cirt_q = cv
	return result
end

-- Returns the next available zero-based stage after `current_stage`, or nil
-- when every stage is unavailable. `unavailable` is a 1-based Lua array.
function vangers.universe.bunch.next_stage(current_stage, cycle_count, unavailable)
	if cycle_count <= 0 then
		return nil
	end

	current_stage = current_stage % cycle_count
	if current_stage < 0 then
		current_stage = current_stage + cycle_count
	end

	local stage = current_stage + 1
	if stage == cycle_count then
		stage = 0
	end

	local steps = 0
	while unavailable[stage + 1] do
		stage = stage + 1
		if stage == cycle_count then
			stage = 0
		end
		steps = steps + 1
		if steps > cycle_count then
			return nil
		end
	end
	return stage
end

-- Non-current stages halve their cirt queue when the tick counter is a
-- multiple of the stage time. Non-positive times are never due.
function vangers.universe.bunch.cirt_decay(cirt_q, current_stage, stage, counter, cycle_time)
	assert(math.type(cirt_q) == "integer", "cirt_q must be an integer")
	assert(type(current_stage) == "boolean", "current_stage must be a boolean")
	assert(math.type(counter) == "integer", "counter must be an integer")
	assert(math.type(cycle_time) == "integer", "cycle_time must be an integer")
	if not current_stage and cycle_time > 0 and counter % cycle_time == 0 then
		return cirt_q >> 1
	end
	return cirt_q
end
