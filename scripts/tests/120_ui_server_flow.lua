-- Server setup flow ("server_flow"): search/create/config/info/chat pages.
-- The native iscreen keeps running the original list/input/trigger/back/network
-- events. Dynamic pages map their source rows as hit boxes; the static
-- searching/failed/config-failed pages carry their text and bind to the native
-- object state in `native_object`.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")

local screens = {
	server_create = "server_create",
	server_search = "server_search",
	server_isearch = "server_isearch",
	server_searching = "server_searching",
	server_player = "server_player",
	server_failed = "server_failed",
	server_register = "server_register",
	server_config_failed = "server_config_failed",
	server_info = "server_info",
	server_chat = "server_chat",
	server_select_game = "server_select_game",
	server_hall_of_fame = "server_hall_of_fame",
	server_game_params = "server_game_params",
	server_game_params1 = "server_game_params1",
	server_game_params2 = "server_game_params2",
	server_game_params3 = "server_game_params3",
	server_game_params4 = "server_game_params4",
	server_host = "server_host",
	server_port = "server_port",
}

local definitions = {}
for id, module in pairs(screens) do
	definitions[id] = vangers.api.require("ui/screens/" .. module)
end

local function allowed_actions(id)
	local set = {}
	for action in pairs(definitions[id].actions) do
		set[action] = true
	end
	return set
end

local function load(id)
	return assert(
		vangers.ui.layout.load("ui/layouts/" .. id, allowed_actions(id)),
		id .. " layout must load"
	)
end

local function check_widget(widget, expected)
	expect_equal(widget.id, expected.id)
	expect_equal(widget.kind, "hitbox")
	expect_equal(widget.action, expected.action or expected.id)
	expect_equal(widget.x, expected.x or 0)
	expect_equal(widget.y, expected.y)
	expect_equal(widget.w, expected.w or 800)
	expect_equal(widget.h, expected.h or 32)
	expect_true(widget.focusable == false, widget.id .. " is not focusable")
end

local function check_actions(id, actions)
	for _, action in ipairs(actions) do
		local fields, error_message = vangers.ui.screen.validate(
			definitions[id], action, {}
		)
		expect_true(fields ~= nil, action .. ": " .. tostring(error_message))
	end
	local fields = vangers.ui.screen.validate(definitions[id], "unknown", {})
	expect_nil(fields)
end

local function check_focus(id)
	expect_equal(#vangers.ui.layout.focus_order(load(id)), 0)
end

test("server_create maps the title and Back option", function()
	local model = load("server_create")
	expect_equal(model.name, "server_create")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 2)
	local title = model.widgets[1]
	expect_equal(title.id, "title")
	expect_equal(title.kind, "label")
	expect_equal(title.text, "create_failed.title")
	expect_equal(title.native_object, "TitleStr")
	check_widget(model.widgets[2], { id = "back", x = 20, y = 20, w = 300 })
	expect_equal(model.widgets[2].text, "server.back")
	expect_equal(model.widgets[2].native_object, "Back Option")
	expect_equal(vangers.ui.layout.hit_test(model, 40, 30).id, "back")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 30).id, "title")
	check_actions("server_create", { "back" })
	check_focus("server_create")
end)

test("server_search maps the LAN list and controls", function()
	local model = load("server_search")
	expect_equal(model.name, "server_search")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 10)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "server_search.title")

	local back = model.widgets[2]
	check_widget(back, { id = "back", x = 840, y = 20, w = 250 })
	expect_equal(back.x_ru, 1120)
	expect_equal(back.y_ru, 450)

	for index = 0, 4 do
		check_widget(model.widgets[3 + index], {
			id = "list" .. index,
			x = 800,
			y = 100 + 50 * index,
			w = 800,
		})
		expect_equal(model.widgets[3 + index].native_center, true)
	end
	check_widget(model.widgets[8], { id = "update", x = 800, y = 400, w = 800 })
	check_widget(model.widgets[9], { id = "up", x = 830, y = 400, w = 200 })
	check_widget(model.widgets[10], { id = "down", x = 1460, y = 400, w = 140 })

	expect_equal(vangers.ui.layout.hit_test(model, 850, 30).id, "back")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 110).id, "list0")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 310).id, "list4")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 410).id, "up")
	expect_equal(vangers.ui.layout.hit_test(model, 1100, 410).id, "update")
	expect_equal(vangers.ui.layout.hit_test(model, 1500, 410).id, "down")
	-- The page is the 800-offset iscreen, so local screen x alone must not hit.
	expect_nil(vangers.ui.layout.hit_test(model, 40, 30))

	check_actions("server_search", {
		"back",
		"list0",
		"list1",
		"list2",
		"list3",
		"list4",
		"up",
		"update",
		"down",
	})
	check_focus("server_search")
