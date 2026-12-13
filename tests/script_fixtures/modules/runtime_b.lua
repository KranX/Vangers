vangers.module_probe = vangers.module_probe or {}
vangers.module_probe.runtime_b_events = 0
vangers.module_probe.runtime_b_timers = 0
vangers.events.on("module_ping", function()
	vangers.module_probe.runtime_b_events = vangers.module_probe.runtime_b_events + 1
end)
vangers.timer.every(5, function()
	vangers.module_probe.runtime_b_timers = vangers.module_probe.runtime_b_timers + 1
end, "runtime_b_timer")
return { name = "runtime_b" }
