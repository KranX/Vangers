-- Generated invItem prototype schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static prototype fields; live item state, placed matrix items,
-- parameter data, menu links, loaded frames and UVS pointers stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/items/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.items, 156, name .. " item count")

	local items = {}
	local iitems = {}
	for _, record in ipairs(data.items) do
		if record.list == "item" then
			items[record.index + 1] = record
		else
			iitems[record.index + 1] = record
		end
	end
	expect_equal(#items, 78, name .. " game item count")
	expect_equal(#iitems, 78, name .. " iScreen item count")
	return items, iitems
end

local low_en, low_i_en = load_variant("low_en")
local low_ru, low_i_ru = load_variant("low_ru")
local high_en, high_i_en = load_variant("high_en")
local high_ru, high_i_ru = load_variant("high_ru")

-- First weapon prototype.
local weapon_low = low_en[1]
expect_equal(weapon_low.index, 0)
expect_equal(weapon_low.id, 1)
expect_equal(weapon_low.name, "MacHOTine Gun")
expect_equal(weapon_low.class_id, 1)
expect_equal(weapon_low.flags, 16)
expect_equal(weapon_low.slot_type, 1)
expect_equal(weapon_low.shape_len, 4)
expect_equal(weapon_low.shape_x[1], 0)
expect_equal(weapon_low.shape_x[2], -1)
expect_equal(weapon_low.shape_y[4], 2)
expect_equal(weapon_low.action, "none")
expect_equal(weapon_low.num_index, 2)
expect_equal(weapon_low.comments[1], "Softie's weapon (light model)")
expect_equal(weapon_low.prompt, "Put in an arms slot to use")
expect_equal(weapon_low.template, "%d shots")
expect_equal(weapon_low.fname, "resource/actint/640x480/items/itm01.bmp")
expect_nil(weapon_low.avi_ids)
expect_nil(weapon_low.part_data)

-- 800x600 uses the high-resolution item art.
expect_equal(high_en[1].fname, "resource/actint/800x600/items/itm01.bmp")

-- Mech part prototypes carry the construction graph.
local part = low_en[44]
expect_equal(part.index, 43)
expect_equal(part.id, 46)
expect_equal(part.name, "Zigger-Zagger")
expect_equal(part.class_id, 0)
expect_equal(part.slot_type, -1)
expect_equal(part.comments[1], "A mechos part")
expect_equal(part.part_data[1], 19)
expect_equal(part.part_data[2], 20)
expect_equal(part.part_data[3], 21)
expect_equal(part.part_data[4], 22)

-- The iScreen prototypes carry their AVI list and art.
local iitem = low_i_en[1]
expect_equal(iitem.index, 0)
expect_equal(iitem.id, 1)
expect_equal(iitem.fname, "resource/actint/iscreen/items/itm01.bmp")
expect_equal(#iitem.avi_ids, 3)
expect_equal(iitem.avi_ids[1], "items/itm01.avi")
expect_nil(iitem.part_data)

-- Locale variants share geometry, classes, flags and asset paths.
for index = 1, #low_en do
	for _, field in ipairs({
		"index",
		"id",
		"class_id",
		"flags",
		"slot_type",
		"shape_len",
		"action",
		"num_index",
		"fname",
	}) do
		expect_equal(low_en[index][field], low_ru[index][field], "low item " .. index .. " " .. field)
		expect_equal(
			high_en[index][field],
			high_ru[index][field],
			"high item " .. index .. " " .. field
		)
	end
	expect_equal(low_en[index].shape_len, #low_en[index].shape_x, "low shape x " .. index)
	expect_equal(low_en[index].shape_len, #low_en[index].shape_y, "low shape y " .. index)
	for shape = 1, #low_en[index].shape_x do
		expect_equal(
			low_en[index].shape_x[shape],
			low_ru[index].shape_x[shape],
			"low shape x " .. index .. ":" .. shape
		)
		expect_equal(
			low_en[index].shape_y[shape],
			low_ru[index].shape_y[shape],
			"low shape y " .. index .. ":" .. shape
		)
	end
end

for index = 1, #low_i_en do
	expect_equal(low_i_en[index].index, low_i_ru[index].index, "low iitem index " .. index)
	expect_equal(low_i_en[index].id, low_i_ru[index].id, "low iitem id " .. index)
	expect_equal(high_i_en[index].index, high_i_ru[index].index, "high iitem index " .. index)
	expect_equal(high_i_en[index].id, high_i_ru[index].id, "high iitem id " .. index)
end
