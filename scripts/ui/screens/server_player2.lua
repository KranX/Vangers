-- Second player-settings page action validation. It runs the same native
-- name/color/back events as server_player; only the font geometry differs.
local screen = vangers.api.require("ui/screen")

return screen.new("server_player2", {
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
