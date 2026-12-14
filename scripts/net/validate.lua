-- Shared server-ready validation for command and event payloads.
vangers.api.require("core/commands")
vangers.api.require("core/events")

vangers.net = vangers.net or {}
local validate = vangers.net.validate or {}
vangers.net.validate = validate

function validate.command(command_type, ...)
	return vangers.commands.validate(command_type, ...)
end

function validate.event(name, payload)
	local ok, error_message = vangers.events.validate(name, payload)
	if not ok then
		return nil, error_message
	end
	return payload
end

-- Validates an array of { type = "...", args = {...} } entries without
-- submitting them. Used by hosts and a future server-side validator.
function validate.batch(entries)
	if type(entries) ~= "table" then
		return nil, "batch must be a table"
	end
	if #entries > 64 then
		return nil, "batch is too large"
	end
	local results = {}
	for index = 1, #entries do
		local entry = entries[index]
		if type(entry) ~= "table" or type(entry.type) ~= "string" then
			return nil, "batch entry " .. index .. " is invalid"
		end
		local args = entry.args or {}
		if type(args) ~= "table" then
			return nil, "batch entry " .. index .. " args must be a table"
		end
		local fields, error_message = validate.command(entry.type, table.unpack(args))
		if fields == nil then
			return nil, "batch entry " .. index .. ": " .. error_message
		end
		results[index] = fields
	end
	return results
end
