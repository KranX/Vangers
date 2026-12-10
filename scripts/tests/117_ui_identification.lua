-- Identification screen: the native iscreen draws the title/name/color/
-- password rows and handles the input/connect events; the layout maps the
-- original CFG rows (110 + 40*n) to named actions and forwards clicks.
vangers.require("data/toml")
vangers.require("ui/layout")
vangers.require("ui/screen")
local definition = vangers.require("ui/screens/identification")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "back", action = "back", y = 390 },
	{ id = "player_name", action = "edit_name", y = 150 },
	{ id = "color", action = "color", y = 230 },
	{ id = "password", action = "edit_password", y = 310 },
	{ id = "ok", action = "ok", y = 350 },
}

test("identification layout maps the original CFG rows", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/identification", allowed_actions()))
	expect_equal(model.name, "identification")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, #expected)
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "hitbox")
		expect_equal(widget.action, entry.action)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.h, 32)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
	end
end)

test("identification hit boxes cover the native rows", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/identification", allowed_actions()))
	expect_equal(vangers.ui.layout.hit_test(model, 400, 160).id, "player_name")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 240).id, "color")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 320).id, "password")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 360).id, "ok")
	expect_equal(vangers.ui.layout.hit_test(model, 400, 400).id, "back")
end)

test("identification validates every named action", function()
	for _, entry in ipairs(expected) do
		local fields, error_message =
			vangers.ui.screen.validate(definition, entry.action, {})
		expect_true(fields ~= nil, entry.action .. ": " .. tostring(error_message))
	end
	local fields = vangers.ui.screen.validate(definition, "unknown", {})
	expect_nil(fields)
	local focus = vangers.ui.layout.focus_order(
		assert(vangers.ui.layout.load("ui/layouts/identification", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
