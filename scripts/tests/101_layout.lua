-- Static TOML layout pipeline tests.

vangers.api.require("data/toml")
vangers.api.require("ui/layout")

local layout = vangers.ui.layout

local screens = {
	{ "ui/layouts/main_menu", {
		new_game = true,
		open_load = true,
		settings = true,
		multiplayer = true,
		credits = true,
		quit = true,
	} },
	{ "ui/layouts/load_menu", { select = true, back = true } },
	{ "ui/layouts/options", {
		graphics = true,
		sound = true,
		controls = true,
		back = true,
	} },
	{ "ui/layouts/settings", { set_volume = true, set_fullscreen = true, back = true } },
	{ "ui/layouts/escave", { buy = true, sell = true, leave = true } },
	{ "ui/layouts/shop", { buy = true, sell = true, close = true } },
	{ "ui/layouts/shop_actint", {} },
	{ "ui/layouts/inventory", {
		pickup_weapons = true,
		pickup_items = true,
		toggle_inventory = true,
	} },
	{ "ui/layouts/parameters", { close = true } },
	{ "ui/layouts/dialog", { accept = true, decline = true } },
	{ "ui/layouts/dialog_actint", {} },
	{ "ui/layouts/world_message", {} },
	{ "ui/layouts/hud", {} },
	{ "ui/layouts/quests", { accept = true, complete = true, close = true } },
	{ "ui/layouts/results", { next = true, menu = true } },
	{ "ui/layouts/results_chrome", { details = true, back = true } },
	{ "ui/layouts/results_detail", { back = true } },
}

test("layout pipeline loads every headless screen", function()
	for _, entry in ipairs(screens) do
		local screen, err = layout.load(entry[1], entry[2])
		expect_true(screen ~= nil, entry[1] .. ": " .. tostring(err))
		expect_equal(screen.name, entry[1]:match("([^/]+)$"))
		expect_true(#screen.widgets >= 1, entry[1] .. " widget count")
		expect_true(layout.describe(screen):find(screen.name) ~= nil, "description")
	end
end)

test("hud owns the function menu chrome", function()
	local screen = layout.load("ui/layouts/hud", {})
	local category = layout.find(screen, "category_menu")
	expect_equal(category.kind, "actint_menu")
	expect_equal(category.menu_type, 1)
	expect_equal(category.visible_items, 6)
	expect_equal(category.range_font, true)
	expect_equal(category.bml, "resource/actint/800x600/fncmenu/w01.bmo")
	expect_equal(#category.rows, 6)
	expect_equal(category.rows[1].text, "function_menu.off")
	expect_equal(category.rows[1]["function"], 0)
	expect_equal(category.rows[6]["function"], 6)

	local targets = layout.find(screen, "world_menu")
	expect_equal(targets.menu_type, 10)
	expect_equal(targets.visible_items, 5)
	expect_equal(#targets.rows, 1)

	local function_menu = layout.find(screen, "function_menu")
	expect_equal(function_menu.menu_type, 2)
	expect_equal(function_menu.x, 617)
	expect_equal(function_menu.visible_items, 6)
	expect_equal(function_menu.ibs, "resource/actint/800x600/fncmenu/w02")
end)

test("layout focus order follows y, then x, then id", function()
	local screen = layout.load("ui/layouts/main_menu", {
		new_game = true,
		open_load = true,
		settings = true,
		multiplayer = true,
		credits = true,
		quit = true,
	})
	local focus = layout.focus_order(screen)
	expect_equal(#focus, 6)
	expect_equal(focus[1].id, "new_game")
	expect_equal(focus[2].id, "load_game")
	expect_equal(focus[6].id, "quit")
	expect_equal(layout.next_focus(screen, "new_game", 1), "load_game")
	expect_equal(layout.next_focus(screen, "new_game", -1), "quit")
	expect_equal(layout.next_focus(screen, "quit", 1), "new_game")
end)

test("layout hit testing returns the topmost widget", function()
	local screen = layout.load("ui/layouts/shop", { buy = true, sell = true, close = true })
	local buy = layout.hit_test(screen, 50, 410)
	expect_true(buy ~= nil)
	expect_equal(buy.id, "buy")
	local outside = layout.hit_test(screen, 639, 479)
	expect_nil(outside)
	local found = layout.find(screen, "goods")
	expect_equal(found.kind, "list")
end)

test("layout validation rejects bad geometry and actions", function()
	local screen = layout.parse([=[
name = "bad"
width = 100
height = 100
[[widgets]]
id = "button"
kind = "button"
x = 90
y = 10
w = 20
h = 20
text = "bad"
action = "unknown"
]=])
	local valid, err = layout.validate(screen, { known = true })
	expect_nil(valid)
	expect_true(err:find("outside") ~= nil, err)

	local action = layout.parse([=[
name = "bad_action"
width = 100
height = 100
[[widgets]]
id = "button"
kind = "button"
x = 10
y = 10
w = 20
h = 20
text = "bad"
action = "unknown"
]=])
	valid, err = layout.validate(action, { known = true })
	expect_nil(valid)
	expect_true(err:find("not registered") ~= nil, err)

	local duplicate = layout.parse([=[
name = "duplicate"
width = 100
height = 100
[[widgets]]
id = "one"
kind = "label"
x = 1
y = 1
w = 10
h = 10
text = "a"
[[widgets]]
id = "one"
kind = "label"
x = 2
y = 2
w = 10
h = 10
text = "b"
]=])
	valid, err = layout.validate(duplicate)
	expect_nil(valid)
	expect_true(err:find("duplicate widget") ~= nil, err)

	local menu = layout.parse([=[
name = "bad_menu"
width = 100
height = 100
[[widgets]]
id = "menu"
kind = "actint_menu"
menu_type = 1
x = 1
y = 1
w = 10
h = 10
visible_items = 1
]=])
	valid, err = layout.validate(menu)
	expect_nil(valid)
	expect_true(err:find("rows") ~= nil, err)
end)
