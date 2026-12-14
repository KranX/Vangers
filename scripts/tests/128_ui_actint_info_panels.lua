-- Generated InfoPanel schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static InfoPanel fields; text rows, the BML/IBS objects and the
-- iScreen owner stay runtime state. Hidden panels keep runtime geometry, so the
-- parameters panel intentionally has no x/y fields.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/info_panels/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.panels, 7, name .. " panel count")

	local by_key = {}
	for _, panel in ipairs(data.panels) do
		by_key[panel.list .. ":" .. panel.type] = panel
	end
	return by_key
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the small IBS art.
local main_low = low_en["main:0"]
expect_equal(main_low.interf, 3)
expect_equal(main_low.x, 372)
expect_equal(main_low.y, 372)
expect_equal(main_low.anchor, 0)
expect_equal(main_low.offs_x, 0)
expect_equal(main_low.offs_y, 0)
expect_equal(main_low.size_x, 220)
expect_equal(main_low.size_y, 74)
expect_equal(main_low.max_str, 3)
expect_equal(main_low.bcol, -1)
expect_equal(main_low.flags, 16)
expect_equal(main_low.font, 1)
expect_equal(main_low.vspace, -1)
expect_equal(main_low.hspace, 1)
expect_equal(main_low.ibs, "resource/actint/640x480/info_pl")

local time_low = low_en["info:4"]
expect_equal(time_low.x, 500)
expect_equal(time_low.y, 4)
expect_equal(time_low.offs_x, 14)
expect_equal(time_low.offs_y, 2)
expect_equal(time_low.size_x, 120)
expect_equal(time_low.size_y, 38)
expect_equal(time_low.flags, 20)
expect_equal(time_low.font, 1)
expect_equal(time_low.vspace, 4)
expect_equal(time_low.hspace, 1)
expect_equal(time_low.ibs, "resource/actint/640x480/time_pl")

-- The parameters panel is positioned when its mode opens; only the static
-- fields are source data.
local params_low = low_en["info:5"]
expect_equal(params_low.interf, 3)
expect_nil(params_low.x)
expect_nil(params_low.y)
expect_equal(params_low.size_x, 0)
expect_equal(params_low.size_y, 0)
expect_equal(params_low.flags, 16)
expect_equal(params_low.font, 0)
expect_equal(params_low.vspace, 2)
expect_equal(params_low.hspace, 2)

-- 800x600 uses right/bottom anchors and the scaled IBS art.
local main_high = high_en["main:0"]
expect_equal(main_high.x, 60)
expect_equal(main_high.y, 42)
expect_equal(main_high.anchor, 3)
expect_equal(main_high.size_x, 275)
expect_equal(main_high.size_y, 94)
expect_equal(main_high.vspace, 0)
expect_equal(main_high.ibs, "resource/actint/800x600/info_pl")

local time_high = high_en["info:4"]
expect_equal(time_high.x, 32)
expect_equal(time_high.y, 7)
expect_equal(time_high.anchor, 1)
expect_equal(time_high.size_x, 146)
expect_equal(time_high.size_y, 45)
expect_equal(time_high.vspace, 8)
expect_equal(time_high.ibs, "resource/actint/800x600/time_pl")

expect_nil(high_en["info:5"].x)
expect_nil(high_en["info:5"].y)

-- The iScreen shop panels use the same static fields at both resolutions.
local iscr_main = low_en["iscr_main:0"]
expect_equal(iscr_main.x, 460)
expect_equal(iscr_main.y, 465)
expect_equal(iscr_main.size_x, 332)
expect_equal(iscr_main.size_y, 112)
expect_equal(iscr_main.flags, 16)
expect_equal(iscr_main.font, 1)
expect_equal(iscr_main.vspace, 2)
expect_equal(iscr_main.hspace, 2)

local answer = low_en["iscreen:2"]
expect_equal(answer.size_x, 0)
expect_equal(answer.size_y, 0)
expect_equal(answer.bcol, 0)
expect_equal(answer.flags, 16)
expect_equal(answer.font, 0)
expect_equal(answer.vspace, -2)
expect_equal(answer.hspace, 1)
expect_nil(answer.x)
expect_nil(answer.y)

local shop_time = low_en["iscreen:4"]
expect_equal(shop_time.bcol, 0)
expect_equal(shop_time.flags, 20)
expect_equal(shop_time.font, 1)
expect_equal(shop_time.vspace, 10)
expect_equal(shop_time.hspace, 2)

local price = low_en["iscreen:3"]
expect_equal(price.bcol, -1)
expect_equal(price.flags, 16)
expect_equal(price.font, 1)
expect_equal(price.vspace, -1)
expect_equal(price.hspace, 1)

for _, variant in ipairs({ high_en, high_ru }) do
	expect_equal(variant["iscr_main:0"].x, 460)
	expect_equal(variant["iscr_main:0"].y, 465)
	expect_equal(variant["iscreen:2"].vspace, -2)
	expect_equal(variant["iscreen:4"].vspace, 10)
	expect_equal(variant["iscreen:3"].vspace, -1)
end

-- Geometry and static fields are locale-independent.
for _, key in ipairs({
	"main:0",
	"info:4",
	"info:5",
	"iscr_main:0",
	"iscreen:2",
	"iscreen:3",
	"iscreen:4",
}) do
	for _, field in ipairs({
		"type",
		"interf",
		"anchor",
		"offs_x",
		"offs_y",
		"size_x",
		"size_y",
		"max_str",
		"bcol",
		"flags",
		"font",
		"vspace",
		"hspace",
		"ibs",
	}) do
		expect_equal(low_en[key][field], low_ru[key][field], "low " .. key .. " " .. field)
		expect_equal(high_en[key][field], high_ru[key][field], "high " .. key .. " " .. field)
	end
end
