-- Shared headless screen definition helper.
vangers.ui = vangers.ui or {}
local screen = vangers.ui.screen or {}
vangers.ui.screen = screen

local function check_int(value, minimum, maximum)
	return math.type(value) == "integer" and value >= minimum and value <= maximum
end

function screen.int(value, minimum, maximum, label)
	if not check_int(value, minimum, maximum) then
		return nil, (label or "value") .. " must be an integer in " ..
			minimum .. ".." .. maximum
	end
	return value
end

function screen.name(value, label)
	if type(value) ~= "string" or #value == 0 or #value > 64 then
		return nil, (label or "name") .. " must be 1..64 bytes"
	end
	return value
end

function screen.bool(value, label)
	if type(value) ~= "boolean" then
		return nil, (label or "value") .. " must be a boolean"
	end
	return value
end

function screen.new(name, actions)
	local _, error_message = screen.name(name, "screen name")
	if error_message then
		error(error_message, 2)
	end
	if type(actions) ~= "table" then
		error("screen actions must be a table", 2)
	end
	for action, validator in pairs(actions) do
		if type(action) ~= "string" or #action == 0 then
			error("screen action names must be non-empty strings", 2)
		end
		if type(validator) ~= "function" then
			error("screen action validator must be a function: " .. action, 2)
		end
	end
	return {
		name = name,
		actions = actions,
	}
end

function screen.can(definition, action)
	return type(definition) == "table" and
		type(definition.actions) == "table" and
		definition.actions[action] ~= nil
end

function screen.validate(definition, action, payload)
	if type(definition) ~= "table" or type(definition.actions) ~= "table" then
		return nil, "screen definition is invalid"
	end
	if type(action) ~= "string" or definition.actions[action] == nil then
		return nil, "unknown screen action: " .. tostring(action)
	end
	payload = payload or {}
	if type(payload) ~= "table" then
		return nil, "screen payload must be a table"
	end
	local fields, error_message = definition.actions[action](payload)
	return fields, error_message
end

function screen.apply(definition, action, payload)
	local fields, error_message = screen.validate(definition, action, payload)
	if fields == nil then
		return nil, error_message
	end
	return {
		screen = definition.name,
		action = action,
		fields = fields or {},
	}
end

return screen
