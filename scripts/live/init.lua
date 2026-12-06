-- Read-only live game bridge, enabled with VANGERS_LIVE_SCRIPTING=1.
-- Snapshots come from the running uvsVanger list; no commands are applied.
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
	end
end)
