local screen = vangers.require("ui/screen")

local function item(payload)
	local name = screen.name(payload.item, "item")
	if name == nil then
		return nil, "item must be a non-empty name"
	end
	local count = screen.int(payload.count or 1, 1, 100, "count")
	if count == nil then
		return nil, "count must be an integer in 1..100"
	end
	return { item = name, count = count }
end

return screen.new("inventory", {
	use = item,
	drop = item,
	equip = item,
	unequip = item,
	close = function()
		return {}
	end,
})
