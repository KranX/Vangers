-- Headless AI driver for sleeping NPCs. The decision policy lives in
-- ai/universe.lua; this file only tracks cooldowns and submits validated sim
-- orders. Cooldowns live in vangers.save so a bundle restore continues the
-- same decisions. They also keep universe order lists from overlapping.
local rnd = vangers.rng.legacy("ai.universe")

local function read_lists()
	local worlds = {}
	local towns = {}
	if vangers.content.data == nil then
		return worlds, towns
	end
	for i = 1, vangers.content.data.world_count() do
		worlds[i] = vangers.content.data.worlds[i].name
	end
	for i = 1, vangers.content.data.town_count() do
		local town = vangers.content.data.towns[i]
		towns[i] = { name = town.name, world = town.world }
	end
	return worlds, towns
end

vangers.events.on("world.tick", function(ev)
	local worlds, towns = read_lists()

	for _, entity in ipairs(vangers.world.entities()) do
		if entity.kind == "npc" then
			local key = "ai.cooldown." .. entity.index .. ":" .. entity.generation
			local cooldown = vangers.save.get(key) or 0
			if cooldown > 0 then
				vangers.save.set(key, cooldown - 1)
			else
				local decision = vangers.ai.universe.choose(entity, worlds, towns, rnd)
				if decision.action == "enter_town" then
					if vangers.world.order_enter_town(
						entity.index, entity.generation, decision.target
					) then
						vangers.save.set(key, 20)
					else
						vangers.save.set(key, 2)
					end
				elseif decision.action == "travel" then
					if vangers.world.order_travel(
						entity.index, entity.generation, decision.target
					) then
						vangers.save.set(key, 20)
					else
						vangers.save.set(key, 2)
					end
				else
					vangers.save.set(key, 4)
				end
			end
		end
	end
end)
