-- Inventory pickup actions from ui/panels/inventory_pickup. The legacy
-- INV_BUTTON art and hit testing stay in ActInt; this pins the toggle decision.
vangers.api.require("ui/text")
local inventory_pickup = vangers.api.require("ui/panels/inventory_pickup")

test("inventory pickup toggles items and weapons", function()
	expect_true(inventory_pickup.toggle("items", false))
	expect_false(inventory_pickup.toggle("items", true))
	expect_true(inventory_pickup.toggle("weapons", false))
	expect_false(inventory_pickup.toggle("weapons", true))
end)

test("inventory pickup decision returns the new state", function()
	expect_true(inventory_pickup.decision("items", false))
	expect_false(inventory_pickup.decision("weapons", true))
end)

test("inventory pickup rejects unknown kinds and states", function()
	expect_error(function()
		inventory_pickup.toggle("unknown", false)
	end)
	expect_error(function()
		inventory_pickup.toggle("items", 1)
	end)
end)
