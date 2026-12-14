-- Generated iScreen location schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the eight escave locations: their ids, localized names, map/palette/
-- screen/sound paths, exclusion lists, save screen and world ids, location
-- index bytes, object-id maps and the gate/matrix shutter definitions.
-- Resolved object pointers, loaded shutter pixels and map data stay runtime
-- state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/locations/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.locations, 8, name .. " location count")

	local locations = {}
	for _, location in ipairs(data.locations) do
		expect_nil(locations[location.id], name .. " duplicate location " .. location.id)
		locations[location.id] = location
	end
	for id = 0, 7 do
		expect_true(locations[id] ~= nil, name .. " location " .. id)
	end
	return locations
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- The same content is used at both resolutions; only name2 is localized.
for id = 0, 7 do
	expect_equal(low_en[id].id, high_en[id].id)
	expect_equal(low_en[id].map_name, high_en[id].map_name)
	expect_equal(low_en[id].palette, high_en[id].palette)
	expect_equal(low_en[id].screen_id, high_en[id].screen_id)
	expect_equal(low_en[id].gate_shutters_count, high_en[id].gate_shutters_count)
	expect_equal(low_en[id].matrix_shutters1_count, high_en[id].matrix_shutters1_count)
	expect_equal(low_en[id].matrix_shutters2_count, high_en[id].matrix_shutters2_count)
end
expect_equal(low_en[0].name, "Podish")
expect_equal(low_en[1].name, "Incubator")
expect_equal(low_ru[0].name, "Podish")
expect_true(low_ru[0].name2 ~= low_en[0].name2, "RU short name is localized")
expect_true(low_ru[7].name2 ~= low_en[7].name2, "RU Spobs short name is localized")

-- Fostral escave (Podish).
local podish = low_en[0]
expect_equal(podish.name2, "Podish")
expect_equal(podish.color_scheme, 1)
expect_equal(podish.map_name, "resource/iscreen/ldata/l0/escave.ini")
expect_equal(podish.palette, "resource/iscreen/ldata/l0/escave.pal")
expect_equal(podish.screen_id, "LocScreen00")
expect_equal(podish.sound, "resource/iscreen/ldata/l0/sound")
expect_equal(podish.save_screen, 3)
expect_equal(podish.world, 1)
expect_equal(podish.num_index[1], 6)
expect_equal(podish.num_index[2], 3)
expect_equal(#podish.exclude_items, 16)
expect_equal(podish.exclude_items[1], 33)
expect_equal(podish.exclude_items[5], 43)
expect_equal(podish.exclude_items[16], 78)
expect_equal(#podish.object_ids, 20)
expect_equal(podish.object_ids[1], "LocScreen00Shop")
expect_equal(podish.object_ids[2], "PricePanelBMP")
expect_equal(podish.object_ids[13], "ItemsMenuBMP")
expect_equal(podish.object_ids[19], "")
expect_equal(#podish.s_object_ids, 3)
expect_equal(podish.s_object_ids[1], "QuestPanelBMP")
expect_equal(podish.gate_shutters_count, 1)
expect_equal(podish.matrix_shutters1_count, 1)
expect_equal(podish.matrix_shutters2_count, 1)
expect_equal(#podish.gate_shutters, 1)
expect_equal(podish.gate_shutters[1].index, 0)
expect_equal(podish.gate_shutters[1].positions[1], 0)
expect_equal(podish.gate_shutters[1].positions[2], 0)
expect_equal(podish.gate_shutters[1].positions[4], -600)
expect_equal(podish.gate_shutters[1].delta[1], 0)
expect_equal(podish.gate_shutters[1].delta[2], 20)
expect_equal(podish.gate_shutters[1].name, "resource/iscreen/ldata/l0/bitmap/g0.bmp")
expect_equal(podish.matrix_shutters1[1].name, "resource/iscreen/ldata/l0/bitmap/shp1.bmp")
expect_equal(podish.matrix_shutters2[1].positions[1], 399)
expect_equal(podish.matrix_shutters2[1].name, "resource/iscreen/ldata/l0/bitmap/shp2.bmp")
expect_nil(podish.map_data)

-- Glorx escave (VigBoo) has two horizontal gates and no centered gate.
local vigboo = low_en[2]
expect_equal(vigboo.save_screen, 4)
expect_equal(vigboo.world, 0)
expect_equal(vigboo.num_index[1], 6)
expect_equal(vigboo.num_index[2], 1)
expect_equal(vigboo.gate_shutters_count, 2)
expect_equal(#vigboo.gate_shutters, 2)
expect_equal(vigboo.gate_shutters[1].positions[3], -450)
expect_equal(vigboo.gate_shutters[1].delta[1], 20)
expect_equal(vigboo.gate_shutters[1].name, "resource/iscreen/ldata/l2/bitmap/g0.bmp")
expect_equal(vigboo.gate_shutters[2].positions[1], 359)
expect_equal(vigboo.gate_shutters[2].positions[3], 800)
expect_equal(vigboo.gate_shutters[2].name, "resource/iscreen/ldata/l2/bitmap/g1.bmp")

-- Necross escaves share the l5 shutter art but keep their own location ids.
local zeepa = low_en[5]
expect_equal(zeepa.name, "ZeePa")
expect_equal(zeepa.save_screen, 5)
expect_equal(zeepa.world, 2)
expect_equal(zeepa.num_index[2], 2)
expect_equal(zeepa.gate_shutters[1].name, "resource/iscreen/ldata/l5/bitmap/g0.bmp")
expect_equal(zeepa.matrix_shutters1[1].name, "resource/iscreen/ldata/l5/bitmap/s0.bmp")
expect_equal(zeepa.matrix_shutters2[1].name, "resource/iscreen/ldata/l5/bitmap/s0.bmp")

-- Spobs is the empty location: no exclusions, no object maps, no matrix
-- shutters, only the two gate shutters.
local spobs = low_en[7]
expect_equal(spobs.name, "Spobs")
expect_equal(spobs.save_screen, 3)
expect_equal(spobs.world, 3)
expect_equal(#spobs.exclude_items, 0)
expect_equal(spobs.num_index[1], -1)
expect_equal(spobs.num_index[2], -1)
expect_equal(#spobs.object_ids, 20)
for index = 1, 20 do
	expect_equal(spobs.object_ids[index], "")
end
expect_equal(#spobs.gate_shutters, 2)
expect_equal(spobs.gate_shutters[1].name, "resource/iscreen/ldata/l7/bitmap/g00.bmp")
expect_equal(spobs.gate_shutters[2].name, "resource/iscreen/ldata/l7/bitmap/g01.bmp")
expect_nil(spobs.matrix_shutters1)
expect_nil(spobs.matrix_shutters2)
