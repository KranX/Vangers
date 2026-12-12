-- Read-only live game bridge, enabled with --scripting=on (or the legacy
-- VANGERS_LIVE_SCRIPTING=1 switch). Snapshots come from the running uvsVanger
-- list. Validated item commands are applied after the tick events; see
-- docs/scripting/live.md for the contract.
vangers.events.on("world.tick", function(ev)
	local actors = vangers.game.actors()
	vangers.save.set("live_actor_count", #actors)
	vangers.save.set("live_tick", ev.tick)
end)

vangers.events.on("entity.tick", function(ev)
	local actor = vangers.game.get(ev.entity.index)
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
-- vangers.game.command.add_item(1, "RUBBOX", 1)
-- vangers.game.command.remove_item(1, "RUBBOX", 1)
-- vangers.game.command.buy(1, "RUBBOX", 1)   -- shop screen must be open
-- vangers.game.command.sell(1, "RUBBOX", 1)  -- shop screen must be open
-- vangers.game.command.restock_item(1, "RUBBOX", 2) -- add prepared shop stock
-- vangers.game.command.restock_mech(1, "Sandoll", 1) -- add prepared mech stock
-- vangers.game.command.buy_mech(1, "Sandoll")  -- shop screen must be open
-- vangers.game.command.sell_mech(1, "Sandoll") -- sells the current mech
-- vangers.game.command.set_stage(1, 2)       -- shop screen must be closed
-- vangers.game.command.set_energy(1, 250000) -- live player unit only
-- vangers.game.command.set_oxygen(1, 50000)  -- live player unit only
-- vangers.game.command.move(1, 1024, 1024)   -- drive to a world position
-- vangers.game.command.enter_town(1, "Podish") -- enter a town in this world
-- vangers.game.command.travel(1, "Necross")  -- fly through passages to a world
-- vangers.game.command.universe_enter_town(2, "Podish") -- sleeping NPC only
-- vangers.game.command.universe_travel(2, "Necross")    -- sleeping NPC only
