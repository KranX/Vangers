-- Generated BML/IBS surface and color-scheme checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static surface fields and the color-scheme bytes; loaded frames, XBM
-- images, resolved background pointers and runtime geometry stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/surfaces/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.color_scheme_meta, 1, name .. " color meta count")
	expect_equal(#data.color_schemes, 2, name .. " color scheme count")
	return data
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

expect_equal(#low_en.bml_objects, 3)
expect_equal(#low_en.ibs_objects, 3)
expect_equal(#high_en.bml_objects, 8)
expect_equal(#high_en.ibs_objects, 2)

-- 640x480 uses the full-screen and window background bitmaps.
local bg = low_en.bml_objects[1]
expect_equal(bg.id, 1)
expect_equal(bg.flags, 1)
expect_equal(bg.anchor, 0)
expect_equal(bg.name, "resource/actint/640x480/screens/b480.bmp")
expect_equal(low_en.bml_objects[2].name, "resource/actint/640x480/screens/b320f.bmp")
expect_equal(low_en.bml_objects[3].name, "resource/actint/640x480/screens/b320v.bmp")

-- The IBS objects carry the font, XBM name, indicator offsets and backgrounds.
local ibs = low_en.ibs_objects[1]
expect_equal(ibs.id, 1)
expect_equal(ibs.font, 7)
expect_equal(ibs.name, "resource/actint/640x480/screens/s480")
expect_equal(ibs.ind_pos_x[1], 8)
expect_equal(ibs.ind_pos_x[2], -7)
expect_equal(ibs.ind_pos_y[1], 1)
expect_equal(ibs.ind_pos_y[2], -3)
expect_equal(#ibs.back_ids, 1)
expect_equal(ibs.back_ids[1], 1)

expect_equal(low_en.ibs_objects[2].id, 2)
expect_equal(low_en.ibs_objects[2].back_ids[1], 3)
expect_equal(low_en.ibs_objects[3].id, 3)

-- 800x600 adds the four info/inventory corner backgrounds.
expect_equal(high_en.bml_objects[1].id, 11)
expect_equal(high_en.bml_objects[1].anchor, 0)
expect_equal(high_en.bml_objects[1].name, "resource/actint/hd/screens/info/top-left.bmp")
expect_equal(high_en.bml_objects[2].anchor, 1)
expect_equal(high_en.bml_objects[8].anchor, 3)
expect_equal(high_en.ibs_objects[1].font, 7)
expect_equal(high_en.ibs_objects[1].back_ids[1], 11)
expect_equal(high_en.ibs_objects[1].back_ids[4], 14)

-- Default and iScreen color schemes.
local meta = low_en.color_scheme_meta[1]
expect_equal(meta.count, 2)
expect_equal(meta.length, 60)
expect_equal(#low_en.color_schemes[1].colors, 60)
expect_equal(low_en.color_schemes[1].index, 0)
expect_equal(low_en.color_schemes[1].colors[1], 184)
expect_equal(low_en.color_schemes[1].colors[2], 83)
expect_equal(low_en.color_schemes[1].colors[49], 1)
expect_equal(low_en.color_schemes[2].index, 1)
expect_equal(low_en.color_schemes[2].colors[1], 1)
expect_equal(low_en.color_schemes[2].colors[2], 8)

-- The surface data is locale-independent.
local function normalized(source)
	source = string.gsub(source, "%-%- Generated[^\n]*\n", "")
	return string.gsub(source, "# Generated[^\n]*\n", "")
end
expect_equal(normalized(vangers.api.require("data/actint/surfaces/low_en")), normalized(vangers.api.require("data/actint/surfaces/low_ru")))
expect_equal(normalized(vangers.api.require("data/actint/surfaces/high_en")), normalized(vangers.api.require("data/actint/surfaces/high_ru")))
