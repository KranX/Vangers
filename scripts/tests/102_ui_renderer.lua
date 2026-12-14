-- Layout renderer bridge tests: model loading, text resolution, named-action
-- validation and navigation. Pixels/input stay in the C++ renderer.

vangers.api.require("ui/renderer")

local renderer = vangers.ui.renderer

local screens = {
	"main_menu",
	"load_menu",
	"options",
	"graphics",
	"controls",
	"controls_movement",
	"controls_utility",
	"controls_combat",
	"controls_camera",
	"controls_misc",
	"credits",
	"credits0",
	"credits1",
	"credits2",
	"credits3",
	"credits4",
	"credits5",
	"credits6",
	"credits7",
	"credits8",
	"intro",
	"settings",
	"escave",
	"shop",
	"inventory",
	"parameters",
	"dialog",
	"quests",
	"results",
	"results_chrome",
	"results_detail",
}

test("renderer models every layout with resolved text", function()
	for _, name in ipairs(screens) do
		local model, error_message = renderer.model(name)
		expect_true(model ~= nil, name .. ": " .. tostring(error_message))
		expect_equal(model.name, name)
		expect_true(#model.widgets >= 2, name .. " widget count")
		for _, widget in ipairs(model.widgets) do
			expect_true(type(widget.label) == "string", name .. "." .. widget.id .. " label")
			if (widget.kind == "label" or widget.kind == "button") and not widget.native_text then
				expect_true(#widget.label > 0, name .. "." .. widget.id .. " empty label")
			end
		end
	end
end)

test("renderer resolves text keys through ui/text", function()
	local model = assert(renderer.model("main_menu"))
	local labels = {}
	for _, widget in ipairs(model.widgets) do
		labels[widget.id] = widget.label
	end
	expect_equal(labels.new_game, "NEW GAME")
	expect_equal(labels.load_game, "LOAD GAME")
	expect_equal(labels.settings, "OPTIONS")
	expect_equal(labels.quit, "EXIT")
end)

test("renderer maps main-menu entries to legacy screens", function()
	local model = assert(renderer.start("main_menu"))
	expect_equal(model.name, "main_menu")

	local result = assert(renderer.activate("main_menu", "settings"))
	expect_equal(result.screen, "options")
	expect_equal(renderer.current(), "options")
	result = assert(renderer.activate("options", "graphics"))
	expect_equal(result.screen, "graphics")
	expect_equal(renderer.current(), "graphics")
	result = assert(renderer.activate("graphics", "toggle_tutorial"))
	expect_equal(result.screen, "graphics")
	result = assert(renderer.activate("graphics", "toggle_fps"))
	expect_equal(result.screen, "graphics")
	result = assert(renderer.activate("graphics", "back"))
	expect_equal(result.screen, "options")
	result = assert(renderer.activate("options", "sound"))
	expect_equal(result.screen, "sound")
	local sound = assert(renderer.model("sound"))
	expect_equal(sound.name, "sound")
	result = assert(renderer.activate("sound", "set_volume", {
		channel = "sound", value = 7,
	}))
	expect_equal(result.fields.value, 7)
	result = assert(renderer.activate("sound", "back"))
	expect_equal(result.screen, "options")
	result = assert(renderer.activate("options", "controls"))
	expect_equal(result.screen, "controls")
	local movement = assert(renderer.model("controls_movement"))
	local forward
	for _, widget in ipairs(movement.widgets) do
		if widget.id == "key_3_0" then
			forward = widget
		end
	end
	expect_true(forward ~= nil)
	expect_equal(forward.kind, "key")
	expect_equal(forward.control, 3)
	expect_equal(forward.control_slot, 0)
	expect_true(not forward.focusable)
	result = assert(renderer.activate("controls", "movement"))
	expect_equal(result.screen, "controls_movement")
	result = assert(renderer.activate("controls_movement", "more"))
	expect_equal(result.screen, "controls_utility")
	result = assert(renderer.activate("controls_utility", "back"))
	expect_equal(result.screen, "controls")
	result = assert(renderer.activate("controls", "back"))
	expect_equal(result.screen, "options")
	result = assert(renderer.activate("options", "back"))
	expect_equal(result.screen, "main_menu")

	result = assert(renderer.activate("main_menu", "open_load"))
	expect_equal(result.screen, "load_menu")
	result = assert(renderer.activate("load_menu", "back"))
	expect_equal(result.screen, "main_menu")
	result = assert(renderer.activate("main_menu", "multiplayer"))
	expect_equal(result.command, "legacy:Multiplayer screen")
	result = assert(renderer.activate("main_menu", "credits"))
	expect_equal(result.screen, "credits")
	local hub = assert(renderer.model("credits"))
	local logos = 0
	local credits_text = 0
	for _, widget in ipairs(hub.widgets) do
		if widget.kind == "image" then
			logos = logos + 1
			expect_true(#widget.file > 0)
		end
		if widget.kind == "text" then
			credits_text = credits_text + 1
		end
	end
	expect_equal(logos, 5)
	expect_equal(credits_text, 0)
	local page0 = assert(renderer.model("credits0"))
	for _, widget in ipairs(page0.widgets) do
		if widget.kind == "text" then
			expect_equal(widget.file, "resource/iscreen/text/credits1.txt")
		end
	end
	result = assert(renderer.activate("credits", "logo0"))
	expect_equal(result.screen, "credits0")
	result = assert(renderer.activate("credits0", "more"))
	expect_equal(result.screen, "credits4")
	result = assert(renderer.activate("credits4", "more"))
	expect_equal(result.screen, "credits3")
	result = assert(renderer.activate("credits3", "back"))
	expect_equal(result.screen, "credits4")
	result = assert(renderer.activate("credits4", "back"))
	expect_equal(result.screen, "credits0")
	result = assert(renderer.activate("credits0", "back"))
	expect_equal(result.screen, "credits")
	result = assert(renderer.activate("credits", "back"))
	expect_equal(result.screen, "main_menu")
	result = assert(renderer.activate("main_menu", "new_game"))
	expect_equal(result.screen, "intro")
	local intro = assert(renderer.model("intro"))
	local reader
	for _, widget in ipairs(intro.widgets) do
		if widget.kind == "text_reader" then
			reader = widget
		end
	end
	expect_true(reader ~= nil)
	expect_equal(#reader.files, 3)
	expect_equal(#reader.titles, 3)
	expect_equal(reader.page_lines, 15)
	result = assert(renderer.activate("intro", "next"))
	expect_equal(result.screen, "intro")
	result = assert(renderer.activate("intro", "play"))
	expect_equal(result.command, "new_game")
	result = assert(renderer.activate("intro", "back"))
	expect_equal(result.screen, "main_menu")
end)

test("renderer still models the future settings and load screens", function()
	assert(renderer.start("settings"))
	local result = assert(renderer.activate("settings", "set_volume", {
		channel = "music", value = 40,
	}))
	expect_equal(result.fields.channel, "music")
	expect_equal(result.fields.value, 40)

	assert(renderer.start("load_menu"))
	local next_result, error_message = renderer.activate("load_menu", "select", {
		slot = 0, has_save = false,
	})
	expect_nil(next_result)
	expect_true(type(error_message) == "string")

	result = assert(renderer.activate("load_menu", "select", {
		slot = 2, has_save = true,
	}))
	expect_equal(result.command, "load")
	expect_equal(result.fields.slot, 2)
end)

test("renderer switches the shared text catalog language", function()
	assert(renderer.start("main_menu"))
	expect_equal(renderer.language(), "en")
	local model = assert(renderer.model("main_menu"))
	local labels = {}
	for _, widget in ipairs(model.widgets) do
		labels[widget.id] = widget.label
	end
	expect_equal(labels.new_game, "NEW GAME")

	expect_equal(renderer.set_language("ru"), "ru")
	model = assert(renderer.model("main_menu"))
	labels = {}
	for _, widget in ipairs(model.widgets) do
		labels[widget.id] = widget.label
	end
	expect_equal(labels.new_game, "НОВАЯ ИГРА")
	expect_equal(labels.load_game, "ПРОДОЛЖИТЬ ИГРУ")
	expect_equal(labels.quit, "ВЫХОД")
	expect_equal(renderer.text("load.empty"), "Пустой слот")

	-- Unknown languages fall back to English instead of breaking the menu.
	expect_equal(renderer.set_language("xx"), "en")
	model = assert(renderer.model("main_menu"))
	labels = {}
	for _, widget in ipairs(model.widgets) do
		labels[widget.id] = widget.label
	end
	expect_equal(labels.new_game, "NEW GAME")
	expect_equal(renderer.text("load.empty"), "Empty slot")
end)

test("ui text catalogs keep matching keys", function()
	local catalog = vangers.api.require("ui/text")
	for key in pairs(catalog.catalogs.en) do
		expect_true(catalog.catalogs.ru[key] ~= nil, "missing Russian text: " .. key)
	end
	for key in pairs(catalog.catalogs.ru) do
		expect_true(catalog.catalogs.en[key] ~= nil, "missing English text: " .. key)
	end
end)

test("renderer returns session commands for menu actions", function()
	assert(renderer.start("main_menu"))
	local result = assert(renderer.activate("main_menu", "new_game"))
	expect_equal(result.screen, "intro")
	result = assert(renderer.activate("intro", "play"))
	expect_equal(result.command, "new_game")
	result = assert(renderer.activate("intro", "back"))
	expect_equal(result.screen, "main_menu")
	result = assert(renderer.activate("main_menu", "quit"))
	expect_equal(result.command, "quit")
end)

test("renderer rejects unknown and invalid actions", function()
	assert(renderer.start("main_menu"))
	local result, error_message = renderer.activate("main_menu", "missing")
	expect_nil(result)
	expect_true(error_message:find("unknown screen action") ~= nil, error_message)

	result, error_message = renderer.activate("settings", "back")
	expect_nil(result)
	expect_true(error_message:find("not active") ~= nil, error_message)
end)

test("renderer focus order follows the validated layout", function()
	assert(renderer.start("main_menu"))
	expect_equal(renderer.next_focus("main_menu", "new_game", 1), "load_game")
	expect_equal(renderer.next_focus("main_menu", "new_game", -1), "quit")
	local hit = assert(renderer.hit_test("main_menu", 100, 100))
	expect_equal(hit.id, "load_game")
end)
