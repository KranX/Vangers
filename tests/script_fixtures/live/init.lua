vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	assert(actor ~= nil, "live actor snapshot")
	local key = "seen_" .. actor.name
	vangers.save.set(key, (vangers.save.get(key) or 0) + 1)
end)

vangers.events.on("world.tick", function(ev)
	local actors = vangers.world.actors()
	vangers.save.set("live_actors", #actors)
	vangers.save.set("live_tick", ev.tick)
	vangers.save.set("game_tick", vangers.world.tick())
end)
