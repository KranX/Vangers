-- Game parameters action validation. The native iScreen keeps the trigger/list
-- and input objects and the OK/Cancel events; the shared layout rows only name
-- the parameter row the click landed on.
local screen = vangers.require("ui/screen")

local actions = {
	ok = function()
		return {}
	end,
	cancel = function()
		return {}
	end,
}
for index = 0, 7 do
	actions["param" .. index] = function()
		return {}
	end
end

return screen.new("server_game_params", actions)