end)

test("server_isearch maps the Internet list and controls", function()
	local model = load("server_isearch")
	expect_equal(model.name, "server_isearch")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 10)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "server_isearch.title")
	check_widget(model.widgets[2], { id = "back", x = 1144, y = 451, w = 200 })
	for index = 0, 4 do
		check_widget(model.widgets[3 + index], {
			id = "list" .. index,
			x = 800,
			y = 100 + 50 * index,
			w = 800,
		})
		expect_equal(model.widgets[3 + index].native_center, true)
	end
	check_widget(model.widgets[8], { id = "update", x = 800, y = 400, w = 800 })
	check_widget(model.widgets[9], { id = "up", x = 830, y = 400, w = 200 })
	check_widget(model.widgets[10], { id = "down", x = 1460, y = 400, w = 140 })
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 460).id, "back")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 210).id, "list2")
	expect_equal(vangers.ui.layout.hit_test(model, 1100, 410).id, "update")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 410).id, "up")
	expect_equal(vangers.ui.layout.hit_test(model, 1500, 410).id, "down")
	check_actions("server_isearch", {
		"back",
		"list0",
		"list1",
		"list2",
		"list3",
		"list4",
		"up",
		"update",
		"down",
	})
	check_focus("server_isearch")
end)

test("server_searching maps the three source strings", function()
	local model = load("server_searching")
	expect_equal(model.name, "server_searching")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 3)
	local expected = {
		{ id = "search", native = "SearchStr", y = 200, text = "searching.title" },
		{ id = "wait", native = "WaitStr", y = 250, text = "searching.wait" },
		{ id = "cancel", native = "CancelHint", y = 300, text = "searching.cancel" },
	}
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "label")
		expect_equal(widget.native_object, entry.native)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.text, entry.text)
		expect_equal(widget.x, 0)
		expect_equal(widget.w, 800)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
	end
	expect_equal(vangers.ui.layout.hit_test(model, 400, 210).id, "search")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 300).id, "cancel")
	check_actions("server_searching", {})
	check_focus("server_searching")
end)

test("server_player maps the player settings rows", function()
	local model = load("server_player")
	expect_equal(model.name, "server_player")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 6)
	local expected = {
		{ id = "title", kind = "label", y = 60, native = "TitleStr" },
		{ id = "name_label", kind = "label", y = 110, native = "NameStr" },
		{
			id = "player_name",
			kind = "hitbox",
			y = 150,
			action = "edit_name",
			native = "PlayerStr",
			native_text = true,
		},
		{ id = "color_label", kind = "label", y = 190, native = "ColorStr" },
		{ id = "color", kind = "hitbox", y = 230, action = "color", native = "ColorTrig", native_text = true },
		{ id = "back", kind = "hitbox", y = 400, action = "back", native = "Back Option" },
	}
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, entry.kind)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.native_object, entry.native)
		expect_equal(widget.native_text or false, entry.native_text or false)
	end
	expect_equal(vangers.ui.layout.hit_test(model, 400, 160).id, "player_name")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 240).id, "color")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 410).id, "back")
	check_actions("server_player", { "back", "edit_name", "color" })
	check_focus("server_player")
end)

test("server_player2 keeps the small font for the player block", function()
	local model = assert(
		vangers.ui.layout.load("ui/layouts/server_player2", allowed_actions("server_player"))
	)
	expect_equal(model.name, "server_player2")
	expect_equal(#model.widgets, 6)
	local player = model.widgets[3]
	expect_equal(player.id, "player_name")
	expect_equal(player.font, 3)
	expect_equal(player.space, 2)
	expect_equal(player.native_object, "PlayerStr")
	expect_equal(player.native_text, true)
	expect_equal(model.widgets[6].id, "back")
	expect_equal(model.widgets[6].font, 0)
	expect_equal(model.widgets[6].space or 5, 5)
end)

test("server_failed maps the OK row and message", function()
	local model = load("server_failed")
	expect_equal(#model.widgets, 2)
	local message = model.widgets[1]
	expect_equal(message.id, "message")
	expect_equal(message.kind, "label")
	expect_equal(message.native_object, "ConnectStr")
	expect_equal(message.y, 200)
	expect_equal(message.text, "failed.connect")
	check_widget(model.widgets[2], { id = "back", y = 260 })
	expect_equal(model.widgets[2].text, "failed.ok")
	expect_equal(model.widgets[2].native_object, "Back Option")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 270).id, "back")
	check_actions("server_failed", { "back" })
	check_focus("server_failed")
end)

