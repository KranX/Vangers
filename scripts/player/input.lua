-- Local player input intents. The input backend, physics and unit control stay
-- in C++; scripts only enqueue validated local actions.
vangers.player = vangers.player or {}
local player = vangers.player

player.actions = {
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

function player.new_input()
	return { pending = {}, next_id = 1 }
end

function player.request(queue, name, payload)
	if type(queue) ~= "table" or type(queue.pending) ~= "table" then
		return nil, "input queue is invalid"
	end
	if type(name) ~= "string" or player.actions[name] == nil then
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

function player.pending(queue)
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

function player.clear(queue)
	if type(queue) == "table" and type(queue.pending) == "table" then
		queue.pending = {}
	end
end
