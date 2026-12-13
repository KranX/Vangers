-- Example mod used by the modded multiplayer acceptance run.
-- The `example:snake` mode is declared in content/types.toml; launch the game
-- with VANGERS_GAME_MODE=example:snake to create that mode.

vangers.log("example: mod loaded")

-- Prove the native replicated-entity bridge is live. The handler logs the
-- first record; gameplay itself still uses the C++ checkpoint driver.
local first_replicated_entity = true
vangers.events.on("entity_created", function(event)
	if first_replicated_entity then
		first_replicated_entity = false
		vangers.log("example: Lua sees replicated entity id=" .. tostring(event.id))
	end
end)

return { name = "example" }