test("server_register maps the host configuration rows", function()
	local model = load("server_register")
	expect_equal(model.name, "server_register")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 7)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "register.title")
	expect_equal(model.widgets[2].id, "name_label")
	expect_equal(model.widgets[2].y, 70)
	check_widget(model.widgets[3], { id = "server_name", x = 800, y = 118, action = "edit_name" })
	expect_equal(model.widgets[4].id, "game_label")
	expect_equal(model.widgets[4].y, 166)
	check_widget(model.widgets[5], { id = "game", x = 800, y = 214 })
	check_widget(model.widgets[6], { id = "ok", x = 800, y = 310 })
	check_widget(model.widgets[7], { id = "back", x = 800, y = 358 })
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 130).id, "server_name")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 230).id, "game")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 320).id, "ok")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 370).id, "back")
	expect_nil(vangers.ui.layout.hit_test(model, 400, 130))
	check_actions("server_register", { "back", "edit_name", "game", "ok" })
	check_focus("server_register")
end)

test("server_config_failed maps the message rows and Back", function()
	local model = load("server_config_failed")
	expect_equal(#model.widgets, 4)
	local expected = {
		{ id = "line0", native = "Str0", y = 130, text = "config_failed.line0" },
		{ id = "line1", native = "Str1", y = 180, text = "config_failed.line1" },
		{ id = "line2", native = "Str2", y = 230, text = "config_failed.line2" },
	}
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "label")
		expect_equal(widget.native_object, entry.native)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.text, entry.text)
	end
	check_widget(model.widgets[4], { id = "back", y = 380 })
	expect_equal(model.widgets[4].text, "failed.ok")
	expect_equal(model.widgets[4].native_object, "Back Option")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 390).id, "back")
	check_actions("server_config_failed", { "back" })
	check_focus("server_config_failed")
end)

test("server_info maps the server info rows", function()
	local model = load("server_info")
	expect_equal(model.name, "server_info")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 11)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "server_info.title")
	expect_equal(model.widgets[2].id, "name_label")
	expect_equal(model.widgets[3].id, "server_name")
	expect_equal(model.widgets[3].native_text, true)
	expect_equal(model.widgets[4].id, "game_label")
	check_widget(model.widgets[5], { id = "game_name", x = 800, y = 214, action = "game" })
	check_widget(model.widgets[6], { id = "hall_of_fame", x = 800, y = 310 })
	check_widget(model.widgets[7], { id = "player", x = 1060, y = 358, w = 280 })
	check_widget(model.widgets[8], { id = "chat", x = 910, y = 358, w = 220 })
	check_widget(model.widgets[9], { id = "start_game", x = 1416, y = 358, w = 180 })
	check_widget(model.widgets[10], { id = "game_info", x = 800, y = 406 })
	check_widget(model.widgets[11], { id = "back", x = 800, y = 454 })
	expect_equal(vangers.ui.layout.hit_test(model, 950, 370).id, "chat")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 370).id, "player")
	expect_equal(vangers.ui.layout.hit_test(model, 1500, 370).id, "start_game")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 420).id, "game_info")
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 460).id, "back")
	check_actions("server_info", {
		"back",
		"game",
		"hall_of_fame",
		"chat",
		"start_game",
		"player",
		"game_info",
	})
	check_focus("server_info")
end)

test("server_chat maps the chat options", function()
	local model = load("server_chat")
	expect_equal(model.name, "server_chat")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 3)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "server_chat.title")
	check_widget(model.widgets[2], { id = "server_info", x = 104, y = 556, w = 300, action = "back" })
	check_widget(model.widgets[3], { id = "start_game", x = 504, y = 553, w = 250 })
	expect_equal(vangers.ui.layout.hit_test(model, 120, 560).id, "server_info")
	expect_equal(vangers.ui.layout.hit_test(model, 600, 560).id, "start_game")
	check_actions("server_chat", { "back", "start_game" })
	check_focus("server_chat")
