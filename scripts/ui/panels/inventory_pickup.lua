-- Inventory pickup toggles. The legacy INV_BUTTON objects still own the
-- animation and mouse hit testing; this module owns the on/off action.
vangers.ui = vangers.ui or {}

local inventory_pickup = {}

-- `kind` is "items" or "weapons"; `current` is the legacy toggle state.
function inventory_pickup.toggle(kind, current)
	if kind ~= "items" and kind ~= "weapons" then
		error("unknown inventory pickup kind: " .. tostring(kind), 3)
	end
	if type(current) ~= "boolean" then
		error("current must be a boolean", 3)
	end
	return not current
end

function inventory_pickup.decision(kind, current)
	return inventory_pickup.toggle(kind, current)
end

vangers.ui.inventory_pickup = inventory_pickup
return inventory_pickup
