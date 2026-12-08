-- Static validation for the multiplayer results layouts. Results only appear
-- after a network game, so there is no canonical live fixture: the rows, hit
-- boxes and named actions are checked against the original iscreen objects.

vangers.require("data/toml")
vangers.require("ui/layout")

local layout = vangers.ui.layout

local function load(name, actions)
	local screen, error_message = layout.load(name, actions)
	expect_true(screen ~= nil, name .. ": " .. tostring(error_message))
	return screen
end

local first_actions = { details = true, back = true }
local detail_actions = { back = true }

test("results main page mirrors the ten legacy rows", function()
	local screen = load("ui/layouts/results_chrome", first_actions)
	expect_equal(screen.width, 800)
	expect_equal(screen.height, 600)
	expect_equal(#screen.widgets, 32)

	local title = layout.find(screen, "title")
	expect_equal(title.legacy_object, "TitleStr")

	for index = 0, 9 do
		local y = 80 + index * 40
		local place = layout.find(screen, "place" .. index)
		expect_equal(place.legacy_object, "Place" .. index)
		expect_equal(place.kind, "label")
		expect_equal(place.x, 20)
		expect_equal(place.y, y)

		local name = layout.find(screen, "name" .. index)
		expect_equal(name.legacy_object, "Prm" .. index)
		expect_equal(name.kind, "button")
		expect_equal(name.action, "details")
		expect_equal(name.x, 100)
		expect_equal(name.y, y)

		local score = layout.find(screen, "score" .. index)
		expect_equal(score.legacy_object, "NumStr" .. index)
		expect_equal(score.kind, "label")
		expect_equal(score.x, 600)
		expect_equal(score.y, y)
	end

	local back = layout.find(screen, "back")
	expect_equal(back.legacy_object, "Back Option")
	expect_equal(back.action, "back")

	local hit = layout.hit_test(screen, 150, 80)
	expect_true(hit ~= nil)
	expect_equal(hit.id, "name0")
end)

test("results detail page keeps the offset rows non-selectable", function()
	local screen = load("ui/layouts/results_detail", detail_actions)
	expect_equal(screen.width, 1600)
	expect_equal(screen.height, 600)
	expect_equal(#screen.widgets, 32)

	for index = 0, 9 do
		local y = 80 + index * 40
		local name = layout.find(screen, "name" .. index)
		expect_equal(name.legacy_object, "Prm" .. index)
		expect_equal(name.kind, "label")
		expect_equal(name.action, nil)
		expect_equal(name.x, 900)
		expect_equal(name.y, y)
		expect_equal(layout.find(screen, "place" .. index).x, 820)
		expect_equal(layout.find(screen, "score" .. index).x, 1400)
	end

	local back = layout.find(screen, "back")
	expect_equal(back.legacy_object, "Back Option")
	expect_equal(back.action, "back")
	expect_equal(back.x, 820)
end)
