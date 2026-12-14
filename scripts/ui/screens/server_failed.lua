-- Connection-failed page action validation. The native iScreen keeps the OK
-- event that returns to the server list.
local screen = vangers.api.require("ui/screen")

return screen.new("server_failed", {
	back = function()
		return {}
	end,
})
