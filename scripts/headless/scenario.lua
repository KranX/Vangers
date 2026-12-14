-- Headless scenario used by script_headless_test and script_headless_probe.
-- It exercises the Lua -> command -> C++ validation seam. The optional
-- vangers.headless table lets a tool choose a real town/item pair.
local config = vangers.headless or {
	town = "TestTown",
	item = "TEST_GUN",
	count = 2,
}
local bought = vangers.save.get("bought") or false

vangers.events.on("entity.tick", function(ev)
	local entity = vangers.world.get(ev.entity.index, ev.entity.generation)
	if not entity then
		return
	end

	if entity.kind == "npc" then
		vangers.world.move(ev.entity.index, ev.entity.generation, entity.x + 1, entity.y)
	elseif entity.kind == "buyer" and not bought then
		-- Escave -> shop -> purchase: the core validates that the entity is
		-- inside the town before it accepts the buy command.
		vangers.world.enter_town(ev.entity.index, ev.entity.generation, config.town)
		if
			vangers.world.buy(
				ev.entity.index,
				ev.entity.generation,
				config.town,
				config.item,
				config.count
			)
		then
			bought = true
			vangers.save.set("bought", true)
		end
	end
end)