end)

test("server_select_game maps the game rows and Back", function()
	local model = load("server_select_game")
	expect_equal(model.name, "server_select_game")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 5)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "select_game.title")
	local back = model.widgets[2]
	check_widget(back, { id = "back", x = 20, y = 20, w = 300 })
	expect_equal(back.x_ru, 330)
	expect_equal(back.y_ru, 411)
	check_widget(model.widgets[3], { id = "van_war", y = 170 })
	check_widget(model.widgets[4], { id = "mechosoma", y = 220 })
	check_widget(model.widgets[5], { id = "passembloss", y = 270 })
	expect_equal(model.widgets[3].native_center, true)
	expect_equal(vangers.ui.layout.hit_test(model, 400, 180).id, "van_war")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 230).id, "mechosoma")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 280).id, "passembloss")
	check_actions("server_select_game", { "back", "van_war", "mechosoma", "passembloss" })
	check_focus("server_select_game")
end)

test("server_hall_of_fame maps the game rows and Back", function()
	local model = load("server_hall_of_fame")
	expect_equal(model.name, "server_hall_of_fame")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 32)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "hall_of_fame.title")
	expect_equal(model.widgets[2].id, "rating0")
	expect_equal(model.widgets[3].id, "name0")
	expect_equal(model.widgets[4].id, "place0")
	expect_equal(model.widgets[4].native_text, true)
	expect_equal(model.widgets[4].native_center, true)
	check_widget(model.widgets[32], { id = "back", x = 1261, y = 539, w = 160 })
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 280).id, "name5")
	expect_equal(vangers.ui.layout.hit_test(model, 1300, 550).id, "back")
	expect_nil(vangers.ui.layout.hit_test(model, 400, 280))
	check_actions("server_hall_of_fame", { "back", "van_war", "mechosoma", "passembloss" })
	check_focus("server_hall_of_fame")
end)

test("server_game_params maps the shared parameter rows", function()
	local model = load("server_game_params")
	expect_equal(model.name, "server_game_params")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 22)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].x, 800)
	expect_equal(model.widgets[1].y, 20)
	expect_equal(model.widgets[1].w, 800)
	check_widget(model.widgets[4], {
		id = "beebos_value",
		x = 1191,
		y = 80,
		w = 140,
		action = "beebos",
	})
	expect_equal(model.widgets[4].native_object, "BeebosNumberStr")
	check_widget(model.widgets[6], {
		id = "artefacts_value",
		x = 1280,
		y = 120,
		w = 140,
		action = "artefacts",
	})
	expect_equal(model.widgets[6].native_center, true)
	check_widget(model.widgets[13], {
		id = "team_value",
		x = 1245,
		y = 240,
		w = 120,
		action = "team",
	})
	expect_equal(model.widgets[13].native_center, true)
	check_widget(model.widgets[21], { id = "ok", x = 1049, y = 410, w = 200 })
	check_widget(model.widgets[22], { id = "cancel", x = 1167, y = 410, w = 200 })
	expect_equal(vangers.ui.layout.hit_test(model, 1200, 90).id, "beebos_value")
	expect_equal(vangers.ui.layout.hit_test(model, 1300, 130).id, "artefacts_value")
	expect_equal(vangers.ui.layout.hit_test(model, 1260, 250).id, "team_value")
	expect_equal(vangers.ui.layout.hit_test(model, 1100, 420).id, "ok")
	expect_equal(vangers.ui.layout.hit_test(model, 1300, 420).id, "cancel")
	expect_nil(vangers.ui.layout.hit_test(model, 400, 210))
	check_actions("server_game_params", {
		"ok",
		"cancel",
		"beebos",
		"artefacts",
		"time",
		"nascency",
		"team",
		"access",
		"max_kills",
		"max_time",
		"world",
		"item1",
		"item2",
		"item_count1",
		"item_count2",
		"one_time",
		"checks",
		"escave",
		"mechos",
	})
	check_focus("server_game_params")
end)

