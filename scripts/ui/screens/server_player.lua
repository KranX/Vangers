-- Player settings action validation. The native iScreen keeps the name input,
-- color trigger and Back/connect events.
local screen = vangers.api.require("ui/screen")

return screen.new("server_player", {
	back = function()
		return {}
	end,
	edit_name = function()
		return {}
	end,
	color = function()
		return {}
	end,
})
