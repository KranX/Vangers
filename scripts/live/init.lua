-- Read-only live game bridge, enabled with --scripting=on (or the legacy
-- VANGERS_LIVE_SCRIPTING=1 switch). Snapshots come from the running uvsVanger
-- list. Validated item commands are applied after the tick events; see
-- docs/scripting/live.md for the contract.
vangers.events.on("world.tick", function(ev)
	local actors = vangers.world.actors()
	vangers.save.set("live_actor_count", #actors)
	vangers.save.set("live_tick", ev.tick)
end)

vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	if actor and actor.kind == "player" then
		vangers.save.set("player_world", actor.world)
		vangers.save.set("player_town", actor.town)
		vangers.save.set("player_credits", actor.credits)
		vangers.save.set("player_armor", actor.armor)
		vangers.save.set("player_max_armor", actor.max_armor)
		vangers.save.set("player_energy", actor.energy)
		vangers.save.set("player_max_energy", actor.max_energy)
		vangers.save.set("player_oxygen", actor.oxygen)
		vangers.save.set("player_max_oxygen", actor.max_oxygen)
		vangers.save.set("player_mech_type", actor.mech_type)
	end
end)

-- Example commands (kept disabled by default):
-- vangers.world.command.add_item(1, "RUBBOX", 1)
-- vangers.world.command.remove_item(1, "RUBBOX", 1)
-- vangers.world.command.buy(1, "RUBBOX", 1)   -- shop screen must be open
-- vangers.world.command.sell(1, "RUBBOX", 1)  -- shop screen must be open
-- vangers.world.command.restock_item(1, "RUBBOX", 2) -- add prepared shop stock
-- vangers.world.command.restock_mech(1, "Sandoll", 1) -- add prepared mech stock
-- vangers.world.command.buy_mech(1, "Sandoll")  -- shop screen must be open
-- vangers.world.command.sell_mech(1, "Sandoll") -- sells the current mech
-- vangers.world.command.set_stage(1, 2)       -- shop screen must be closed
-- vangers.world.command.set_energy(1, 250000) -- live player unit only
-- vangers.world.command.set_oxygen(1, 50000)  -- live player unit only
-- vangers.world.command.move(1, 1024, 1024)   -- drive to a world position
-- vangers.world.command.enter_town(1, "Podish") -- enter a town in this world
-- vangers.world.command.travel(1, "Necross")  -- fly through passages to a world
-- vangers.world.command.universe_enter_town(2, "Podish") -- sleeping NPC only
-- vangers.world.command.universe_travel(2, "Necross")    -- sleeping NPC only
