local screen = vangers.api.require("ui/screen")

-- Category menu of the original "Controls screen2": movement, utility,
-- combat, camera and multiplayer/misc pages.
return screen.new("controls", {
	movement = function()
		return {}
	end,
	utility = function()
		return {}
	end,
	combat = function()
		return {}
	end,
	camera = function()
		return {}
	end,
	misc = function()
		return {}
	end,
	back = function()
		return {}
	end,
})
