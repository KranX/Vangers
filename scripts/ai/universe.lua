-- Pure destination policy for sleeping NPCs. The caller supplies the world and
-- town lists (usually read from vangers.data) and a legacy stream so the draw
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
