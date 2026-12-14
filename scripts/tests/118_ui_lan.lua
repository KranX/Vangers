-- Multiplayer entry page: the native 800-offset iscreen draws the title and
-- options; the layout maps the original rows (150/230/310/430) to named
-- actions. Hit boxes keep the absolute canvas coordinates, exactly like the
-- renderer does for the escave shop page.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
local definition = vangers.api.require("ui/screens/lan")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "title", kind = "label", y = 20, text = "lan.title", native = "TitleStr" },
	{
		id = "join",
		kind = "hitbox",
		action = "join",
		y = 150,
		text = "lan.join",
		native = "Join Option",
	},
	{
		id = "create",
		kind = "hitbox",
		action = "create",
		y = 230,
		text = "lan.create",
		native = "Create Option",
	},
	{
		id = "port",
		kind = "hitbox",
		action = "port",
		y = 310,
		text = "lan.port",
		native = "Port Option",
	},
	{
		id = "back",
		kind = "hitbox",
		action = "back",
		y = 430,
		text = "lan.back",
		native = "Main Menu Option",
	},
}

test("lan layout maps the original multiplayer rows", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/lan", allowed_actions()))
	expect_equal(model.name, "lan")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, #expected)
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, entry.kind)
		expect_equal(widget.action, entry.action)
		expect_equal(widget.x, 800)
		expect_equal(widget.w, 800)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.h, 32)
		expect_equal(widget.text, entry.text)
		expect_equal(widget.native_object, entry.native)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
	end
end)

test("lan hit boxes cover the native page offset", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/lan", allowed_actions()))
	expect_equal(vangers.ui.layout.hit_test(model, 850, 160).id, "join")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 240).id, "create")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 320).id, "port")
	expect_equal(vangers.ui.layout.hit_test(model, 850, 440).id, "back")
	-- The page is the 800-offset iscreen, so local screen x alone must not hit.
	expect_nil(vangers.ui.layout.hit_test(model, 400, 160))
end)

test("lan validates every named action", function()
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
		assert(vangers.ui.layout.load("ui/layouts/lan", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
