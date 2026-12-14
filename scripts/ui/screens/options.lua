local screen = vangers.api.require("ui/screen")

return screen.new("options", {
	graphics = function()
		return {}
	end,
	sound = function()
		return {}
	end,
	controls = function()
		return {}
	end,
	back = function()
		return {}
	end,
})
