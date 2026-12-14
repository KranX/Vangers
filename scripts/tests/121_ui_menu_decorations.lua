-- Menu decorations: the eleven global Bug* objects are a shared panel merged
-- into every menu page as image widgets. The layout owns their geometry and
-- click animation; the native copies are no longer drawn on menu pages.
vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")

local model = assert(vangers.ui.layout.load("ui/layouts/menu_decorations", {}))

local expected = {
	{ id = "Bug00", x = 40, y = 402, w = 71, h = 57, obj_x = 55 },
	{ id = "Bug01", x = 0, y = 474, w = 63, h = 57, obj_x = 7 },
	{ id = "Bug02", x = 79, y = 496, w = 65, h = 52, obj_x = 94 },
	{ id = "Bug03", x = 318, y = 541, w = 67, h = 48, obj_x = 333 },
	{ id = "Bug04", x = 408, y = 532, w = 63, h = 50, obj_x = 423 },
	{ id = "Bug05", x = 617, y = 501, w = 72, h = 52, obj_x = 632 },
	{ id = "Bug06", x = 696, y = 490, w = 70, h = 46, obj_x = 711 },
	{ id = "Bug07", x = 834, y = 489, w = 68, h = 57, obj_x = 849 },
	{ id = "Bug08", x = 1139, y = 538, w = 66, h = 48, obj_x = 1154 },
	{ id = "Bug09", x = 1359, y = 481, w = 63, h = 53, obj_x = 1374 },
	{ id = "Bug10", x = 1432, y = 478, w = 72, h = 45, obj_x = 1447 },
}

test("menu decorations map the eleven global bugs", function()
	expect_equal(model.name, "menu_decorations")
	expect_equal(model.width, 1600)
	expect_equal(model.height, 600)
	expect_equal(#model.widgets, #expected)
	for index, entry in ipairs(expected) do
		local widget = model.widgets[index]
		expect_equal(widget.id, entry.id)
		expect_equal(widget.kind, "image")
		expect_equal(widget.x, entry.x)
		expect_equal(widget.y, entry.y)
		expect_equal(widget.w, entry.w)
		expect_equal(widget.h, entry.h)
		expect_equal(widget.obj_x, entry.obj_x)
		expect_equal(widget.file, "resource/iscreen/bitmap/" .. entry.id:lower() .. ".bmp")
		expect_equal(widget.bmp_level, 0)
		expect_equal(widget.level, 128)
		expect_equal(widget.shadow_size, 15)
		expect_equal(widget.press_scale, -200)
		expect_true(widget.focusable == false, entry.id .. " is not focusable")
	end
end)

test("menu decorations keep the native hit span", function()
	expect_equal(vangers.ui.layout.hit_test(model, 80, 430).id, "Bug00")
	expect_equal(vangers.ui.layout.hit_test(model, 10, 500).id, "Bug01")
	expect_equal(vangers.ui.layout.hit_test(model, 1460, 500).id, "Bug10")
	expect_nil(vangers.ui.layout.hit_test(model, 400, 300))
	expect_equal(#vangers.ui.layout.focus_order(model), 0)
end)
