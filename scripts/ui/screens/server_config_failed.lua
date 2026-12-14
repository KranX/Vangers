-- Failed-config page action validation. The native iScreen keeps the Back
-- event back to the player settings.
local screen = vangers.api.require("ui/screen")

return screen.new("server_config_failed", {
	back = function()
		return {}
	end,
})
