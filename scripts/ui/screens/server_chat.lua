-- Chat room action validation. The native iScreen keeps the chat input and
-- scrollback plus the server-info/start events.
local screen = vangers.api.require("ui/screen")

return screen.new("server_chat", {
	back = function()
		return {}
	end,
	start_game = function()
		return {}
	end,
})
