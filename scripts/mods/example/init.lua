-- Example mod used by the modded multiplayer acceptance run.
-- The C++ reference modes (snake, timed race, campaign) are declared in
-- content/types.toml. The `example:hot_zone` mode is a scripted Lua rule kind
-- whose durable state lives in replicated entities.

vangers.log("example: mod loaded")
vangers.require("mods/example/hot_zone")

-- Prove the native replicated-entity bridge is live for every mode. The
-- handler logs the first record; the rules decide what the record means.
local first_replicated_entity = true
vangers.events.on("entity_created", function(event)
	if first_replicated_entity then
		first_replicated_entity = false
		vangers.log("example: Lua sees replicated entity id=" .. tostring(event.id))
	end
end)

return { name = "example" }
