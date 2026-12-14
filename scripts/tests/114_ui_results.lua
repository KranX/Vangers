-- Static validation for the multiplayer results layouts. Results only appear
-- after a network game; the page harness seeds deterministic rows with
-- VANGERS_UI_TEST_RESULTS for the live screenshot A/B, while this test checks
-- the row geometry, native bindings and named actions against the original
-- iscreen objects.

vangers.api.require("data/toml")
vangers.api.require("ui/layout")

local layout = vangers.ui.layout

local function load(name, actions)
	local screen, error_message = layout.load(name, actions)
	expect_true(screen ~= nil, name .. ": " .. tostring(error_message))
	return screen
end

local first_actions = { details = true, back = true }
local detail_actions = { back = true }

test("results main page owns the ten rows", function()
	local screen = load("ui/layouts/results_chrome", first_actions)
	expect_equal(screen.width, 800)
	expect_equal(screen.height, 600)
	expect_equal(#screen.widgets, 32)

	local title = layout.find(screen, "title")
	expect_equal(title.text, "results.game_title")
	expect_equal(title.native_object, "TitleStr")

	for index = 0, 9 do
		local y = 80 + index * 40
		local place = layout.find(screen, "place" .. index)
		expect_equal(place.kind, "label")
		expect_equal(place.x, 20)
		expect_equal(place.y, y)
		expect_equal(place.native_object, "Place" .. index)
		expect_equal(place.native_text, true)
		expect_equal(place.native_center, true)

		local name = layout.find(screen, "name" .. index)
		expect_equal(name.kind, "hitbox")
		expect_equal(name.action, "details")
		expect_equal(name.x, 100)
		expect_equal(name.y, y)
		expect_equal(name.native_object, "Prm" .. index)

		local score = layout.find(screen, "score" .. index)
		expect_equal(score.kind, "label")
		expect_equal(score.x, 600)
		expect_equal(score.y, y)
		expect_equal(score.native_object, "PrmNum" .. index)
	end

	local back = layout.find(screen, "back")
	expect_equal(back.action, "back")
	expect_equal(back.x, 481)
	expect_equal(back.text, "results.ok")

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
		expect_equal(name.kind, "label")
		expect_equal(name.action, nil)
		expect_equal(name.x, 900)
		expect_equal(name.y, y)
		expect_equal(layout.find(screen, "place" .. index).x, 820)
		expect_equal(layout.find(screen, "score" .. index).x, 1400)
	end

	local back = layout.find(screen, "back")
	expect_equal(back.action, "back")
	expect_equal(back.x, 1261)
	expect_equal(layout.find(screen, "title").x, 800)
	expect_equal(layout.find(screen, "name0").native_text, true)
end)
