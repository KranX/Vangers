-- B-Zone teleport beacon side mod (schema 2).
--
-- Press X while flying to drop a teleport beacon in front of the local mech.
-- Picking the beacon up teleports the player to the Podish escave in B-Zone.
--
-- The mod does not register a game mode, so it runs next to any active mode.

local mod = ...
local ctx = nil

local BEACON_CATEGORY = "device"
local BEACON_TYPE = "bzone_beacon:beacon"
local SPAWN_DISTANCE = 100
local X_SCANCODE = 27
local error_count = 0

local function log_error(message)
	if error_count < 10 then
		error_count = error_count + 1
		ctx.log("bzone_beacon: " .. message)
	end
end

local function actor_has_unit(player)
	if player == nil then
		return false
	end
	return player.has_unit == true
end

local function spawn_beacon()
	local player = ctx.world.local_player()
	if not actor_has_unit(player) then
		return false
	end

	local radians = (player.angle or 0) * (2 * math.pi / 4096)
	local x = math.floor(player.x + math.cos(radians) * SPAWN_DISTANCE)
	local y = math.floor(player.y + math.sin(radians) * SPAWN_DISTANCE)
	local ok, err = ctx.world.command.spawn_lua(BEACON_CATEGORY, BEACON_TYPE, x, y, 0)
	if not ok then
		log_error("spawn failed: " .. tostring(err))
		return false
	end
	return true
end

function mod:init(mod_schema)
end

function mod:start(mod_ctx)
	ctx = mod_ctx
	ctx.log("bzone_beacon: ready")

	ctx.events.on("input.key", function(event)
		if not event.down or event.is_repeat then
			return
		end
		local is_x = event.scancode == X_SCANCODE or event.name == "X" or event.name == "x"
		if not is_x then
			return
		end
		local ok, err = pcall(spawn_beacon)
		if not ok then
			log_error("spawn error: " .. tostring(err))
		end
	end)
end

return mod
