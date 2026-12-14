-- Join-server page: the native offset-0 iscreen draws the title and options;
-- the layout maps Back (language-specific position) and the LAN/Internet rows
-- to named actions.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
local definition = vangers.api.require("ui/screens/server")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

test("server layout maps the join-server rows", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/server", allowed_actions()))
	expect_equal(model.name, "server")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, 4)

	local title = model.widgets[1]
	expect_equal(title.id, "title")
	expect_equal(title.kind, "label")
	expect_equal(title.text, "server.title")
	expect_equal(title.native_object, "TitleStr")

	local back = model.widgets[2]
	expect_equal(back.id, "back")
	expect_equal(back.kind, "hitbox")
	expect_equal(back.action, "back")
	expect_equal(back.x, 20)
	expect_equal(back.y, 20)
	expect_equal(back.x_ru, 330)
	expect_equal(back.y_ru, 393)
	expect_equal(back.text, "server.back")
	expect_equal(back.native_object, "Back Option")
	expect_true(back.focusable == false, "back is not focusable")

	local lan = model.widgets[3]
	expect_equal(lan.id, "lan")
	expect_equal(lan.action, "lan")
	expect_equal(lan.x, 0)
	expect_equal(lan.w, 800)
	expect_equal(lan.y, 170)
	expect_equal(lan.text, "server.lan")
	expect_equal(lan.native_object, "LAN Option")

	local inet = model.widgets[4]
	expect_equal(inet.id, "inet")
	expect_equal(inet.action, "inet")
	expect_equal(inet.x, 0)
	expect_equal(inet.w, 800)
	expect_equal(inet.y, 250)
	expect_equal(inet.text, "server.inet")
	expect_equal(inet.native_object, "Inet Option")
end)

test("server hit boxes cover the native rows", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/server", allowed_actions()))
	expect_equal(vangers.ui.layout.hit_test(model, 40, 30).id, "back")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 180).id, "lan")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 260).id, "inet")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 60).id, "title")
end)

test("server validates every named action", function()
	for _, action in ipairs({ "back", "lan", "inet" }) do
		local fields, error_message = vangers.ui.screen.validate(definition, action, {})
		expect_true(fields ~= nil, action .. ": " .. tostring(error_message))
	end
	local fields = vangers.ui.screen.validate(definition, "unknown", {})
	expect_nil(fields)
	local focus = vangers.ui.layout.focus_order(
		assert(vangers.ui.layout.load("ui/layouts/server", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
