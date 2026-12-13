-- High-level network actions. Sockets, protocol frames and transport stay in
-- C++; scripts only enqueue validated intents for the host.
vangers.net = vangers.net or {}
local net = vangers.net

net.actions = {
	chat = "chat",
	respawn = "respawn",
	request_sync = "request_sync",
	team = "team",
}

local function check_int(value, minimum, maximum)
	return math.type(value) == "integer" and value >= minimum and value <= maximum
end

local validators = {
	chat = function(payload)
		if type(payload.text) ~= "string" or #payload.text == 0 or #payload.text > 128 then
			return nil, "chat text must be 1..128 bytes"
		end
		return { text = payload.text }
	end,
	respawn = function(payload)
		if not check_int(payload.checkpoint or 0, 0, 64) then
			return nil, "respawn checkpoint must be an integer in 0..64"
		end
		return { checkpoint = payload.checkpoint or 0 }
	end,
	request_sync = function(payload)
		return {}
	end,
	team = function(payload)
		if not check_int(payload.team or 0, 0, 32) then
			return nil, "team id must be an integer in 0..32"
		end
		return { team = payload.team or 0 }
	end,
}

function net.new()
	return { pending = {}, next_id = 1 }
end

function net.request(queue, name, payload)
	if type(queue) ~= "table" or type(queue.pending) ~= "table" then
		return nil, "network queue is invalid"
	end
	if type(name) ~= "string" or net.actions[name] == nil then
		return nil, "unknown network action: " .. tostring(name)
	end
	payload = payload or {}
	if type(payload) ~= "table" then
		return nil, "network payload must be a table"
	end
	if #queue.pending >= 16 then
		return nil, "network action queue is full"
	end
	local fields, error_message = validators[name](payload)
	if fields == nil then
		return nil, error_message
	end
	fields.action = name
	fields.id = queue.next_id
	queue.next_id = queue.next_id + 1
	queue.pending[#queue.pending + 1] = fields
	return fields.id
end

function net.pending(queue)
	if type(queue) ~= "table" or type(queue.pending) ~= "table" then
		return {}
	end
	local result = {}
	for i = 1, #queue.pending do
		local entry = queue.pending[i]
		result[i] = {
			id = entry.id,
			action = entry.action,
			text = entry.text,
			checkpoint = entry.checkpoint,
			team = entry.team,
		}
	end
	return result
end

function net.clear(queue)
	if type(queue) == "table" and type(queue.pending) == "table" then
		queue.pending = {}
	end
end
