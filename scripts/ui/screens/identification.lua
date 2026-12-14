-- Identification screen action validation. The native iScreen keeps the text
-- input, color trigger and connect/back events; the layout actions only name
-- the user intent before the original mouse click is forwarded.
local screen = vangers.api.require("ui/screen")

return screen.new("identification", {
	back = function()
		return {}
	end,
	ok = function()
		return {}
	end,
	color = function()
		return {}
	end,
	edit_name = function()
		return {}
	end,
	edit_password = function()
		return {}
	end,
})
