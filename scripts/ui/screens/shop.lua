local screen = vangers.api.require("ui/screen")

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

local function mech(payload)
	local name = screen.name(payload.mech, "mech")
	if name == nil then
		return nil, "mech must be a non-empty name"
	end
	return { mech = name }
end

return screen.new("shop", {
	buy = item,
	sell = item,
	restock = item,
	buy_mech = mech,
	sell_mech = mech,
	close = function()
		return {}
	end,
})
