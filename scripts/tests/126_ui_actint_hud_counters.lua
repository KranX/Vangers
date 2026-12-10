-- Generated HUD counter schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static CounterPanel fields; values, value pointers and the IBS object
-- stay runtime state.
vangers.require("data/toml")

local function load_variant(name)
	local source = vangers.require("data/actint/hud_counters/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.toml.parse(source)
	expect_equal(#data.counters, 1, name .. " counter count")

	local counter = data.counters[1]
	expect_equal(counter.list, "inv")
	expect_equal(counter.id, 1)
	expect_equal(counter.type, 2)
	expect_equal(counter.max_len, 6)
	expect_equal(counter.flags, 4)
	expect_equal(counter.color, 30)
	expect_equal(counter.hspace, 2)
	return counter
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the small font.
expect_equal(low_en.x, 388)
expect_equal(low_en.y, 18)
expect_equal(low_en.anchor, 0)
expect_equal(low_en.font, 0)
expect_equal(low_en.ibs, "resource/actint/640x480/credits")

-- 800x600 uses the right-anchor offset and font 2.
expect_equal(high_en.x, 103)
expect_equal(high_en.y, 21)
expect_equal(high_en.anchor, 1)
expect_equal(high_en.font, 2)
expect_equal(high_en.ibs, "resource/actint/800x600/credits")

-- The counter has no localized text; both locale files share the same data.
for _, field in ipairs({ "x", "y", "anchor", "font", "max_len", "flags", "color", "hspace", "ibs" }) do
	expect_equal(low_en[field], low_ru[field], "low " .. field)
	expect_equal(high_en[field], high_ru[field], "high " .. field)
end
