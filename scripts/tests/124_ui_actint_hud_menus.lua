-- Generated HUD function-menu schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the three surface menus (types 1, 2 and 10), their raw pre-layout
-- geometry/anchor state and the source rows.
vangers.require("data/toml")

local function load_variant(name)
	local source = vangers.require("data/actint/hud_menus/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.toml.parse(source)
	expect_equal(#data.menus, 3, name .. " menu count")

	local menus = {}
	for _, menu in ipairs(data.menus) do
		expect_nil(menus[menu.type], name .. " duplicate menu " .. menu.type)
		menus[menu.type] = menu
	end
	expect_true(menus[1] ~= nil, name .. " type 1")
	expect_true(menus[2] ~= nil, name .. " type 2")
	expect_true(menus[10] ~= nil, name .. " type 10")
	return menus
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the default ten visible rows.
expect_equal(low_en[1].x, 484)
expect_equal(low_en[1].y, 48)
expect_equal(low_en[1].size_x, 152)
expect_equal(low_en[1].size_y, 193)
expect_equal(low_en[1].visible_items, 10)
expect_equal(low_en[1].anchor, 0)
expect_equal(low_en[1].bml, "resource/actint/640x480/fncmenu/w01.bmo")

expect_equal(low_en[2].x, 491)
expect_equal(low_en[2].y, 247)
expect_equal(low_en[2].cur_function, 1)
expect_equal(low_en[10].visible_items, 5)

-- 800x600 stores the right-anchor offset; the native layout pass turns x=15
-- into the 606/617 screen positions used by the HUD layout.
expect_equal(high_en[1].x, 15)
expect_equal(high_en[1].y, 64)
expect_equal(high_en[1].size_x, 179)
expect_equal(high_en[1].size_y, 234)
expect_equal(high_en[1].visible_items, 6)
expect_equal(high_en[1].anchor, 1)
expect_equal(high_en[1].bml, "resource/actint/800x600/fncmenu/w01.bmo")

expect_equal(high_en[2].x, 6)
expect_equal(high_en[2].y, 68)
expect_equal(high_en[2].size_x, 177)
expect_equal(high_en[2].size_y, 222)
expect_equal(high_en[2].anchor, 3)

expect_equal(high_en[10].x, 15)
expect_equal(high_en[10].y, 64)
expect_equal(high_en[10].visible_items, 5)
expect_equal(high_en[10].anchor, 1)

-- Shared menu-level values.
for _, menus in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for _, menu in ipairs({ menus[1], menus[2], menus[10] }) do
		expect_equal(menu.active_time, 100)
		expect_equal(menu.vspace, 2)
		expect_equal(menu.bcol, -1)
		expect_equal(menu.trigger_code, -1)
		expect_equal(menu.item_y, 0)
		expect_equal(menu.flags & 0x4000, 0x4000, "range font")
	end
end

-- The two main menus carry the same six source rows.
local functions = { 0, 1, 2, 3, 4, 6 }
for _, menus in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for _, menu_type in ipairs({ 1, 2 }) do
		local menu = menus[menu_type]
		expect_equal(#menu.items, 6)
		for index, fn in ipairs(functions) do
			expect_equal(menu.items[index]["function"], fn)
			expect_equal(menu.items[index].font, 0)
			expect_equal(menu.items[index].space, 1)
		end
	end
	expect_equal(#menus[10].items, 1)
	expect_equal(menus[10].items[1]["function"], 0)
end

-- TARGETS opens fncMenu 10; CAMERA opens bitmap menu 1.
expect_equal(low_en[1].items[4].flags, 16388)
expect_equal(low_en[1].items[4].submenu_id, 10)
expect_equal(low_en[1].items[5].flags, 16392)
expect_equal(low_en[1].items[5].submenu_id, 1)

-- Labels stay localized; the EN and RU files carry the same rows.
expect_equal(low_en[1].items[1].name, "OFF")
expect_equal(low_en[1].items[3].name, "THE CHAIN")
expect_equal(low_ru[1].items[1].name, "Выкл.")
expect_equal(low_ru[1].items[3].name, "ЦЕПЬ МИРОВ")
expect_equal(high_en[1].items[6].name, "PARAMETERS")
expect_equal(high_ru[2].items[6].name, "ПАРАМЕТРЫ")
