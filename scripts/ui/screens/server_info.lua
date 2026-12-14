-- Server info action validation. The native iScreen keeps the server/game
-- values and runs the game list, Hall of Fame, chat, start, player setup,
-- results and disconnect events.
local screen = vangers.api.require("ui/screen")

return screen.new("server_info", {
	back = function()
		return {}
	end,
	game = function()
		return {}
	end,
	hall_of_fame = function()
		return {}
	end,
	chat = function()
		return {}
	end,
	start_game = function()
		return {}
	end,
	player = function()
		return {}
	end,
	game_info = function()
		return {}
	end,
})
