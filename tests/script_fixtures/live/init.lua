vangers.events.on("entity.tick", function(ev)
	local actor = vangers.game.get(ev.entity.index)
	assert(actor ~= nil, "live actor snapshot")
	local key = "seen_" .. actor.name
	vangers.save.set(key, (vangers.save.get(key) or 0) + 1)
end)

vangers.events.on("world.tick", function(ev)
	local actors = vangers.game.actors()
	vangers.save.set("live_actors", #actors)
	vangers.save.set("live_tick", ev.tick)
	vangers.save.set("game_tick", vangers.game.tick())
end)
