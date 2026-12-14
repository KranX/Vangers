local screen = vangers.api.require("ui/screen")

local function trade(payload)
	local item = screen.name(payload.item, "item")
	if item == nil then
		return nil, "item must be a non-empty name"
	end
	local count = screen.int(payload.count or 1, 1, 100, "count")
	if count == nil then
		return nil, "count must be an integer in 1..100"
	end
	return { item = item, count = count }
end

return screen.new("escave", {
	shop = function()
		return {}
	end,
	inventory = function()
		return {}
	end,
	parameters = function()
		return {}
	end,
	leave = function()
		return {}
	end,
	buy = trade,
	sell = trade,
	repair = function()
		return {}
	end,
})
