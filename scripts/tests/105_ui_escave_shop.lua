-- Live escave shop chrome: ten source-first bitmap buttons with l0..l6
-- variants on the 800-offset shop page. Item/matrix/AVI contents remain ActInt.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
local definition = vangers.api.require("ui/screens/escave_shop_chrome")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "weapons", action = "weapons", x = 886 },
	{ id = "mechos", action = "mechos", x = 974 },
	{ id = "items", action = "items", x = 1087 },
	{ id = "leave", action = "leave", x = 860 },
	{ id = "prev", action = "prev", x = 934 },
	{ id = "menu", action = "menu", x = 1004 },
	{ id = "next", action = "next", x = 1066 },
	{ id = "cancel", action = "cancel", x = 911 },
	{ id = "auto", action = "auto", x = 1022 },
	{ id = "buy", action = "buy", x = 1132 },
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
		expect_equal(widget.x, entry.x)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
		expect_true(widget.file ~= nil and #widget.file > 0, entry.id .. " has art")
	end
end)

test("escave shop chrome variants follow the location buttons", function()
	local model = assert(vangers.ui.layout.load(
		"ui/layouts/escave_shop_chrome",
		allowed_actions()
	))
	local weapons = vangers.ui.layout.find(model, "weapons")
	expect_equal(#weapons.variants, 7)
	expect_equal(weapons.variants[2].location, 1)
	expect_equal(weapons.variants[2].x, 886)
	expect_equal(weapons.variants[2].y, 47)
	expect_equal(weapons.variants[2].w, 74)
	expect_equal(weapons.variants[2].h, 75)

	-- The mechos sign exists only in l0/l2/l5; the other locations have no
	-- object at all, so the renderer hides the widget when no variant matches.
	local mechos = vangers.ui.layout.find(model, "mechos")
	expect_equal(#mechos.variants, 3)
	expect_equal(mechos.variants[1].location, 0)
	expect_equal(mechos.variants[2].location, 2)
	expect_equal(mechos.variants[2].x, 975)
	expect_equal(mechos.variants[3].location, 5)
	expect_equal(mechos.variants[3].x, 974)

	local cancel = vangers.ui.layout.find(model, "cancel")
	expect_equal(cancel.variants[3].x, 911)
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
