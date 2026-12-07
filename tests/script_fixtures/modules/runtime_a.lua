vangers.module_probe = vangers.module_probe or {}
vangers.module_probe.runtime_a_events = 0
vangers.module_probe.runtime_a_timers = 0
vangers.events.on("module_ping", function()
	vangers.module_probe.runtime_a_events = vangers.module_probe.runtime_a_events + 1
end)
vangers.timer.every(5, function()
	vangers.module_probe.runtime_a_timers = vangers.module_probe.runtime_a_timers + 1
end, "runtime_a_timer")
return { name = "runtime_a" }
