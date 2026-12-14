-- Port setup action validation. The native iScreen keeps the port input and
-- the default/back events.
local screen = vangers.api.require("ui/screen")

return screen.new("server_port", {
	back = function()
		return {}
	end,
	edit_port = function()
		return {}
	end,
	default = function()
		return {}
	end,
})
