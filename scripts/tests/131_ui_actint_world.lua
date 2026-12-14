-- Generated world map/data schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static world map and world node fields; runtime world ids, UVS ids,
-- loaded shapes and the redraw buffer stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/world/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.world_maps, 1, name .. " world map count")
	expect_equal(#data.world_data, 10, name .. " world node count")
	return data.world_maps[1], data.world_data
end

local low_map, low_nodes = load_variant("low_en")
local low_map_ru, low_nodes_ru = load_variant("low_ru")
local high_map, high_nodes = load_variant("high_en")
local high_map_ru, high_nodes_ru = load_variant("high_ru")

-- The cell size drives the item matrix step and differs by resolution.
expect_equal(low_map.cell_size, 28)
expect_equal(low_map.i_cell_size, 36)
expect_equal(high_map.cell_size, 34)
expect_equal(high_map.i_cell_size, 36)
expect_equal(low_map.cur_ibs, 1)
expect_equal(high_map.cur_ibs, 1)
expect_equal(low_map.size_x, 148)
expect_equal(low_map.size_y, 180)
expect_equal(low_map.flags, 1)

-- The map name table keeps the holes used by worlds without a bitmap.
expect_equal(#low_map.map_names, 13)
expect_equal(low_map.map_names[1], "resource/actint/640x480/bitmap/map_g.bmp")
expect_equal(low_map.map_names[6], "")
expect_equal(low_map.map_names[10], "")
expect_equal(low_map.map_names[11], "")
expect_equal(low_map.map_names[13], "resource/actint/640x480/bitmap/map_a.bmp")

expect_equal(#low_map.shape_files, 3)
expect_equal(low_map.shape_files[1], "resource/actint/640x480/shapes/shp_tr.bmp")
expect_equal(low_map.shape_files[2], "resource/actint/640x480/shapes/shp_sq.bmp")
expect_equal(low_map.shape_files[3], "resource/actint/640x480/shapes/shp_cr.bmp")
expect_equal(low_map.shape_offs_x[1], 1)
expect_equal(low_map.shape_offs_y[1], 3)
expect_equal(low_map.shape_offs_x[2], 0)
expect_equal(low_map.shape_offs_y[2], 1)
expect_equal(low_map.shape_offs_x[3], 1)
expect_equal(low_map.shape_offs_y[3], 1)

-- World nodes keep their order, ids, positions, letters, shapes and flags.
local glorx = low_nodes[1]
expect_equal(glorx.index, 0)
expect_equal(glorx.id, 0)
expect_equal(glorx.flags, 1)
expect_equal(glorx.x, 500)
expect_equal(glorx.y, 500)
expect_equal(glorx.letter, 71)
expect_equal(glorx.shape_id, 2)
expect_equal(glorx.font, 2)
expect_equal(glorx.name, "Glorx")
expect_equal(#glorx.links, 13)

local fostral = low_nodes[2]
expect_equal(fostral.id, 1)
expect_equal(fostral.flags, 9)
expect_equal(fostral.name, "Fostral")

local boozeena = low_nodes[5]
expect_equal(boozeena.id, 4)
expect_equal(boozeena.flags, 17)
expect_equal(boozeena.shape_id, 0)
expect_equal(boozeena.name, "Boozeena")

-- Locale variants are identical; the world names are not localized.
for index = 1, #low_map.map_names do
	expect_equal(low_map.map_names[index], low_map_ru.map_names[index], "low map name " .. index)
	expect_equal(
		high_map.map_names[index],
		high_map_ru.map_names[index],
		"high map name " .. index
	)
end
for index = 1, #low_map.shape_files do
	expect_equal(
		low_map.shape_files[index],
		low_map_ru.shape_files[index],
		"low shape file " .. index
	)
	expect_equal(
		high_map.shape_files[index],
		high_map_ru.shape_files[index],
		"high shape file " .. index
	)
end
for index = 1, #low_nodes do
	for _, field in ipairs({ "index", "id", "flags", "x", "y", "letter", "shape_id", "font", "name" }) do
		expect_equal(
			low_nodes[index][field],
			low_nodes_ru[index][field],
			"low node " .. index .. " " .. field
		)
		expect_equal(
			high_nodes[index][field],
			high_nodes_ru[index][field],
			"high node " .. index .. " " .. field
		)
	end
	for link = 1, #low_nodes[index].links do
		expect_equal(
			low_nodes[index].links[link],
			low_nodes_ru[index].links[link],
			"low link " .. index .. ":" .. link
		)
		expect_equal(
			high_nodes[index].links[link],
			high_nodes_ru[index].links[link],
			"high link " .. index .. ":" .. link
		)
	end
end
