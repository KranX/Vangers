-- Generated ActInt bitmap menu schema checks (UI-14).
--
-- The two variants are generated from the pinned aci_low/aci_hi sources with
-- the dev-only vangers_ui_content_ir tool. These checks pin the single camera
-- bitmap menu per resolution: the static menu fields and the three BML item
-- entries. Loaded pixels, BML size/state data and the current camera option
-- states stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/bitmaps/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.bitmap_menus, 1, name .. " bitmap menu count")
	return data.bitmap_menus[1]
end

local low = load_variant("low")
local high = load_variant("high")

-- 640x480 uses the smaller camera wheel; 800x600 uses the taller one.
expect_equal(low.id, 1)
expect_equal(low.size_x, 148)
expect_equal(low.size_y, 180)
expect_equal(low.active_time, 100)
expect_equal(low.flags, 1)

expect_equal(high.id, 1)
expect_equal(high.size_x, 170)
expect_equal(high.size_y, 220)
expect_equal(high.active_time, 100)
expect_equal(high.flags, 1)

-- Both variants share the same three global-size item positions and BMLs.
for _, menu in ipairs({ low, high }) do
	expect_equal(#menu.items, 3)

	expect_equal(menu.items[1].id, 1)
	expect_equal(menu.items[1].x, 500)
	expect_equal(menu.items[1].y, 650)
	expect_equal(menu.items[1].bml, "resource/actint/640x480/bitmap/cam_r.bml")

	expect_equal(menu.items[2].id, 2)
	expect_equal(menu.items[2].x, 350)
	expect_equal(menu.items[2].y, 350)
	expect_equal(menu.items[2].bml, "resource/actint/640x480/bitmap/cam_z.bml")

	expect_equal(menu.items[3].id, 3)
	expect_equal(menu.items[3].x, 650)
	expect_equal(menu.items[3].y, 350)
	expect_equal(menu.items[3].bml, "resource/actint/640x480/bitmap/cam_p.bml")
end
