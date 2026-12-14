-- Shop PricePanel rows from ui/panels/shop_price. ActInt keeps the InfoPanel
-- pixels; this test pins the row order, labels and stat conditions.
vangers.api.require("ui/text")
local shop_price = vangers.api.require("ui/panels/shop_price")

local function lines(...)
	return shop_price.lines(...)
end

local function texts(rows)
	local result = {}
	for _, row in ipairs(rows) do
		result[#result + 1] = row.text
	end
	return result
end

test("shop price panel formats a mech", function()
	local rows = lines(
		"mech", "mech", true, true, false, false, false, "Mech",
		100, 50, "", "", "", "", "10", "20", "30", "40", "50", "60", "", ""
	)
	expect_equal(#rows, 7)
	expect_equal(rows[1].text, "Mech")
	expect_true(rows[1].highlight)
	expect_equal(rows[2].text, "Cost: 100 $")
	expect_equal(rows[3].text, "Energy Shield: 10")
	expect_equal(rows[4].text, "Restoring Speed: 20")
	expect_equal(rows[5].text, "Armor: 30 Velocity: 40")
	expect_equal(rows[6].text, "Spiral Capacity: 50")
	expect_equal(rows[7].text, "Air Reserve: 60")
end)

test("shop price panel uses sell price and hides stats when selling", function()
	local rows = lines(
		"mech", "mech", true, true, true, false, false, "Mech",
		100, 50, "", "", "", "", "10", "20", "30", "40", "50", "60", "", ""
	)
	expect_equal(#rows, 2)
	expect_equal(rows[2].text, "Cost: 50 $")
end)

test("shop price panel shows broken mechs without price", function()
	local rows = lines(
		"mech", "mech", true, true, false, false, true, "Mech",
		100, 50, "", "", "", "", "10", "20", "30", "40", "50", "60", "", ""
	)
	expect_equal(#rows, 7)
	expect_equal(rows[2].text, "Broken...")
	expect_equal(rows[3].text, "Energy Shield: 10")
end)

test("shop price panel formats weapons, devices and ammo", function()
	local weapon = lines(
		"item", "weapon", true, true, false, false, false, "Gun",
		10, 5, "1", "2", "3", "4", "", "", "", "", "", "", "", ""
	)
	expect_equal(#weapon, 6)
	expect_equal(weapon[2].text, "Cost: 10 $")
	expect_equal(weapon[3].text, "Damage: 1")
	expect_equal(weapon[4].text, "Load: 2")
	expect_equal(weapon[5].text, "Shots/Sec: 3")
	expect_equal(weapon[6].text, "Burst: 4")

	local device = lines(
		"item", "device", true, true, false, false, false, "Device",
		10, 5, "", "", "", "", "", "", "", "", "", "", "7", ""
	)
	expect_equal(#device, 3)
	expect_equal(device[3].text, "Working Time: 7sec")

	local ammo = lines(
		"item", "ammo", true, true, false, false, false, "Ammo",
		10, 5, "1", "", "", "", "", "", "", "", "", "", "", "2"
	)
	expect_equal(#ammo, 4)
	expect_equal(ammo[3].text, "Damage: 1")
	expect_equal(ammo[4].text, "In Pack: 2")
end)

test("shop price panel hides price-dependent rows when the world is unable", function()
	local rows = lines(
		"item", "weapon", true, true, false, true, false, "Gun",
		10, 5, "1", "2", "3", "4", "", "", "", "", "", "", "", ""
	)
	expect_equal(#rows, 4)
	expect_equal(rows[2].text, "Damage: 1")
	expect_equal(rows[3].text, "Shots/Sec: 3")
end)

test("shop price panel keeps the name when the entry has no data", function()
	local rows = lines(
		"item", "ammo", false, false, false, false, false, "Ammo",
		0, 0, "", "", "", "", "", "", "", "", "", "", "", ""
	)
	expect_equal(#rows, 1)
	expect_equal(rows[1].text, "Ammo")
end)

test("shop price decision flattens text and highlight pairs", function()
	local flat = { shop_price.decision(
		"item", "ammo", true, true, false, false, false, "Ammo",
		10, 5, "1", "", "", "", "", "", "", "", "", "", "", "2"
	) }
	expect_equal(#flat, 8)
	expect_equal(flat[1], "Ammo")
	expect_true(flat[2])
	expect_equal(flat[3], "Cost: 10 $")
	expect_false(flat[4])
	expect_equal(flat[7], "In Pack: 2")
	expect_false(flat[8])
end)

test("shop price labels follow the active language", function()
	local text = vangers.api.require("ui/text")
	text.select("ru")
	local rows = lines(
		"item", "ammo", true, true, false, false, false, "Ammo",
		10, 5, "1", "", "", "", "", "", "", "", "", "", "", "2"
	)
	expect_equal(rows[2].text, "Цена: 10 $")
	expect_equal(rows[3].text, "Урон: 1")
	expect_equal(rows[4].text, "В пакете: 2")
	text.select("en")
end)
