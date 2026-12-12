-- Game selection action validation. The native iScreen keeps the game titles,
-- the selection state and the parameters transitions.
local screen = vangers.require("ui/screen")

return screen.new("server_select_game", {
	back = function()
		return {}
	end,
	van_war = function()
		return {}
	end,
	mechosoma = function()
		return {}
	end,
	passembloss = function()
		return {}
	end,
})
