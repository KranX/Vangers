-- Read-only live game bridge, enabled with VANGERS_LIVE_SCRIPTING=1.
-- Snapshots come from the running uvsVanger list. Validated item commands are
-- applied after the tick events; see docs/scripting/live.md for the contract.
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
		vangers.save.set("player_mech_type", actor.mech_type)
	end
end)

-- Example commands (kept disabled by default):
-- vangers.game.command.add_item(1, "RUBBOX", 1)
-- vangers.game.command.remove_item(1, "RUBBOX", 1)
-- vangers.game.command.buy(1, "RUBBOX", 1)   -- shop screen must be open
-- vangers.game.command.sell(1, "RUBBOX", 1)  -- shop screen must be open
-- vangers.game.command.set_stage(1, 2)       -- shop screen must be closed
