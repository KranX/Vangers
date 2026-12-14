-- Generated HUD indicator schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static aIndData fields; values, colors and value pointers stay
-- runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/hud_indicators/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.indicators, 4, name .. " indicator count")

	local indicators = {}
	for _, indicator in ipairs(data.indicators) do
		expect_nil(indicators[indicator.id], name .. " duplicate indicator " .. indicator.id)
		indicators[indicator.id] = indicator
	end
	return indicators
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

local expected_ids = { 3, 7, 6, 2 }
for _, indicators in ipairs({ low_en, low_ru, high_en, high_ru }) do
	for index, id in ipairs(expected_ids) do
		local indicator = indicators[id]
		expect_true(indicator ~= nil, "indicator " .. id)
		expect_equal(indicator.id, id, "indicator order " .. index)
		expect_equal(indicator.flags, 0)
	end

	-- LOAD is the only barrel indicator; the others are clocks.
	expect_equal(indicators[3].type, 2)
	expect_equal(indicators[3].corner, 3)
	expect_equal(indicators[7].type, 1)
	expect_equal(indicators[7].corner, 4)
	expect_equal(indicators[6].type, 1)
	expect_equal(indicators[6].corner, 2)
	expect_equal(indicators[2].type, 1)
	expect_equal(indicators[2].corner, 1)
	expect_equal(indicators[2].num_values, 2)

	expect_equal(indicators[3].num_values, 1)
	expect_equal(indicators[7].num_values, 1)
	expect_equal(indicators[6].num_values, 1)
end

-- Both resolutions share the same static indicator data.
for _, id in ipairs(expected_ids) do
	expect_equal(low_en[id].type, high_en[id].type, "type " .. id)
	expect_equal(low_en[id].corner, high_en[id].corner, "corner " .. id)
	expect_equal(low_en[id].num_values, high_en[id].num_values, "num_values " .. id)
end

-- The 640x480 source keeps small offsets; 800x600 positions from the IBS corner.
expect_equal(low_en[3].x, 12)
expect_equal(low_en[3].y, 5)
expect_equal(low_en[7].x, -2)
expect_equal(low_en[7].y, 4)
expect_equal(low_en[6].x, 0)
expect_equal(low_en[6].y, 2)
expect_equal(low_en[2].x, 12)
expect_equal(low_en[2].y, 6)
for _, id in ipairs(expected_ids) do
	expect_equal(high_en[id].x, 0, "high x " .. id)
	expect_equal(high_en[id].y, 0, "high y " .. id)
end

-- Prompts stay localized.
expect_equal(low_en[3].prompt, "Inventory Charge")
expect_equal(low_en[7].prompt, "Spiral Energy")
expect_equal(low_en[6].prompt, "Device Energy")
expect_equal(low_en[2].prompt, "Energy Shield/Armor")

expect_equal(low_ru[3].prompt, "Загрузка трюма")
expect_equal(low_ru[7].prompt, "Заряд Спирали")
expect_equal(low_ru[6].prompt, "Ресурс прибора")
expect_equal(low_ru[2].prompt, "Энергия/Броня")
