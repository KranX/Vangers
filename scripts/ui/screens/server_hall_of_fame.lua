-- Hall of Fame action validation. The native iScreen keeps the player columns,
-- the game selection and the Back event.
local screen = vangers.api.require("ui/screen")

return screen.new("server_hall_of_fame", {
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
