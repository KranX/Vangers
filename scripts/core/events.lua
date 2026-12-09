-- Typed event catalog for gameplay scripts. The host emits these events; this
-- module documents their payloads and provides a runtime validator for
-- consumers and tests. Required fields must be present; extra fields are
-- allowed so hosts can add diagnostics without breaking scripts.
vangers.events.catalog = vangers.events.catalog or {
	["command.result"] = {
		type = "string",
		actor_id = "integer",
		item = "string",
		mech = "string",
		count = "integer",
		x = "integer",
		y = "integer",
		target = "string",
		applied = "boolean",
		error = "string",
	},
	["command.rejected"] = {
		type = "string",
		actor_id = "integer",
		item = "string",
		mech = "string",
		count = "integer",
		x = "integer",
		y = "integer",
		target = "string",
		applied = "boolean",
		error = "string",
	},
	["trade.bought"] = {
		type = "string",
		actor_id = "integer",
		item = "string",
		count = "integer",
		applied = "boolean",
		error = "string",
	},
	["trade.sold"] = {
		type = "string",
		actor_id = "integer",
		item = "string",
		count = "integer",
		applied = "boolean",
		error = "string",
	},
	["mech.bought"] = {
		type = "string",
		actor_id = "integer",
		mech = "string",
		applied = "boolean",
		error = "string",
	},
	["mech.sold"] = {
		type = "string",
		actor_id = "integer",
		mech = "string",
		applied = "boolean",
		error = "string",
	},
	["shop.item_restocked"] = {
		type = "string",
		actor_id = "integer",
		item = "string",
		count = "integer",
		applied = "boolean",
		error = "string",
	},
	["shop.mech_restocked"] = {
		type = "string",
		actor_id = "integer",
		mech = "string",
		count = "integer",
		applied = "boolean",
		error = "string",
	},
	["input.key"] = {
		scancode = "integer",
		name = "string",
		down = "boolean",
		is_repeat = "boolean",
	},
}

local events = vangers.events

local function check_type(expected, value)
	if expected == "integer" then
		return math.type(value) == "integer"
	end
	return type(value) == expected
end

function events.is_known(name)
	return events.catalog[name] ~= nil
end

function events.describe(name)
	return events.catalog[name]
end

-- Returns true or nil, error. The payload may contain extra fields.
function events.validate(name, payload)
	local schema = events.catalog[name]
	if schema == nil then
		return nil, "unknown event: " .. tostring(name)
	end
	if type(payload) ~= "table" then
		return nil, "event payload must be a table"
	end
	for field, expected in pairs(schema) do
		local value = payload[field]
		if value == nil then
			return nil, "event " .. name .. " is missing field " .. field
		end
		if not check_type(expected, value) then
			return nil, "event " .. name .. " field " .. field ..
				" must be " .. expected
		end
	end
	return true
end
