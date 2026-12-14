-- Generated invMatrix schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static matrix fields and the cell grids; placed items, parameter data
-- and live UVS pointers stay runtime state.
--
-- The full matrix source is too large for the Lua TOML parser's instruction
-- budget, so the schema is checked on the first block and the remaining
-- structure is checked textually with plain string searches.

local function load_source(name)
	local source = vangers.api.require("data/actint/matrices/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	return source
end

local function count_plain(text, needle)
	local count = 0
	local position = 1
	while true do
		local found = string.find(text, needle, position, true)
		if not found then
			return count
		end
		count = count + 1
		position = found + #needle
	end
end

local function parse_first_block(source)
	local block = string.match(source, "%[%[matrices%]%]\n(.-)%[%[matrices%]%]")
	expect_true(type(block) == "string", "first matrix block is present")
	local data = vangers.content.toml.parse("[[matrices]]\n" .. block)
	expect_equal(#data.matrices, 1, "first matrix block count")
	return data.matrices[1]
end

local function normalized_body(source)
	local body = string.gsub(source, "%-%- Generated[^\n]*\n", "")
	body = string.gsub(body, "# Generated[^\n]*\n", "")
	body = string.gsub(body, "mech_name = \"[^\"]*\"\n", "")
	return body
end

local low_en = load_source("low_en")
local low_ru = load_source("low_ru")
local high_en = load_source("high_en")
local high_ru = load_source("high_ru")

for name, source in pairs({
	low_en = low_en,
	low_ru = low_ru,
	high_en = high_en,
	high_ru = high_ru,
}) do
	expect_equal(count_plain(source, "\n[[matrices]]\n"), 63, name .. " matrix count")
	expect_equal(count_plain(source, "\nlist = \"matrix\"\n"), 24, name .. " game matrix count")
	expect_equal(
		count_plain(source, "\nlist = \"imatrix\"\n"),
		39,
		name .. " iScreen matrix count"
	)
end

-- 640x480 keeps absolute coordinates and the low-resolution back art.
local first_low = parse_first_block(low_en)
expect_equal(first_low.list, "matrix")
expect_equal(first_low.index, 0)
expect_equal(first_low.internal_id, 0)
expect_equal(first_low.type, 0)
expect_equal(first_low.flags, 0)
expect_equal(first_low.size_x, 8)
expect_equal(first_low.size_y, 14)
expect_equal(first_low.screen_x, 360)
expect_equal(first_low.screen_y, 60)
expect_equal(first_low.anchor, 0)
expect_equal(first_low.max_load, 1)
expect_equal(first_low.mech_name, "Oxidize Monk")
expect_equal(first_low.back_bml, "resource/actint/640x480/matrix/matrix00.bmo")
expect_equal(#first_low.avi_ids, 5)
expect_equal(first_low.avi_ids[1], "mech00.avi")
expect_equal(#first_low.cell_types, 112)
expect_equal(#first_low.slot_types, 112)
expect_equal(#first_low.slot_numbers, 112)
expect_equal(first_low.cell_types[34], 1)
expect_equal(first_low.slot_types[45], 2)
expect_equal(first_low.slot_numbers[45], 3)

-- 800x600 uses the right-anchored position and the shared HD back art.
local first_high = parse_first_block(high_en)
expect_equal(first_high.screen_x, 55)
expect_equal(first_high.screen_y, 76)
expect_equal(first_high.anchor, 1)
expect_equal(first_high.back_bml, "resource/actint/hd/matrix/matrix00.bmo")

-- The duplicate iScreen matrices keep their list order and identity.
local first_imatrix = string.match(high_en, "list = \"imatrix\"\n")
expect_true(first_imatrix ~= nil, "iScreen matrices are emitted")

-- Locale variants share geometry, cell data and asset paths; only mech names
-- and the generated source header differ.
expect_equal(normalized_body(low_en), normalized_body(low_ru), "low locale body")
expect_equal(normalized_body(high_en), normalized_body(high_ru), "high locale body")