test("server_game_params variants keep their own rows", function()
	local variant1 = load("server_game_params1")
	expect_equal(variant1.name, "server_game_params1")
	check_widget(variant1.widgets[11], {
		id = "world_value",
		x = 1205,
		y = 200,
		w = 160,
		action = "world",
	})
	expect_equal(variant1.widgets[11].native_object, "WorldTrig")
	local variant2 = load("server_game_params2")
	expect_equal(variant2.name, "server_game_params2")
	check_widget(variant2.widgets[11], {
		id = "checkpoints_value",
		x = 1370,
		y = 240,
		w = 120,
		action = "checks",
	})
	expect_equal(variant2.widgets[10].id, "checkpoints_label")
	local variant3 = load("server_game_params3")
	expect_equal(variant3.name, "server_game_params3")
	expect_equal(#variant3.widgets, 11)
	local variant4 = load("server_game_params4")
	expect_equal(variant4.name, "server_game_params4")
	check_widget(variant4.widgets[11], {
		id = "mechos_value",
		x = 1230,
		y = 200,
		w = 200,
		action = "mechos",
	})
	expect_equal(variant4.widgets[11].native_object, "MechosTrig")
end)

test("server_host maps the host setup rows", function()
	local model = load("server_host")
	expect_equal(model.name, "server_host")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 13)
	expect_equal(model.widgets[1].id, "title")
	expect_equal(model.widgets[1].kind, "label")
	expect_equal(model.widgets[1].text, "server_host.title")
	expect_equal(model.widgets[2].id, "host_name_label")
	check_widget(model.widgets[3], { id = "host_name", y = 150, action = "edit_host" })
	expect_equal(model.widgets[3].native_text, true)
	expect_equal(model.widgets[4].id, "ip_label")
	expect_equal(model.widgets[5].id, "ip_value")
	expect_equal(model.widgets[5].native_text, true)
	expect_equal(model.widgets[6].id, "proxy_label")
	check_widget(model.widgets[7], { id = "proxy", x = 470, y = 250, w = 120 })
	expect_equal(model.widgets[7].x_ru, 490)
	expect_equal(model.widgets[8].id, "proxy_server_label")
	check_widget(model.widgets[9], { id = "proxy_server", x = 300, y = 300, w = 220 })
	expect_equal(model.widgets[9].native_terrain, true)
	expect_equal(model.widgets[10].id, "proxy_port_label")
	check_widget(model.widgets[11], { id = "proxy_port", x = 300, y = 350, w = 150 })
	expect_equal(model.widgets[11].native_terrain, true)
	check_widget(model.widgets[12], { id = "ok", x = 294, y = 400, w = 100 })
	check_widget(model.widgets[13], { id = "back", x = 400, y = 400, w = 160 })
	expect_equal(vangers.ui.layout.hit_test(model, 400, 160).id, "host_name")
	expect_equal(vangers.ui.layout.hit_test(model, 500, 260).id, "proxy")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 310).id, "proxy_server")
	expect_equal(vangers.ui.layout.hit_test(model, 350, 360).id, "proxy_port")
	expect_equal(vangers.ui.layout.hit_test(model, 320, 410).id, "ok")
	expect_equal(vangers.ui.layout.hit_test(model, 450, 410).id, "back")
	check_actions("server_host", {
		"back",
		"edit_host",
		"proxy",
		"proxy_server",
		"proxy_port",
		"ok",
	})
	check_focus("server_host")
end)

test("server_port maps the port setup rows", function()
	local model = load("server_port")
	expect_equal(model.name, "server_port")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 7)
	local expected = {
		{ id = "title", kind = "label", native = "TitleStr", x = 200, y = 188 },
		{ id = "port_text", kind = "label", native = "PortStr", x = 502, y = 188, native_text = true },
		{
			id = "default_text",
			kind = "label",
			native = "Default Option",
			x = 210,
			y = 290,
		},
		{ id = "back_text", kind = "label", native = "Back Option", x = 460, y = 290 },
	}
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, entry.kind)
		expect_equal(widget.native_object, entry.native)
		expect_equal(widget.x, entry.x)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.native_text or false, entry.native_text or false)
	end
	check_widget(model.widgets[5], { id = "port", y = 189, action = "edit_port" })
	check_widget(model.widgets[6], { id = "default", x = 40, y = 290, w = 260 })
	check_widget(model.widgets[7], { id = "back", x = 380, y = 290, w = 340 })
	expect_equal(vangers.ui.layout.hit_test(model, 400, 200).id, "port")
	expect_equal(vangers.ui.layout.hit_test(model, 150, 300).id, "default")
	expect_equal(vangers.ui.layout.hit_test(model, 500, 300).id, "back")
	check_actions("server_port", { "back", "edit_port", "default" })
	check_focus("server_port")
end)
