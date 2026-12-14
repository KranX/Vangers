-- Shop list menu content from ui/panels/shop_list. ActInt keeps the fncMenu
-- pixels; this test pins which bought entries appear and in what order.
vangers.api.require("ui/text")
local shop_list = vangers.api.require("ui/panels/shop_list")

local function entry(has_data, has_name, class_id, name, code)
	return {
		has_data = has_data,
		has_name = has_name,
		class_id = class_id,
		name = name,
		code = code,
	}
end

test("shop list keeps only mechs with live data and a name", function()
	local rows = shop_list.rows("mech", {
		entry(true, true, 0, "Mech A", 7),
		entry(false, true, 0, "Mech B", 8),
		entry(true, false, 0, "", 9),
		entry(true, true, 0, "Mech C", 10),
	})
	expect_equal(#rows, 2)
	expect_equal(rows[1].name, "Mech A")
	expect_equal(rows[1].code, 7)
	expect_equal(rows[2].name, "Mech C")
	expect_equal(rows[2].code, 10)
end)

test("shop list splits items and weapons by inventory class", function()
	local entries = {
		entry(true, true, shop_list.ITEM_CLASS, "Item A", 1),
		entry(true, true, shop_list.WEAPON_CLASS, "Weapon A", 2),
		entry(true, true, shop_list.ITEM_CLASS, "Item B", 3),
	}
	local items = shop_list.rows("item", entries)
	expect_equal(#items, 2)
	expect_equal(items[1].name, "Item A")
	expect_equal(items[2].name, "Item B")

	local weapons = shop_list.rows("weapon", entries)
	expect_equal(#weapons, 1)
	expect_equal(weapons[1].name, "Weapon A")
	expect_equal(weapons[1].code, 2)
end)

test("shop list keeps the original order and allows an empty result", function()
	expect_equal(#shop_list.rows("item", {}), 0)
	expect_equal(#shop_list.rows("item", {
		entry(false, true, shop_list.ITEM_CLASS, "Hidden", 1),
	}), 0)
end)

test("shop list decision flattens name and code pairs", function()
	local flat = {
		shop_list.decision(
			"item",
			3,
			true, true, shop_list.ITEM_CLASS, "Item A", 10,
			true, true, shop_list.WEAPON_CLASS, "Weapon", 11,
			false, true, shop_list.ITEM_CLASS, "Hidden", 12
		),
	}
	expect_equal(#flat, 2)
	expect_equal(flat[1], "Item A")
	expect_equal(flat[2], 10)
end)

test("shop list rejects unknown modes and malformed decisions", function()
	expect_error(function()
		shop_list.rows("unknown", { entry(true, true, 0, "Item", 1) })
	end)
	expect_error(function()
		shop_list.decision("item", 1, true, true)
	end)
	expect_error(function()
		shop_list.decision("item", -1)
	end)
end)
