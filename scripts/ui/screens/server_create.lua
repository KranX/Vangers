-- Create-server page action validation. The native iScreen keeps the Back
-- event and returns to the multiplayer page.
local screen = vangers.api.require("ui/screen")

return screen.new("server_create", {
	back = function()
		return {}
	end,
})
