-- Internet host action validation. The native iScreen keeps the host name
-- input, proxy trigger and the OK/back/resolve events.
local screen = vangers.api.require("ui/screen")

return screen.new("server_host", {
	back = function()
		return {}
	end,
	edit_host = function()
		return {}
	end,
	proxy = function()
		return {}
	end,
	proxy_server = function()
		return {}
	end,
	proxy_port = function()
		return {}
	end,
	ok = function()
		return {}
	end,
})
