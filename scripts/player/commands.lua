-- Validated high-level command builders for live actors. The host owns the
-- actual command queue (vangers.game.command in the game, a test double in
-- headless runs); this module keeps actor/argument checks in one place and
-- rejects device/weapon commands when the host has not implemented them yet.
vangers.player = vangers.player
	or {}
local commands = vangers.player.commands or {}
vangers.player.commands = commands

local function fail(message)
	error(message, 3)
end

local function check_actor(actor_id)
	if math.type(actor_id) ~= "integer" or actor_id < 0 or actor_id > 0xffffffff then
		fail("actor id must be an unsigned 32-bit integer")
	end
end

local function check_coordinate(value, label)
	if math.type(value) ~= "integer" or value < -1000000 or value > 1000000 then
		fail(label .. " must be an integer in -1000000..1000000")
	end
end

local function check_name(value, label)
	if type(value) ~= "string" or value == "" or #value > 64 then
		fail(label .. " must be a non-empty string of at most 64 bytes")
	end
end

local function check_slot(value)
	if math.type(value) ~= "integer" or value < 0 or value > 15 then
		fail("slot must be an integer in 0..15")
	end
end

local function resolve(host)
	if host == nil then
		host = vangers.game and vangers.game.command
	end
	if type(host) ~= "table" then
		return nil, "live command host is unavailable"
	end
	return host
end

local function call(host, name, ...)
	local target = resolve(host)
	if target == nil then
		return nil, name .. ": live command host is unavailable"
	end
	local fn = target[name]
	if type(fn) ~= "function" then
		return nil, name .. ": host command is not implemented"
	end
	local ok, result, err = pcall(fn, ...)
	if not ok then
		return nil, name .. ": " .. tostring(result)
	end
	return result, err
end

function commands.move(actor_id, x, y, host)
	check_actor(actor_id)
	check_coordinate(x, "x")
	check_coordinate(y, "y")
	return call(host, "move", actor_id, x, y)
end

function commands.enter_town(actor_id, town, host)
	check_actor(actor_id)
	check_name(town, "town")
	return call(host, "enter_town", actor_id, town)
end

function commands.travel(actor_id, world, host)
	check_actor(actor_id)
	check_name(world, "world")
	return call(host, "travel", actor_id, world)
end

function commands.universe_enter_town(actor_id, town, host)
	check_actor(actor_id)
	check_name(town, "town")
	return call(host, "universe_enter_town", actor_id, town)
end

function commands.universe_travel(actor_id, world, host)
	check_actor(actor_id)
	check_name(world, "world")
	return call(host, "universe_travel", actor_id, world)
end

function commands.attach_device(actor_id, item, slot, host)
	check_actor(actor_id)
	check_name(item, "item")
	check_slot(slot)
	return call(host, "attach_device", actor_id, item, slot)
end

function commands.detach_device(actor_id, item, host)
	check_actor(actor_id)
	check_name(item, "item")
	return call(host, "detach_device", actor_id, item)
end

function commands.fire(actor_id, slot, host)
	check_actor(actor_id)
	check_slot(slot)
	return call(host, "fire", actor_id, slot)
end

function commands.reload(actor_id, slot, host)
	check_actor(actor_id)
	check_slot(slot)
	return call(host, "reload", actor_id, slot)
end

function commands.use_item(actor_id, item, host)
	check_actor(actor_id)
	check_name(item, "item")
	return call(host, "use_item", actor_id, item)
end

function commands.drop_item(actor_id, item, count, host)
	check_actor(actor_id)
	check_name(item, "item")
	if math.type(count) ~= "integer" or count < 1 or count > 100 then
		fail("drop count must be an integer in 1..100")
	end
	return call(host, "drop_item", actor_id, item, count)
end
