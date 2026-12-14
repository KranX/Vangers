-- Generated ActInt menu schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the game menuList menus (the three surface menus and the four item
-- submenus), the two iScreen i_menuList menus and the four menus attached to
-- iScreen item prototypes, including their raw pre-layout state and events.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/menus/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.game_menus, 7, name .. " game menu count")
	expect_equal(#data.iscreen_menus, 2, name .. " iScreen menu count")
	expect_equal(#data.iscreen_item_menus, 4, name .. " iScreen item menu count")

	local game = {}
	for _, menu in ipairs(data.game_menus) do
		expect_nil(game[menu.type], name .. " duplicate game menu " .. menu.type)
		game[menu.type] = menu
	end
	for _, menu_type in ipairs({ 1, 2, 10, 11, 12, 13, 14 }) do
		expect_true(game[menu_type] ~= nil, name .. " game menu " .. menu_type)
	end

	local iscreen = {}
	for _, menu in ipairs(data.iscreen_menus) do
		expect_nil(iscreen[menu.type], name .. " duplicate iScreen menu " .. menu.type)
		iscreen[menu.type] = menu
	end
	expect_true(iscreen[1] ~= nil, name .. " shop menu")
	expect_true(iscreen[2] ~= nil, name .. " quest menu")

	local items = {}
	for _, menu in ipairs(data.iscreen_item_menus) do
		expect_true(menu.item_id ~= nil, name .. " iScreen item menu id")
		expect_nil(items[menu.item_id], name .. " duplicate iScreen item menu")
		items[menu.item_id] = menu
	end
	for _, item_id in ipairs({ 37, 38, 39, 41 }) do
		expect_true(items[item_id] ~= nil, name .. " iScreen item menu " .. item_id)
	end
	return { game = game, iscreen = iscreen, items = items }
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the default ten visible rows.
expect_equal(low_en.game[1].x, 484)
expect_equal(low_en.game[1].y, 48)
expect_equal(low_en.game[1].size_x, 152)
expect_equal(low_en.game[1].size_y, 193)
expect_equal(low_en.game[1].visible_items, 10)
expect_equal(low_en.game[1].anchor, 0)
expect_equal(low_en.game[1].bml, "resource/actint/640x480/fncmenu/w01.bmo")

expect_equal(low_en.game[2].x, 491)
expect_equal(low_en.game[2].y, 247)
expect_equal(low_en.game[2].cur_function, 1)
expect_equal(low_en.game[10].visible_items, 5)

-- 800x600 stores the right-anchor offset; the native layout pass turns x=15
-- into the 606/617 screen positions used by the HUD layout.
expect_equal(high_en.game[1].x, 15)
expect_equal(high_en.game[1].y, 64)
expect_equal(high_en.game[1].size_x, 179)
expect_equal(high_en.game[1].size_y, 234)
expect_equal(high_en.game[1].visible_items, 6)
expect_equal(high_en.game[1].anchor, 1)
expect_equal(high_en.game[1].bml, "resource/actint/800x600/fncmenu/w01.bmo")

expect_equal(high_en.game[2].x, 6)
expect_equal(high_en.game[2].y, 68)
expect_equal(high_en.game[2].size_x, 177)
expect_equal(high_en.game[2].size_y, 222)
expect_equal(high_en.game[2].anchor, 3)

expect_equal(high_en.game[10].x, 15)
expect_equal(high_en.game[10].y, 64)
expect_equal(high_en.game[10].visible_items, 5)
expect_equal(high_en.game[10].anchor, 1)

-- Shared menu-level values.
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for _, menu in ipairs({ variant.game[1], variant.game[2], variant.game[10] }) do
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
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for _, menu_type in ipairs({ 1, 2 }) do
		local menu = variant.game[menu_type]
		expect_equal(#menu.items, 6)
		for index, fn in ipairs(functions) do
			expect_equal(menu.items[index]["function"], fn)
			expect_equal(menu.items[index].font, 0)
			expect_equal(menu.items[index].space, 1)
		end
	end
	expect_equal(#variant.game[10].items, 1)
	expect_equal(variant.game[10].items[1]["function"], 0)
end

-- TARGETS opens fncMenu 10; CAMERA opens bitmap menu 1.
expect_equal(low_en.game[1].items[4].flags, 16388)
expect_equal(low_en.game[1].items[4].submenu_id, 10)
expect_equal(low_en.game[1].items[5].flags, 16392)
expect_equal(low_en.game[1].items[5].submenu_id, 1)

-- Labels stay localized; the EN and RU files carry the same rows.
expect_equal(low_en.game[1].items[1].name, "OFF")
expect_equal(low_en.game[1].items[3].name, "THE CHAIN")
expect_equal(low_ru.game[1].items[1].name, "Выкл.")
expect_equal(low_ru.game[1].items[3].name, "ЦЕПЬ МИРОВ")
expect_equal(high_en.game[1].items[6].name, "PARAMETERS")
expect_equal(high_ru.game[2].items[6].name, "ПАРАМЕТРЫ")

-- Protractor, Mechanic Messiah, worlds and Boot Sector item submenus.
local item_menu_owners = { [11] = 39, [12] = 37, [13] = 38, [14] = 41 }
local item_menu_up = {
	[11] = { name = "PASS TO", ["function"] = 8383, font = 0, space = 1 },
	[12] = { name = "PROTRACTOR", ["function"] = 8384, font = 0, space = 1 },
	[13] = { name = "MECH MESSIAH", ["function"] = 8385, font = 0, space = 1 },
	[14] = { name = "BOOTSECTOR", ["function"] = 5, font = 0, space = 1 },
}
local item_menu_rows = { [11] = 11, [12] = 8, [13] = 6, [14] = 1 }
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for menu_type, owner in pairs(item_menu_owners) do
		local menu = variant.game[menu_type]
		expect_equal(menu.owner_item, owner, "item menu owner")
		expect_equal(#menu.items, item_menu_rows[menu_type], "item menu row count")
		expect_equal(menu.flags & 0x10, 0x10, "FM_ITEM_MENU")
		expect_equal(menu.flags & 0x200, 0x200, "FM_SUBMENU")
		if variant == low_en or variant == high_en then
			expect_equal(menu.up_menu_item[1].name, item_menu_up[menu_type].name)
		else
			expect_true(#menu.up_menu_item[1].name > 0)
		end
		expect_equal(menu.up_menu_item[1]["function"], item_menu_up[menu_type]["function"])
		expect_equal(menu.up_menu_item[1].font, item_menu_up[menu_type].font)
		expect_equal(menu.up_menu_item[1].space, item_menu_up[menu_type].space)
		expect_equal(menu.up_menu_item[1].flags, 4)
		expect_equal(menu.up_menu_item[1].submenu_id, menu_type)
		expect_nil(menu.up_menu_item[1].event_action)
	end
end

-- Item menu rows keep their runtime action and the evaluated event values.
expect_equal(low_en.game[12].items[1].name, "Spobsion")
expect_equal(low_en.game[12].items[1]["function"], 2001)
expect_equal(low_en.game[12].items[1].event_action, "protractor_event")
expect_equal(low_en.game[12].items[1].event_data, 1)
expect_equal(low_en.game[12].items[8].event_data, 8)
expect_equal(low_en.game[13].items[1].event_action, "mech_messiah_event")
expect_equal(low_en.game[13].items[6].event_data, 6)
expect_equal(low_en.game[11].items[1].name, "Fostral")
expect_equal(low_en.game[11].items[1].event_action, "teleport")
expect_equal(low_en.game[11].items[1].event_data, 1)
expect_equal(low_en.game[11].items[2].event_data, 0)
expect_equal(low_en.game[11].items[10].name, "Ark-a-Znoy")
expect_equal(low_en.game[11].items[11].name, "OFF")
expect_nil(low_en.game[11].items[11].event_action)
expect_equal(low_en.game[14].items[1].name, "OFF")
expect_nil(low_en.game[14].items[1].event_action)

-- iScreen shop and quest menus live in i_menuList; the quest menu is the
-- location menu. Both are populated at runtime and start empty.
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	local shop = variant.iscreen[1]
	expect_equal(shop.x, 49)
	expect_equal(shop.y, 145)
	expect_equal(shop.size_x, 364)
	expect_equal(shop.size_y, 266)
	expect_equal(shop.visible_items, 10)
	expect_equal(shop.bcol, 0)
	expect_equal(shop.flags, 16768)
	expect_equal(shop.flags & 0x80, 0x80, "FM_ISCREEN_MENU")
	expect_nil(shop.items)

	local quest = variant.iscreen[2]
	expect_equal(quest.x, 0)
	expect_equal(quest.y, 0)
	expect_equal(quest.size_x, 0)
	expect_equal(quest.size_y, 0)
	expect_equal(quest.visible_items, 3)
	expect_equal(quest.flags, 448)
	expect_equal(quest.flags & 0x40, 0x40, "FM_LOCATION_MENU")
	expect_equal(quest.flags & 0x80, 0x80, "FM_ISCREEN_MENU")
	expect_nil(quest.items)
end

-- The iScreen item menus mirror the game item submenus but are attached only
-- to i_itemList prototypes.
for _, variant in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for _, item_id in ipairs({ 37, 38, 39, 41 }) do
		local menu = variant.items[item_id]
		expect_equal(menu.flags, 17168)
		expect_equal(menu.up_menu_item[1].submenu_id, menu.type)
		expect_equal(#menu.items, item_menu_rows[menu.type])
	end
	expect_equal(variant.items[37].type, 12)
	expect_equal(variant.items[38].type, 13)
	expect_equal(variant.items[39].type, 11)
	expect_equal(variant.items[41].type, 14)
	expect_equal(variant.items[37].items[1].event_action, "protractor_event")
	if variant == low_en or variant == high_en then
		expect_equal(variant.items[41].up_menu_item[1].name, "BOOTSECTOR")
	end
end
