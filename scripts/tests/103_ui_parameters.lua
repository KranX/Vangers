-- Escave PARAMETERS overlay: TOML line structure, live values and the flat
-- decision values consumed by the C++ InfoPanel bridge.
vangers.api.require("data/toml")
vangers.api.require("ui/text")
vangers.api.require("ui/layout")
local parameters = vangers.api.require("ui/panels/parameters")

test("parameters panel layout expands live rows", function()
	local screen = assert(vangers.ui.layout.load("ui/layouts/parameters_panel"))
	expect_equal(#screen.widgets, 1)
	expect_equal(screen.widgets[1].kind, "info_panel")
	expect_equal(#screen.lines, 3)

	local lines = parameters.lines(42, 7)
	expect_equal(#lines, 5)
	expect_equal(lines[1].text, "LUCK")
	expect_false(lines[1].highlight)
	expect_equal(lines[2].text, "42")
	expect_equal(lines[2].value, 42)
	expect_false(lines[2].highlight)
	expect_equal(lines[3].text, "")
	expect_equal(lines[4].text, "DOMINANCE")
	expect_equal(lines[5].text, "7")
	expect_equal(lines[5].value, 7)
	expect_false(lines[5].highlight)
end)

test("parameters panel highlights values at 100", function()
	local lines = parameters.lines(99, 100)
	expect_false(lines[2].highlight)
	expect_true(lines[5].highlight)

	lines = parameters.lines(100, 101)
	expect_true(lines[2].highlight)
	expect_true(lines[5].highlight)
end)

test("parameters panel decision is a flat text/highlight list", function()
	local flat = { parameters.decision(42, 7) }
	expect_equal(#flat, 10)
	expect_equal(flat[1], "LUCK")
	expect_false(flat[2])
	expect_equal(flat[3], 42)
	expect_false(flat[4])
	expect_equal(flat[7], "DOMINANCE")
	expect_equal(flat[9], 7)
end)

test("parameters panel localizes labels", function()
	local catalog = vangers.api.require("ui/text")
	catalog.select("ru")
	local ok, err = pcall(function()
		local lines = parameters.lines(5, 6)
		expect_equal(lines[1].text, "УДАЧА")
		expect_equal(lines[4].text, "АВТОРИТЕТ")
		local flat = { parameters.decision(5, 6) }
		expect_equal(flat[1], "УДАЧА")
		expect_equal(flat[7], "АВТОРИТЕТ")
	end)
	catalog.select("en")
	if not ok then
		error(err, 0)
	end
	expect_equal(parameters.lines(5, 6)[1].text, "LUCK")
end)

test("parameters panel rejects invalid live values", function()
	expect_error(function()
		parameters.lines(1.5, 2)
	end)
	expect_error(function()
		parameters.lines(1, "2")
	end)
end)

test("info_panel layouts require line descriptions", function()
	local screen = vangers.ui.layout.parse([=[
name = "bad_panel"
width = 10
height = 10
[[widgets]]
id = "panel"
kind = "info_panel"
x = 0
y = 0
w = 10
h = 10
]=])
	local valid, err = vangers.ui.layout.validate(screen)
	expect_nil(valid)
	expect_true(err:find("layout.lines") ~= nil, err)
end)
