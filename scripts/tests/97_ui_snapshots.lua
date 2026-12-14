-- Headless UI scenario and textual reference snapshots.

vangers.api.require("ui/state")
vangers.api.require("ui/snapshot")
vangers.api.require("ui/screens/main_menu")
vangers.api.require("ui/screens/settings")
vangers.api.require("ui/screens/shop")
vangers.api.require("ui/screens/inventory")
vangers.api.require("ui/screens/dialog")
vangers.api.require("ui/screens/results")

local ui = vangers.ui
local snapshot = vangers.ui.snapshot
local screen = vangers.ui.screen

test("ui scenario captures deterministic screen references", function()
	local state = ui.new("main_menu")
	expect_equal(
		assert(snapshot.capture(state)),
		"screen=main_menu;stack=main_menu;last=none;revision=0"
	)
	state = assert(ui.apply(state, "open", { screen = "new_game" }))
	expect_equal(
		assert(snapshot.capture(state)),
		"screen=new_game;stack=main_menu/new_game;last=open;revision=1"
	)
	state = assert(ui.apply(state, "open", { screen = "game" }))
	state = assert(ui.apply(state, "open", { screen = "shop" }))
	expect_equal(
		assert(snapshot.capture(state)),
		"screen=shop;stack=main_menu/new_game/game/shop;last=open;revision=3"
	)
	state = assert(ui.apply(state, "back"))
	expect_equal(
		assert(snapshot.capture(state)),
		"screen=game;stack=main_menu/new_game/game;last=back;revision=4"
	)
end)

test("ui scenario validates screen actions at each stage", function()
	local state = ui.new("main_menu")
	local menu = vangers.api.require("ui/screens/main_menu")
	local action = assert(screen.apply(menu, "new_game"))
	expect_equal(
		assert(snapshot.screen_result(action)),
		"main_menu.new_game()"
	)
	state = assert(ui.apply(state, "open", { screen = "new_game" }))
	state = assert(ui.apply(state, "open", { screen = "game" }))
	state = assert(ui.apply(state, "open", { screen = "shop" }))
	local shop = vangers.api.require("ui/screens/shop")
	action = assert(screen.apply(shop, "buy", { item = "RUBBOX", count = 2 }))
	expect_equal(
		assert(snapshot.screen_result(action)),
		"shop.buy(count=2,item=RUBBOX)"
	)
	local inventory = vangers.api.require("ui/screens/inventory")
	action = assert(screen.apply(inventory, "use", { item = "RUBBOX" }))
	expect_equal(
		assert(snapshot.screen_result(action)),
		"inventory.use(count=1,item=RUBBOX)"
	)
end)

test("ui scenario rejects invalid screen transitions and actions", function()
	local state = ui.new("main_menu")
	local next_state, error_message = ui.apply(state, "open", { screen = "shop" })
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
	local dialog = vangers.api.require("ui/screens/dialog")
	local result, action_error = screen.apply(dialog, "answer", { index = "x" })
	expect_nil(result)
	expect_true(type(action_error) == "string")
end)
