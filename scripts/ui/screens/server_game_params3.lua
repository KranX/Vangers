-- Game parameters action validation. The native iScreen keeps the trigger,
-- number and OK/Cancel objects and their events; the layout names the row the
-- click landed on so the native hit test runs at the same position.
local screen = vangers.api.require("ui/screen")

local actions = {
	ok = function()
		return {}
	end,
	cancel = function()
		return {}
	end,
	beebos = function()
		return {}
	end,
	artefacts = function()
		return {}
	end,
	time = function()
		return {}
	end,
	nascency = function()
		return {}
	end,
	team = function()
		return {}
	end,
	access = function()
		return {}
	end,
	max_kills = function()
		return {}
	end,
	max_time = function()
		return {}
	end,
	world = function()
		return {}
	end,
	item1 = function()
		return {}
	end,
	item2 = function()
		return {}
	end,
	item_count1 = function()
		return {}
	end,
	item_count2 = function()
		return {}
	end,
	one_time = function()
		return {}
	end,
	checks = function()
		return {}
	end,
	escave = function()
		return {}
	end,
	mechos = function()
		return {}
	end,
}

return screen.new("server_game_params3", actions)

