-- uvsContimer::Quant clock state. The caller applies the engine callbacks
-- indicated by the returned flags; mech_change_hour is the pre-increment hour.
vangers.rules = vangers.rules or {}
vangers.rules.clock = vangers.rules.clock or {}

function vangers.rules.clock.advance(counter, sec, min, hour, day)
	assert(math.type(counter) == "integer", "counter must be an integer")
	assert(math.type(sec) == "integer", "sec must be an integer")
	assert(math.type(min) == "integer", "min must be an integer")
	assert(math.type(hour) == "integer", "hour must be an integer")
	assert(math.type(day) == "integer", "day must be an integer")

	local result = {
		counter = counter + 1,
		sec = sec + 1,
		min = min,
		hour = hour,
		day = day,
		cirt_tick = false,
		minute = false,
		dominance_decay = false,
		update_resources = false,
		mech_change = false,
		mech_change_hour = 0,
		day_change = false,
		restore_tabutasks = false,
	}

	if result.sec == 60 then
		result.sec = 0
		result.cirt_tick = true
		result.min = result.min + 1

		if result.min == 60 then
			result.min = 0
			result.minute = true
			result.dominance_decay = (result.hour & 1) ~= 0
			result.update_resources = true
			result.mech_change = true
			result.mech_change_hour = result.hour

			result.hour = result.hour + 1
			if result.hour == 24 then
				result.hour = 0
				result.day = result.day + 1
				if result.day == 1000 then
					result.day = 0
				end
				result.day_change = true
				result.restore_tabutasks = (result.day & 3) == 0
			end
		end
	end

	return result
end
