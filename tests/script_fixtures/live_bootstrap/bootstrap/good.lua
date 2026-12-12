vangers.events.on("world.tick", function(ev)
	vangers.save.set("bootstrap_good", (vangers.save.get("bootstrap_good") or 0) + 1)
end)

return "good"
