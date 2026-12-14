-- Live escave chrome: six source-first bitmap buttons with l0..l6 variants and
-- named actions. The native iscreen object still runs the button events.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
local definition = vangers.api.require("ui/screens/escave_chrome")

local function allowed_actions()
	local set = {}
	for action in pairs(definition.actions) do
		set[action] = true
	end
	return set
end

local expected = {
	{ id = "save", action = "save" },
	{ id = "leave", action = "leave" },
	{ id = "next_phrase", action = "next_phrase" },
	{ id = "quests", action = "quests" },
	{ id = "shop", action = "shop" },
	{ id = "ask", action = "ask" },
}

test("escave chrome layout maps every location button", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/escave_chrome", allowed_actions()))
	expect_equal(model.name, "escave_chrome")
	expect_equal(model.width, 800)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, #expected)
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "image")
		expect_equal(widget.action, entry.action)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
		expect_true(widget.file ~= nil and #widget.file > 0, entry.id .. " has art")
		expect_equal(#widget.variants, 7)
	end
end)

test("escave chrome variants keep the location-specific geometry", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/escave_chrome", allowed_actions()))
	local save = vangers.ui.layout.find(model, "save")
	expect_equal(save.variants[1].location, 0)
	expect_equal(save.variants[2].location, 1)
	expect_equal(save.variants[2].x, 37)
	expect_equal(save.variants[2].y, 383)
	expect_equal(save.variants[2].w, 58)
	expect_equal(save.variants[2].h, 57)
	expect_equal(save.variants[2].file, "resource/iscreen/ldata/l1/buttons/bt00.bmp")
	expect_equal(save.variants[7].location, 6)
	expect_equal(save.variants[7].x, 161)
	expect_equal(save.variants[7].y, 439)
end)

test("escave chrome hit boxes keep the original button geometry", function()
	local model = assert(vangers.ui.layout.load("ui/layouts/escave_chrome", allowed_actions()))
	local shop = vangers.ui.layout.find(model, "shop")
	expect_equal(shop.x, 688)
	expect_equal(shop.y, 400)
	expect_equal(shop.w, 86)
	expect_equal(shop.h, 73)
	local leave = vangers.ui.layout.find(model, "leave")
	expect_equal(leave.x, 24)
	expect_equal(leave.y, 25)
	expect_equal(leave.w, 61)
	expect_equal(leave.h, 91)
	expect_equal(vangers.ui.layout.hit_test(model, 700, 420).id, "shop")
	expect_equal(vangers.ui.layout.hit_test(model, 40, 60).id, "leave")
end)

test("escave chrome validates every named action", function()
	for _, entry in ipairs(expected) do
		local fields, error_message =
			vangers.ui.screen.validate(definition, entry.action, {})
		expect_true(fields ~= nil, entry.action .. ": " .. tostring(error_message))
	end
	local fields = vangers.ui.screen.validate(definition, "unknown", {})
	expect_nil(fields)
	local focus = vangers.ui.layout.focus_order(
		assert(vangers.ui.layout.load("ui/layouts/escave_chrome", allowed_actions()))
	)
	expect_equal(#focus, 0)
end)
