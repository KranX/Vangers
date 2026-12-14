-- Multiplayer entry page actions. The native iScreen keeps drawing the page
-- and running the Join/Create/Port/Main Menu events; the layout only names the
-- source intents before the original click is forwarded.
local screen = vangers.api.require("ui/screen")

return screen.new("lan", {
	join = function()
		return {}
	end,
	create = function()
		return {}
	end,
	port = function()
		return {}
	end,
	back = function()
		return {}
	end,
})
