-- Generated ActInt item/mech parameter schema checks (UI-14).
--
-- The file is generated from the legacy actint/item_prm.inc and
-- actint/mech_prm.inc sources with the dev-only vangers_ui_content_ir tool.
-- These checks pin the item ids, mech types and the fixed parameter slots that
-- the ActInt shop/inventory panels read through pData.
vangers.api.require("data/toml")

local source = vangers.api.require("data/actint/parameters")
expect_true(type(source) == "string", "ActInt parameters must return TOML text")
local data = vangers.content.toml.parse(source)

expect_equal(#data.items, 16)
expect_equal(#data.mechs, 24)

-- Item slots: weapons [damage, load, shots/sec, range]; ammo [damage, in_pack];
-- devices [working_time]. The last slot stays empty for every item today.
local items = {}
for _, item in ipairs(data.items) do
	expect_number(item.id)
	expect_equal(#item.params, 5, "item " .. item.id .. " params")
	expect_nil(items[item.id], "duplicate item " .. item.id)
	items[item.id] = item
end

expect_equal(items[1].params[1], "5")
expect_equal(items[1].params[2], "50")
expect_equal(items[1].params[3], "3")
expect_equal(items[1].params[4], "30")
expect_equal(items[1].params[5], "")

-- A non-numeric load is a real authored value, not a parsing accident.
expect_equal(items[7].params[2], "N/A")

-- Fractional shots/sec survive the source -> TOML -> text round trip.
expect_equal(items[8].params[3], "0.25")

expect_equal(items[11].params[1], "30")
expect_equal(items[11].params[2], "5")

expect_equal(items[14].params[1], "1000")
expect_equal(items[16].params[1], "3000")
expect_equal(items[18].params[1], "5000")

-- Mech slots: [energy_shield, restoring_speed, mechanic_armor, velocity,
-- spiral_capacity, air_reserve]; the seventh slot stays empty.
local mechs = {}
for _, mech in ipairs(data.mechs) do
	expect_number(mech.type)
	expect_equal(#mech.params, 7, "mech " .. mech.type .. " params")
	expect_nil(mechs[mech.type], "duplicate mech type " .. mech.type)
	mechs[mech.type] = mech
end

expect_equal(mechs[0].params[1], "120")
expect_equal(mechs[0].params[2], "4")
expect_equal(mechs[0].params[3], "90")
expect_equal(mechs[0].params[4], "8")
expect_equal(mechs[0].params[5], "2")
expect_equal(mechs[0].params[6], "250")

-- Matrix types are not sequential: the constructor mechs use CONSTR* + 3.
expect_equal(mechs[22].params[1], "250")
expect_equal(mechs[26].params[1], "500")
expect_equal(mechs[30].params[1], "200")
expect_equal(mechs[34].params[1], "200")
expect_equal(mechs[38].params[6], "1000")
