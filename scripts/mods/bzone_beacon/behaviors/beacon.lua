-- Picking up the dropped beacon teleports the player to the Podish escave.

local behavior = {}

local TARGET_TOWN = "Podish"

local function actor_has_unit(player)
	if player == nil then
		return false
	end
	if player.has_unit ~= nil then
		return player.has_unit == true
	end
	return false
end

function behavior.device_in(ctx)
	local player = vangers.world.local_player()
	if not actor_has_unit(player) then
		vangers.log("bzone_beacon: local player has no unit")
		return
	end
	local ok, err = vangers.world.command.teleport(player.id, TARGET_TOWN)
	if ok then
		vangers.log("bzone_beacon: teleport queued", player.id, TARGET_TOWN)
	else
		vangers.log("bzone_beacon: teleport failed: " .. tostring(err))
	end
end

return behavior
