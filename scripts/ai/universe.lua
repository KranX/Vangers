-- Pure destination policy for sleeping NPCs. The caller supplies the world and
-- town lists (usually read from vangers.content.data) and a legacy stream so the draw
-- order stays explicit and replayable.
vangers.ai = vangers.ai or {}
vangers.ai.universe = vangers.ai.universe or {}

-- actor: { world = string, town = string }
-- worlds: array of world names
-- towns: array of { name = string, world = string }
-- rnd: stream object with :int(limit)
function vangers.ai.universe.choose(actor, worlds, towns, rnd)
	local roll = rnd:int(100)

	local town_targets = {}
	for _, town in ipairs(towns) do
		if town.name ~= actor.town then
			town_targets[#town_targets + 1] = town
		end
	end
	if roll < 60 and #town_targets > 0 then
		local target = town_targets[rnd:int(#town_targets) + 1]
		return { action = "enter_town", target = target.name }
	end

	local world_targets = {}
	for _, world in ipairs(worlds) do
		if world ~= actor.world then
			world_targets[#world_targets + 1] = world
		end
	end
	if #world_targets > 0 then
		return { action = "travel", target = world_targets[rnd:int(#world_targets) + 1] }
	end

	return { action = "idle" }
end

-- NPC role preparation mirrors core::KillerEligible.
function vangers.ai.universe.killer_eligible(bunch_kill_flag, killer_count, sleeping)
	assert(type(bunch_kill_flag) == "boolean", "bunch_kill_flag must be a boolean")
	assert(math.type(killer_count) == "integer", "killer_count must be an integer")
	assert(type(sleeping) == "boolean", "sleeping must be a boolean")
	return bunch_kill_flag and killer_count < 2 and sleeping
end

-- Caravan cargo preference mirrors core::ChooseCaravanCargo.
function vangers.ai.universe.caravan_cargo(caravan_mech, bunch_unable, has_artifact, has_part)
	assert(type(caravan_mech) == "boolean", "caravan_mech must be a boolean")
	assert(type(bunch_unable) == "boolean", "bunch_unable must be a boolean")
	assert(type(has_artifact) == "boolean", "has_artifact must be a boolean")
	assert(type(has_part) == "boolean", "has_part must be a boolean")
	if not caravan_mech or bunch_unable then
		return "none"
	end
	if has_artifact then
		return "artifact"
	end
	if has_part then
		return "mech_part"
	end
	return "none"
end
