-- Deployable turret side mod. It does not register a game mode, so it can run
-- alongside any other network mod. Durable objects are replicated entities;
-- the local player's client owns its turret and fireballs.

vangers.log("turret: mod loaded")
vangers.require("mods/turret/turret")

return { name = "turret" }
