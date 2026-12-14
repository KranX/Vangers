-- Live escave location chrome. The headless `escave` screen stays a 640x480
-- shop/mech model; this screen validates the six live bitmap buttons that sit
-- on the 800x600 location page.
local screen = vangers.api.require("ui/screen")

return screen.new("escave_chrome", {
	save = function()
		return {}
	end,
	leave = function()
		return {}
	end,
	next_phrase = function()
		return {}
	end,
	quests = function()
		return {}
	end,
	shop = function()
		return {}
	end,
	ask = function()
		return {}
	end,
})
