-- Identification screen: the native iscreen draws the title/name/color/
-- password rows and handles the input/connect events; the layout maps the
-- original CFG rows (110 + 40*n) to named actions and forwards clicks.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
local definition = vangers.api.require("ui/screens/identification")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "title", kind = "label", y = 30, native = "TitleStr" },
	{ id = "name_label", kind = "label", y = 110, native = "NameStr" },
	{
		id = "player_name",
		kind = "hitbox",
		action = "edit_name",
		y = 150,
		native = "PlayerStr",
		native_text = true,
	},
	{ id = "color_label", kind = "label", y = 190, native = "ColorStr" },
	{
		id = "color",
		kind = "hitbox",
		action = "color",
		y = 230,
		native = "ColorTrig",
		native_text = true,
	},
	{ id = "password_label", kind = "label", y = 270, native = "PassStr" },
	{
		id = "password",
		kind = "hitbox",
		action = "edit_password",
		y = 310,
		native = "PassInStr",
		native_text = true,
	},
	{ id = "ok", kind = "hitbox", action = "ok", y = 350, native = "Ok Option" },
	{ id = "back", kind = "hitbox", action = "back", y = 390, native = "Back Option" },
	{ id = "cancel", kind = "label", y = 430, native = "CancelHint" },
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
		expect_equal(widget.kind, entry.kind)
		expect_equal(widget.action, entry.action)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.h, 32)
		expect_equal(widget.native_object, entry.native)
		expect_equal(widget.native_text or false, entry.native_text or false)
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
		if entry.action ~= nil then
			local fields, error_message =
				vangers.ui.screen.validate(definition, entry.action, {})
			expect_true(fields ~= nil, entry.action .. ": " .. tostring(error_message))
		end
	end
	local fields = vangers.ui.screen.validate(definition, "unknown", {})
	expect_nil(fields)
	local focus = vangers.ui.layout.focus_order(
		assert(vangers.ui.layout.load("ui/layouts/identification", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
