-- Generated HUD button schema checks (UI-14).
--
-- The four variants are generated from the pinned aci_low/aci_low2/aci_hi/
-- aci_hi2 sources with the dev-only vangers_ui_content_ir tool. These checks
-- pin the static aButton fields and the BML frame header; frame buffers, scan
-- keys and the pressed/animation counters stay runtime state.
vangers.api.require("data/toml")

local function load_variant(name)
	local source = vangers.api.require("data/actint/hud_buttons/" .. name)
	expect_true(type(source) == "string", name .. " must return TOML text")
	local data = vangers.content.toml.parse(source)
	expect_equal(#data.buttons, 4, name .. " button count")

	local by_key = {}
	for _, button in ipairs(data.buttons) do
		by_key[button.list .. ":" .. button.id] = button
	end
	return by_key
end

local low_en = load_variant("low_en")
local low_ru = load_variant("low_ru")
local high_en = load_variant("high_en")
local high_ru = load_variant("high_ru")

-- 640x480 keeps absolute coordinates and the small frame sequences.
local int_low = low_en["int:3"]
expect_equal(int_low.type, 0)
expect_equal(int_low.x, 586)
expect_equal(int_low.y, 431)
expect_equal(int_low.anchor, 0)
expect_equal(int_low.control, 12)
expect_equal(int_low.flags, 32)
expect_equal(int_low.action, "change_mode")
expect_equal(int_low.event, 0)
expect_equal(int_low.active, 0)
expect_equal(int_low.prompt, "Inventory ON/OFF")
expect_equal(int_low.fname, "resource/actint/640x480/buttons/int_bt0.bml")
expect_equal(int_low.frame_w, 54)
expect_equal(int_low.frame_h, 49)
expect_equal(int_low.frames, 4)

local inf_low = low_en["inf:5"]
expect_equal(inf_low.type, 2)
expect_equal(inf_low.x, 497)
expect_equal(inf_low.y, 424)
expect_equal(inf_low.control, 13)
expect_equal(inf_low.action, "try_enter")
expect_equal(inf_low.prompt, "Open...")
expect_equal(inf_low.frame_w, 51)
expect_equal(inf_low.frame_h, 54)

-- The two pickup buttons are the inventory-mode pair.
local weapon_low = low_en["inv:2001"]
expect_equal(weapon_low.type, 1)
expect_equal(weapon_low.x, 333)
expect_equal(weapon_low.y, 5)
expect_equal(weapon_low.action, "set_weapon_pickup")
expect_equal(weapon_low.prompt, "Pick-up weapons ON")
expect_equal(weapon_low.frame_w, 40)
expect_equal(weapon_low.frame_h, 52)

local item_low = low_en["inv:2002"]
expect_equal(item_low.x, 567)
expect_equal(item_low.y, 15)
expect_equal(item_low.action, "set_item_pickup")
expect_equal(item_low.prompt, "Pick-up items ON")
expect_equal(item_low.frame_w, 41)
expect_equal(item_low.frame_h, 41)

-- 800x600 uses right/bottom anchors and the scaled frame sequences.
local int_high = high_en["int:3"]
expect_equal(int_high.x, 0)
expect_equal(int_high.y, 0)
expect_equal(int_high.anchor, 3)
expect_equal(int_high.frame_w, 74)
expect_equal(int_high.frame_h, 67)

local inf_high = high_en["inf:5"]
expect_equal(inf_high.x, 102)
expect_equal(inf_high.y, 3)
expect_equal(inf_high.anchor, 3)
expect_equal(inf_high.frame_w, 64)
expect_equal(inf_high.frame_h, 67)

local weapon_high = high_en["inv:2001"]
expect_equal(weapon_high.x, 334)
expect_equal(weapon_high.y, 4)
expect_equal(weapon_high.anchor, 1)
expect_equal(weapon_high.frame_w, 53)
expect_equal(weapon_high.frame_h, 62)

local item_high = high_en["inv:2002"]
expect_equal(item_high.x, 38)
expect_equal(item_high.y, 18)
expect_equal(item_high.anchor, 1)
expect_equal(item_high.frame_w, 56)
expect_equal(item_high.frame_h, 54)

-- Geometry, actions and frame data are locale-independent; only prompts differ.
for _, key in ipairs({ "int:3", "inv:2001", "inv:2002", "inf:5" }) do
	for _, field in ipairs({
		"type",
		"x",
		"y",
		"anchor",
		"control",
		"flags",
		"action",
		"event",
		"active",
		"fname",
		"frame_w",
		"frame_h",
		"frames",
	}) do
		expect_equal(low_en[key][field], low_ru[key][field], "low " .. key .. " " .. field)
		expect_equal(high_en[key][field], high_ru[key][field], "high " .. key .. " " .. field)
	end
end
expect_true(low_en["int:3"].prompt ~= low_ru["int:3"].prompt, "localized int prompt")
expect_true(high_en["inf:5"].prompt ~= high_ru["inf:5"].prompt, "localized inf prompt")
