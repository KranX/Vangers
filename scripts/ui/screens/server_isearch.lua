-- Internet server list action validation. The native iScreen keeps the server
-- rows, Up/Update/Down and Back events; the layout only names the source
-- intents.
local screen = vangers.api.require("ui/screen")

local actions = {
	back = function()
		return {}
	end,
	up = function()
		return {}
	end,
	update = function()
		return {}
	end,
	down = function()
		return {}
	end,
}
for index = 0, 4 do
	actions["list" .. index] = function()
		return {}
	end
end

return screen.new("server_isearch", actions)
