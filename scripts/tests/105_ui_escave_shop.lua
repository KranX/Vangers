-- Live escave shop chrome: ten absolute-canvas bitmap buttons on the
-- 800-offset shop page. Item/matrix/AVI contents remain ActInt.
vangers.require("data/toml")
vangers.require("ui/layout")
vangers.require("ui/screen")
local definition = vangers.require("ui/screens/escave_shop_chrome")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "weapons", action = "weapons", object = "Button06", x = 886 },
	{ id = "mechos", action = "mechos", object = "Button07", x = 974 },
	{ id = "items", action = "items", object = "Button08", x = 1087 },
	{ id = "leave", action = "leave", object = "Button09", x = 860 },
	{ id = "prev", action = "prev", object = "Button10", x = 934 },
	{ id = "menu", action = "menu", object = "Button11", x = 1004 },
	{ id = "next", action = "next", object = "Button12", x = 1066 },
	{ id = "cancel", action = "cancel", object = "Button13", x = 911 },
	{ id = "auto", action = "auto", object = "Button14", x = 1022 },
	{ id = "buy", action = "buy", object = "Button15", x = 1132 },
}

test("escave shop chrome maps every shop button", function()
	local model = assert(vangers.ui.layout.load(
		"ui/layouts/escave_shop_chrome",
		allowed_actions()
	))
	expect_equal(model.name, "escave_shop_chrome")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, #expected)
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "image")
		expect_equal(widget.action, entry.action)
		expect_equal(widget.legacy_object, entry.object)
		expect_equal(widget.x, entry.x)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
		expect_true(widget.file ~= nil and #widget.file > 0, entry.id .. " has art")
	end
end)

test("escave shop chrome hit boxes use the absolute 800-offset canvas", function()
	local model = assert(vangers.ui.layout.load(
		"ui/layouts/escave_shop_chrome",
		allowed_actions()
	))
	expect_equal(vangers.ui.layout.hit_test(model, 930, 520).id, "cancel")
	expect_equal(vangers.ui.layout.hit_test(model, 1040, 520).id, "auto")
	expect_equal(vangers.ui.layout.hit_test(model, 1150, 520).id, "buy")
	expect_equal(vangers.ui.layout.hit_test(model, 900, 60).id, "weapons")
end)

test("escave shop chrome validates every named action", function()
	for _, entry in ipairs(expected) do
		local fields, error_message =
			vangers.ui.screen.validate(definition, entry.action, {})
		expect_true(fields ~= nil, entry.action .. ": " .. tostring(error_message))
	end
	local fields = vangers.ui.screen.validate(definition, "unknown", {})
	expect_nil(fields)
	local focus = vangers.ui.layout.focus_order(
		assert(vangers.ui.layout.load("ui/layouts/escave_shop_chrome", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
