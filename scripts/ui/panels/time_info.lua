-- Time InfoPanel rows. ActInt still draws the panel; this module owns the
-- day label and the fixed-width day/time text.
vangers.ui = vangers.ui or {}

local catalog = vangers.api.require("ui/text")
local text = vangers.content.text

local time_info = {}

local function integer(value, name, minimum, maximum)
	if math.type(value) ~= "integer" or value < minimum or value > maximum then
		error(name .. " must be an integer in " .. minimum .. ".." .. maximum, 3)
	end
	return value
end

function time_info.lines(day, hour, minute, second)
	integer(day, "day", 0, 999999)
	integer(hour, "hour", 0, 23)
	integer(minute, "minute", 0, 59)
	integer(second, "second", 0, 59)
	return {
		{ text = text.require(catalog, "time.day"), highlight = false },
		{
			text = string.format("%3d %02d:%02d:%02d", day, hour, minute, second),
			highlight = false,
		},
	}
end

-- Returns the label and the time text for the two InfoPanel rows.
function time_info.decision(day, hour, minute, second)
	local rows = time_info.lines(day, hour, minute, second)
	return rows[1].text, rows[2].text
end

vangers.ui.time_info = time_info
return time_info
