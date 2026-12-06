-- Bunch/cycle rules extracted from uvsBunch::Quant and nextCycle.
vangers.universe = vangers.universe or {}
vangers.universe.bunch = vangers.universe.bunch or {}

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
