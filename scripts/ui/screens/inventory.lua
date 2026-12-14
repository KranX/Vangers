-- Live ActInt inventory overlay. The native ActInt dispatcher keeps drawing the
-- inventory background, item matrix, counters and InfoPanel; this screen
-- declares the interactive structure and validates the named actions that the
-- layout forwards to the original buttons.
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

return screen.new("inventory", {
	use = item,
	drop = item,
	equip = item,
	unequip = item,
	close = function()
		return {}
	end,
	pickup_weapons = function()
		return {}
	end,
	pickup_items = function()
		return {}
	end,
	toggle_inventory = function()
		return {}
	end,
})
