-- Inventory item info panel from ui/panels/inventory_info. ActInt keeps the
-- InfoPanel pixels; this test pins the row order, labels and price rules.
vangers.api.require("ui/text")
local inventory_info = vangers.api.require("ui/panels/inventory_info")

local function texts(rows)
	local result = {}
	for _, row in ipairs(rows) do
		result[#result + 1] = row.text
	end
	return result
end

test("inventory info formats an item with comments and load", function()
	local rows = inventory_info.lines(
		"RUBBOX", { "A box.", "Handle with care." }, true, "Load: 3", false, false, 0
	)
	expect_equal(#rows, 4)
	expect_equal(rows[1].text, "RUBBOX")
	expect_true(rows[1].highlight)
	expect_equal(rows[2].text, "A box.")
	expect_false(rows[2].highlight)
	expect_equal(rows[3].text, "Handle with care.")
	expect_equal(rows[4].text, "Load: 3")
end)

test("inventory info shows the escave sell price", function()
	local rows = inventory_info.lines("RUBBOX", {}, false, "", true, true, 42)
	expect_equal(#rows, 2)
	expect_equal(rows[2].text, "Cost: 42 $")
end)

test("inventory info shows the undefined price when data is missing", function()
	local rows = inventory_info.lines("RUBBOX", {}, false, "", true, false, 0)
	expect_equal(#rows, 2)
	expect_equal(rows[2].text, "Cost: UNDEFINED")
end)

test("inventory info hides the price outside the escave", function()
	local rows = inventory_info.lines("RUBBOX", {}, false, "", false, false, 0)
	expect_equal(#rows, 1)
end)

test("inventory info decision flattens comments and text pairs", function()
	local flat = {
		inventory_info.decision(
			"RUBBOX", 2, true, "Load: 3", true, true, 42,
			"A box.", "Handle with care."
		),
	}
	expect_equal(#flat, 10)
	expect_equal(flat[1], "RUBBOX")
	expect_true(flat[2])
	expect_equal(flat[3], "A box.")
	expect_false(flat[4])
	expect_equal(flat[9], "Cost: 42 $")
	expect_false(flat[10])
end)

test("inventory info rejects malformed decisions", function()
	expect_error(function()
		inventory_info.decision("RUBBOX", 1, false, "", false, false, 0)
	end)
	expect_error(function()
		inventory_info.decision("RUBBOX", -1, false, "", false, false, 0)
	end)
end)

test("inventory info labels follow the active language", function()
	local text = vangers.api.require("ui/text")
	text.select("ru")
	local rows = inventory_info.lines("РУБОКС", {}, false, "", true, true, 42)
	expect_equal(rows[2].text, "Цена: 42 $")
	rows = inventory_info.lines("РУБОКС", {}, false, "", true, false, 0)
	expect_equal(rows[2].text, "Цена: НЕОПРЕДЕЛЕНА")
	text.select("en")
end)
