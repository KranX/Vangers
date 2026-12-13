script_host_ticks = 0
script_host_custom = 0

vangers.events.on("world.tick", function(ev)
	script_host_ticks = script_host_ticks + ev.tick
end)

vangers.events.on("host.custom", function(ev)
	script_host_custom = script_host_custom + 1
end)
