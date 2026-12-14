-- Host configuration action validation. The native iScreen keeps the name
-- input, game list and the OK/back/connect event lines.
local screen = vangers.api.require("ui/screen")

return screen.new("server_register", {
	back = function()
		return {}
	end,
	edit_name = function()
		return {}
	end,
	game = function()
		return {}
	end,
	ok = function()
		return {}
	end,
})
