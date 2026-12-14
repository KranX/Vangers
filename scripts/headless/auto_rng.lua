-- Headless RNG/order replay without manual stream bookkeeping. The save bundle
-- is expected to restore the RNG streams automatically.
vangers.events.on("world.tick", function(ev)
	local roll = vangers.rng.int("auto", 1000)
	local legacy = vangers.rng.legacy_int("auto.legacy", 100)

	for _, entity in ipairs(vangers.world.entities()) do
		if entity.kind == "courier" then
			vangers.world.order_move(
				entity.index,
				entity.generation,
				entity.x + (roll % 3),
				entity.y + (legacy % 3)
			)
		end
	end

	vangers.save.set("auto.last", roll * 1000 + legacy)
	vangers.save.set("auto.ticks", (vangers.save.get("auto.ticks") or 0) + 1)
	vangers.save.set("auto.tick", ev.tick)
end)
