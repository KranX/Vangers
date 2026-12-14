-- Game selection action validation. The native iScreen keeps the game titles,
-- the selection state and the parameters transitions.
local screen = vangers.api.require("ui/screen")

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
	select_mode = function(payload)
		local name, error_message = screen.name(payload.name, "mode")
		if not name then
			return nil, error_message
		end
		return { name = name }
	end,
	select_mode_page = function()
		return {}
	end,
})
