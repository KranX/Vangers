-- Explicit world/escave/spot/passage state machine. The engine owns object
-- lifetimes and physics; this module only validates which transition is legal
-- for an actor's location kind and returns the next immutable state.
vangers.universe = vangers.universe or {}
local state = vangers.universe.state or {}
vangers.universe.state = state

state.status = {
	flying = "flying",
	entering = "entering",
	docked = "docked",
	leaving = "leaving",
	in_passage = "in_passage",
	dead = "dead",
}

state.kind = {
	world = "world",
	escave = "escave",
	spot = "spot",
	passage = "passage",
}

state.event = {
	enter_town = "enter_town",
	arrive_town = "arrive_town",
	leave_town = "leave_town",
	enter_passage = "enter_passage",
	arrive_passage = "arrive_passage",
	die = "die",
	respawn = "respawn",
}

local function fail(message)
	error(message, 3)
end

local function check_place(place)
	if place ~= nil then
		if type(place) ~= "table" then
			fail("state place must be a table or nil")
		end
		if place.name ~= nil and type(place.name) ~= "string" then
			fail("state place name must be a string")
		end
	end
end

function state.new(status, kind, place)
	assert(state.status[status] ~= nil, "unknown actor status: " .. tostring(status))
	assert(state.kind[kind] ~= nil, "unknown actor location kind: " .. tostring(kind))
	check_place(place)
	return {
		status = status,
		kind = kind,
		place = place or {},
	}
end

local function copy(value)
	local result = {}
	for key, entry in pairs(value) do
		result[key] = entry
	end
	return result
end

local function docked_kind(kind)
	return kind == state.kind.escave or kind == state.kind.spot
end

-- Returns `{ next = status, valid = bool, place = table }`. Invalid events are
-- reported instead of raising so callers can log and keep the old state.
function state.plan(current, event, payload)
	assert(type(current) == "table", "current state must be a table")
	assert(state.status[current.status] ~= nil, "current state has an unknown status")
	assert(state.kind[current.kind] ~= nil, "current state has an unknown kind")
	assert(state.event[event] ~= nil, "unknown state event: " .. tostring(event))
	if payload ~= nil and type(payload) ~= "table" then
		fail("state payload must be a table or nil")
	end
	payload = payload or {}
	check_place(payload.place)

	if event == state.event.die then
		return { next = state.status.dead, valid = true, place = current.place }
	end
	if current.status == state.status.dead then
		if event == state.event.respawn then
			return {
				next = state.status.flying,
				valid = true,
				kind = state.kind.world,
				place = payload.place or current.place,
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	if event == state.event.enter_town then
		if current.status == state.status.flying and docked_kind(current.kind) then
			return {
				next = state.status.entering,
				valid = true,
				kind = current.kind,
				place = payload.place or current.place,
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	if event == state.event.arrive_town then
		if current.status == state.status.entering and docked_kind(current.kind) then
			return {
				next = state.status.docked,
				valid = true,
				kind = current.kind,
				place = payload.place or current.place,
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	if event == state.event.leave_town then
		if current.status == state.status.docked then
			return {
				next = state.status.leaving,
				valid = true,
				kind = current.kind,
				place = current.place,
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	if event == state.event.enter_passage then
		if current.status == state.status.flying and current.kind == state.kind.world then
			return {
				next = state.status.in_passage,
				valid = true,
				kind = state.kind.passage,
				place = payload.place or {},
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	if event == state.event.arrive_passage then
		if current.status == state.status.in_passage then
			return {
				next = state.status.flying,
				valid = true,
				kind = state.kind.world,
				place = payload.place or {},
			}
		end
		return { next = current.status, valid = false, place = current.place }
	end

	return { next = current.status, valid = false, place = current.place }
end

function state.apply(current, event, payload)
	local plan = state.plan(current, event, payload)
	if not plan.valid then
		return nil, "invalid state transition: " .. current.status .. " + " .. event
	end
	return {
		status = plan.next,
		kind = plan.kind or current.kind,
		place = copy(plan.place or current.place),
	}
end

function state.run(initial, events)
	assert(type(initial) == "table", "initial state must be a table")
	assert(type(events) == "table", "events must be an array")
	local current = state.new(initial.status, initial.kind, initial.place)
	for index, entry in ipairs(events) do
		if type(entry) ~= "table" or type(entry.event) ~= "string" then
			return nil, "event " .. index .. " must be { event = '...' }"
		end
		local next_state, err = state.apply(current, entry.event, entry.payload)
		if next_state == nil then
			return nil, "event " .. index .. ": " .. err
		end
		current = next_state
	end
	return current
end
