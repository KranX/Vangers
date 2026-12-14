-- Local player input intents. The input backend, physics and unit control stay
-- in C++; scripts only enqueue validated local actions.
local input = vangers.input or {}
vangers.input = input

input.actions = {
	move = "move",
	turn = "turn",
	fire = "fire",
	use = "use",
	interact = "interact",
	jump = "jump",
	brake = "brake",
	target = "target",
}

local function check_int(value, minimum, maximum)
	return math.type(value) == "integer" and value >= minimum and value <= maximum
end

local validators = {
	move = function(payload)
		if not check_int(payload.x, -1000000, 1000000) or
			not check_int(payload.y, -1000000, 1000000) then
			return nil, "move x/y must be integers in -1000000..1000000"
		end
		return { x = payload.x, y = payload.y }
	end,
	turn = function(payload)
		if not check_int(payload.angle, -360, 360) then
			return nil, "turn angle must be an integer in -360..360"
		end
		return { angle = payload.angle }
	end,
	fire = function(payload)
		if not check_int(payload.slot or 0, 0, 15) then
			return nil, "fire slot must be an integer in 0..15"
		end
		return { slot = payload.slot or 0 }
	end,
	use = function(payload)
		return {}
	end,
	interact = function(payload)
		return {}
	end,
	jump = function(payload)
		return {}
	end,
	brake = function(payload)
		return {}
	end,
	target = function(payload)
		if not check_int(payload.actor_id, 0, 0xffffffff) then
			return nil, "target actor_id must be a non-negative integer"
		end
		return { actor_id = payload.actor_id }
	end,
}

function input.new_queue()
	return { pending = {}, next_id = 1 }
end

local function queue_request(queue, name, payload)
	if type(queue) ~= "table" or type(queue.pending) ~= "table" then
		return nil, "input queue is invalid"
	end
	if type(name) ~= "string" or input.actions[name] == nil then
		return nil, "unknown player action: " .. tostring(name)
	end
	payload = payload or {}
	if type(payload) ~= "table" then
		return nil, "player payload must be a table"
	end
	if #queue.pending >= 16 then
		return nil, "player action queue is full"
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

local function queue_pending(queue)
	if type(queue) ~= "table" or type(queue.pending) ~= "table" then
		return {}
	end
	local result = {}
	for i = 1, #queue.pending do
		local entry = queue.pending[i]
		result[i] = {
			id = entry.id,
			action = entry.action,
			x = entry.x,
			y = entry.y,
			angle = entry.angle,
			slot = entry.slot,
			actor_id = entry.actor_id,
		}
	end
	return result
end

local function queue_clear(queue)
	if type(queue) == "table" and type(queue.pending) == "table" then
		queue.pending = {}
	end
end

if input.request == nil then
	input.request = queue_request
end
if input.pending == nil then
	input.pending = queue_pending
end
if input.clear == nil then
	input.clear = queue_clear
end
input.queue_request = queue_request
input.queue_pending = queue_pending
input.queue_clear = queue_clear

return input
