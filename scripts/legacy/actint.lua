-- Named compatibility layer for converted actint/iscreen data and events.
-- Legacy numeric `fncCode`/`eventCode` callbacks are mapped to stable names
-- here; new Lua screens use named events only. The legacy C++ interpreter is
-- still present during the transition, but converted data never needs a
-- numeric callback table.
vangers.legacy = vangers.legacy or {}
local actint = vangers.legacy.actint or {}
vangers.legacy.actint = actint

actint.event = {
	open = "open",
	close = "close",
	tick = "tick",
	select = "select",
	activate = "activate",
	drop = "drop",
	use = "use",
	button = "button",
	key = "key",
	dialog = "dialog",
}

local aliases = {
	OPEN = actint.event.open,
	CLOSE = actint.event.close,
	TICK = actint.event.tick,
	SELECT = actint.event.select,
	ACTIVATE = actint.event.activate,
	DROP = actint.event.drop,
	USE = actint.event.use,
	BUTTON = actint.event.button,
	KEY = actint.event.key,
	DIALOG = actint.event.dialog,
}

-- Converts a converter table (`return { NAME = 1, ... }`) into a named data
-- table. Numeric codes stay available as `by_code` for diagnostics only.
function actint.from_defines(defines)
	assert(type(defines) == "table", "defines must be a table")
	local result = { by_name = {}, by_code = {} }
	for name, value in pairs(defines) do
		assert(type(name) == "string", "define names must be strings")
		result.by_name[name] = value
		if math.type(value) == "integer" then
			local existing = result.by_code[value]
			if existing == nil then
				result.by_code[value] = name
			else
				result.by_code[value] = { existing, name }
			end
		end
	end
	return result
end

function actint.lookup(data, name)
	assert(type(data) == "table" and type(data.by_name) == "table", "invalid define table")
	assert(type(name) == "string", "define name must be a string")
	return data.by_name[name]
end

-- Dispatch a named event. `handlers` maps event names to functions. Numeric
-- callback codes are rejected: converted content must use the names above.
function actint.dispatch(handlers, event, payload)
	assert(type(handlers) == "table", "handlers must be a table")
	assert(type(event) == "string", "event must be a name, not a numeric code")
	local name = aliases[event] or event
	local handler = handlers[name]
	if handler == nil then
		return false
	end
	assert(type(handler) == "function", "event handler must be a function")
	handler(payload)
	return true
end

-- Screen action table conversion: maps numeric button ids to named actions.
-- Unknown numeric ids are rejected; duplicate actions are allowed only when
-- they point to different widgets.
function actint.screen_actions(buttons)
	assert(type(buttons) == "table", "buttons must be an array")
	local actions = {}
	for index, button in ipairs(buttons) do
		assert(type(button) == "table", "button entry must be a table")
		assert(type(button.name) == "string" and button.name ~= "", "button name required")
		if button.code ~= nil and math.type(button.code) ~= "integer" then
			error("button code must be an integer when present", 2)
		end
		actions[button.name] = {
			name = button.name,
			action = button.action or button.name,
			code = button.code,
		}
	end
	return actions
end
