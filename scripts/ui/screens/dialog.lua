local screen = vangers.api.require("ui/screen")

return screen.new("dialog", {
	answer = function(payload)
		local index = screen.int(payload.index, 0, 100, "answer")
		if index == nil then
			return nil, "answer index must be an integer in 0..100"
		end
		return { index = index }
	end,
	advance = function()
		return {}
	end,
	command = function(payload)
		local name = screen.name(payload.name, "command")
		if name == nil then
			return nil, "command must be a non-empty name"
		end
		return { name = name }
	end,
	accept = function()
		return { index = 0 }
	end,
	decline = function()
		return { index = 1 }
	end,
	close = function()
		return {}
	end,
})
