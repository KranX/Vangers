-- Damage/trade/pursuit/escape/attack reactions for NPC AI. This is a pure
-- decision layer: the caller keeps sensors, weapons, navigation and RNG.
vangers.ai = vangers.ai or {}
local reaction = vangers.ai.reaction or {}
vangers.ai.reaction = reaction

reaction.kind = {
	ignore = "ignore",
	attack = "attack",
	pursue = "pursue",
	flee = "flee",
	trade = "trade",
	call_guards = "call_guards",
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

local function check_bool(value, label)
	if type(value) ~= "boolean" then
		fail(label .. " must be a boolean")
	end
end

-- Input fields:
--   damage > 0, attacker_id, health (0..100), armed, ammo, under_fire,
--   trade_offer, is_guard, allies_nearby, escape_route.
-- The result includes `target`, `alert` and `reason` so the legacy driver can
-- log why a reaction was chosen.
function reaction.plan(input)
	if type(input) ~= "table" then
		fail("reaction input must be a table")
	end
	check_integer(input.damage or 0, "damage", 0)
	check_integer(input.health or 100, "health", 0, 100)
	check_integer(input.ammo or 0, "ammo", 0)
	check_bool(input.armed or false, "armed")
	check_bool(input.under_fire or false, "under_fire")
	check_bool(input.trade_offer or false, "trade_offer")
	check_bool(input.is_guard or false, "is_guard")
	check_bool(input.escape_route or false, "escape_route")
	check_bool(input.allies_nearby or false, "allies_nearby")

	local attacker = input.attacker_id
	if attacker ~= nil then
		check_integer(attacker, "attacker_id", 0)
	end

	local health = input.health or 100
	local armed = input.armed or false
	local ammo = input.ammo or 0
	local attacked = (input.damage or 0) > 0 or input.under_fire == true

	if health <= 25 and input.escape_route then
		return {
			kind = reaction.kind.flee,
			target = attacker,
			alert = 2,
			reason = "low_health",
		}
	end
	if attacked and armed and ammo > 0 then
		return {
			kind = reaction.kind.attack,
			target = attacker,
			alert = 2,
			reason = "armed_under_fire",
		}
	end
	if attacker ~= nil and armed and ammo > 0 then
		return {
			kind = reaction.kind.pursue,
			target = attacker,
			alert = 1,
			reason = "armed_pursuit",
		}
	end
	if input.trade_offer and not attacked then
		return {
			kind = reaction.kind.trade,
			target = attacker,
			alert = 0,
			reason = "trade_offer",
		}
	end
	if input.is_guard and input.allies_nearby and attacked then
		return {
			kind = reaction.kind.call_guards,
			target = attacker,
			alert = 2,
			reason = "guard_alert",
		}
	end
	if attacked then
		return {
			kind = reaction.kind.flee,
			target = attacker,
			alert = 1,
			reason = "unarmed_under_fire",
		}
	end
	return {
		kind = reaction.kind.ignore,
		target = nil,
		alert = 0,
		reason = "idle",
	}
end

-- Trade reaction must not fire while the NPC is under attack; the legacy
-- dialog/trade branch checks the same condition before opening a shop.
function reaction.can_trade(under_fire, has_offer, hostile)
	check_bool(under_fire, "under_fire")
	check_bool(has_offer, "has_offer")
	check_bool(hostile, "hostile")
	return has_offer and not under_fire and not hostile
end
