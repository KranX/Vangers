-- Bunch guard and patrol behavior. The caller still runs perception, path
-- finding and weapon code; this module selects the guard posture and leash.
vangers.ai = vangers.ai or {}
local guard = vangers.ai.guard or {}
vangers.ai.guard = guard

guard.state = {
	idle = "idle",
	alert = "alert",
	engage = "engage",
	return_home = "return_home",
}

local function fail(message)
	error(message, 3)
end

local function check_integer(value, label, minimum, maximum)
	if math.type(value) ~= "integer" then
		fail(label .. " must be an integer")
	end
	if minimum ~= nil and value < minimum then
		fail(label .. " must be at least " .. minimum)
	end
	if maximum ~= nil and value > maximum then
		fail(label .. " must be at most " .. maximum)
	end
end

-- Input:
--   home_distance, intruder_distance, health (0..100), alert_level (0..2),
--   allies_nearby, leash_distance.
-- The guard engages inside 96 units while healthy, alerts inside 320 units,
-- and returns home when the leash is exceeded.
function guard.plan(input)
	if type(input) ~= "table" then
		fail("guard input must be a table")
	end
	check_integer(input.home_distance or 0, "home_distance", 0)
	check_integer(input.intruder_distance or 0, "intruder_distance", 0)
	check_integer(input.health or 100, "health", 0, 100)
	check_integer(input.alert_level or 0, "alert_level", 0, 2)
	check_integer(input.leash_distance or 1024, "leash_distance", 1)
	if input.allies_nearby ~= nil and type(input.allies_nearby) ~= "boolean" then
		fail("allies_nearby must be a boolean")
	end
	local distance = input.intruder_distance or 0
	local leash = input.leash_distance or 1024
	local health = input.health or 100
	local alert_level = input.alert_level or 0

	if input.home_distance > leash then
		return {
			state = guard.state.return_home,
			target = nil,
			alert = 0,
			reason = "leash",
		}
	end
	if health > 20 and distance <= 96 then
		return {
			state = guard.state.engage,
			target = input.intruder_id,
			alert = 2,
			reason = "close_intruder",
		}
	end
	if distance <= 320 or alert_level > 0 or input.allies_nearby then
		return {
			state = guard.state.alert,
			target = input.intruder_id,
			alert = math.max(1, alert_level),
			reason = "alert_radius",
		}
	end
	return {
		state = guard.state.idle,
		target = nil,
		alert = 0,
		reason = "idle",
	}
end

-- Damage propagates to nearby guards: the alert level rises to 2 and the
-- attacker id is retained. Returns the new alert table.
function guard.propagate_alert(alert, attacker_id, radius, guards)
	if type(alert) ~= "table" then
		fail("alert must be a table")
	end
	check_integer(attacker_id, "attacker_id", 0)
	check_integer(radius, "radius", 0)
	if type(guards) ~= "table" then
		fail("guards must be an array")
	end
	alert.level = 2
	alert.attacker_id = attacker_id
	for _, nearby in ipairs(guards) do
		if type(nearby) ~= "table" then
			fail("guard entry must be a table")
		end
		check_integer(nearby.distance, "guard distance", 0)
		if nearby.distance <= radius then
			nearby.alert_level = 2
			nearby.attacker_id = attacker_id
		end
	end
	return alert
end
