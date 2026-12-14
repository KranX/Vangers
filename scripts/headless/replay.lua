-- Deterministic RNG/order replay scenario. The draw order is part of the
-- contract: ai, loot, then world, with each stream independent.
local function restore_or_seed(name, fallback)
	local saved = vangers.save.get("rng." .. name)
	if saved then
		vangers.rng.set_state(name, saved)
	else
		vangers.rng.seed(name, fallback)
	end
end

restore_or_seed("ai", 12345)
restore_or_seed("loot", 67890)
restore_or_seed("world", 24680)

vangers.events.on("world.tick", function(ev)
	local ai = vangers.rng.int("ai", 1000)
	local loot = vangers.rng.int("loot", 1000)
	local world = vangers.rng.int("world", 1000)

	for _, entity in ipairs(vangers.world.entities()) do
		if entity.kind == "courier" then
			vangers.world.order_move(
				entity.index,
				entity.generation,
				entity.x + (ai % 3),
				entity.y + (loot % 3)
			)
		end
	end

	vangers.save.set("rng.last", ai * 1000000 + loot * 1000 + world)
	vangers.save.set("rng.ticks", (vangers.save.get("rng.ticks") or 0) + 1)
	vangers.save.set("rng.ai", vangers.rng.get_state("ai"))
	vangers.save.set("rng.loot", vangers.rng.get_state("loot"))
	vangers.save.set("rng.world", vangers.rng.get_state("world"))
	vangers.save.set("replay.tick", ev.tick)
end)
