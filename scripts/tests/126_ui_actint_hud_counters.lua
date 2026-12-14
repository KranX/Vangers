-- Generated HUD/iScreen counter schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static CounterPanel fields of the game inventory credits counter and
-- the iScreen shop credits counter; values, value pointers and the IBS object
-- stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/hud_counters/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.counters, 2, name .. " counter count")

	local by_list = {}
	for _, counter in ipairs(data.counters) do
		expect_nil(by_list[counter.list], name .. " duplicate counter list")
		by_list[counter.list] = counter
		expect_equal(counter.id, 1)
		expect_equal(counter.type, 2)
		expect_equal(counter.max_len, 6)
		expect_equal(counter.flags, 4)
		expect_equal(counter.color, 30)
		expect_equal(counter.hspace, 2)
	end
	expect_true(by_list.inv ~= nil, name .. " inventory counter")
	expect_true(by_list.i ~= nil, name .. " iScreen counter")
	return by_list
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the small font.
expect_equal(low_en.inv.x, 388)
expect_equal(low_en.inv.y, 18)
expect_equal(low_en.inv.size_x, 100)
expect_equal(low_en.inv.size_y, 30)
expect_equal(low_en.inv.anchor, 0)
expect_equal(low_en.inv.font, 0)
expect_equal(low_en.inv.ibs, "resource/actint/640x480/credits")

-- 800x600 uses the right-anchor offset and font 2. The pre-init size drives
-- the anchored x position; init() later recomputes the drawn size.
expect_equal(high_en.inv.x, 103)
expect_equal(high_en.inv.y, 21)
expect_equal(high_en.inv.size_x, 213)
expect_equal(high_en.inv.size_y, 38)
expect_equal(high_en.inv.anchor, 1)
expect_equal(high_en.inv.font, 2)
expect_equal(high_en.inv.ibs, "resource/actint/800x600/credits")

-- The iScreen shop counter is shared by both resolutions and has no IBS.
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	expect_equal(variant.i.x, 476)
	expect_equal(variant.i.y, 16)
	expect_equal(variant.i.size_x, 100)
	expect_equal(variant.i.size_y, 40)
	expect_equal(variant.i.anchor, 0)
	expect_equal(variant.i.font, 2)
	expect_nil(variant.i.ibs)
end

-- The counters have no localized text; both locale files share the same data.
for _, field in ipairs({
	"x",
	"y",
	"size_x",
	"size_y",
	"anchor",
	"font",
	"max_len",
	"flags",
	"color",
	"hspace",
}) do
	expect_equal(low_en.inv[field], low_ru.inv[field], "low inv " .. field)
	expect_equal(high_en.inv[field], high_ru.inv[field], "high inv " .. field)
	expect_equal(low_en.i[field], low_ru.i[field], "low i " .. field)
	expect_equal(high_en.i[field], high_ru.i[field], "high i " .. field)
end
expect_equal(low_en.inv.ibs, low_ru.inv.ibs)
expect_equal(high_en.inv.ibs, high_ru.inv.ibs)
