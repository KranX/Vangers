-- Live bootstrap fixture. The init script must keep running even when the
-- module plan contains a module that raises during load.
vangers.events.on("world.tick", function(ev)
	vangers.save.set("bootstrap_init", (vangers.save.get("bootstrap_init") or 0) + 1)
end)
