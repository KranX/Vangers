-- Generated iScreen graph schema checks (UI-14 phase 5).
--
-- The files are generated from the pinned data/iscreen/oftr*.scr sources at
-- 9f37f69d^ with the dev-only vangers_ui_content_ir tool. The full TOML is
-- parsed by the C++ loader and covered by the UI suite; these checks pin the
-- generated structure without exceeding the Lua TOML parser budget.
local expected = {
	en = { elements = 1103 },
	ru = { elements = 1110 },
}

local function count(text, needle)
	local total, position = 0, 1
	while true do
		local start_pos, end_pos = string.find(text, needle, position, true)
		if start_pos == nil then
			return total
		end
		total = total + 1
		position = end_pos + 1
	end
end

for language, spec in pairs(expected) do
	local source = vangers.api.require("data/iscreen/oftr_" .. language)
	expect_true(type(source) == "string", language .. " iScreen module must return TOML")
	expect_true(
		string.find(source, "num_fonts = 5", 1, true) ~= nil,
		language .. " font count"
	)
	expect_true(
		string.find(source, 'default_screen = "Main Screen"', 1, true) ~= nil,
		language .. " default screen"
	)
	expect_equal(count(source, "[[screens]]"), 68, language .. " screen count")
	expect_equal(count(source, "[[screens.objects]]"), 749, language .. " object count")
	expect_equal(
		count(source, "[[screens.objects.elements]]"),
		spec.elements,
		language .. " element count"
	)
	expect_equal(
		count(source, "[[screens.objects.events]]"),
		710,
		language .. " object event count"
	)
	expect_equal(count(source, "[[screens.events]]"), 17, language .. " screen event count")
	expect_equal(count(source, "[[texts]]"), 3, language .. " text table")
	expect_equal(count(source, 'name = "Main Screen"'), 1, language .. " main screen")
	expect_equal(count(source, 'name = "New Game Option"'), 1, language .. " new game object")
	expect_equal(
		count(source, 'name = "Options screen II"'),
		1,
		language .. " options screen"
	)
end
