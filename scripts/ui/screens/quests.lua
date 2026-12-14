local screen = vangers.api.require("ui/screen")

return screen.new("quests", {
	accept = function(payload)
		local id = screen.name(payload.id, "quest id")
		if id == nil then
			return nil, "quest id must be a non-empty name"
		end
		return { id = id }
	end,
	complete = function(payload)
		local id = screen.name(payload.id, "quest id")
		if id == nil then
			return nil, "quest id must be a non-empty name"
		end
		return { id = id }
	end,
	close = function()
		return {}
	end,
})
