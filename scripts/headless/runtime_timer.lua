-- Named timer used by the headless save bundle test. The timer is re-created
-- during script initialization and the loaded VTS1 state supplies its schedule.
vangers.timer.after(8, function()
	vangers.save.set("runtime.timer", (vangers.save.get("runtime.timer") or 0) + 1)
end, "headless_runtime_timer")
