-- Lua content pack, text catalog and TOML parser tests.

vangers.api.require("data/toml")
vangers.api.require("data/content")
vangers.api.require("data/text")

local content = vangers.content
local text = vangers.content.text

local function sample_pack(suffix)
	suffix = suffix or ""
	return {
		worlds = {
			{ name = "TestWorld" .. suffix, x_power = 10, y_power = 11 },
		},
		towns = {
			{
				name = "TestTown" .. suffix,
				world = "TestWorld" .. suffix,
				kind = "spot",
				x = 10,
				y = 20,
			},
		},
		items = {
			{
				name = "TEST_PACK_ITEM" .. suffix,
				type = 500 + #suffix,
				size = 1,
				count = 2,
				steeler_full = 3,
				steeler_empty = 1,
				param1 = 7,
				param2 = 9,
			},
		},
		mechs = {
			{
				name = "TestMech" .. suffix,
				type = 70 + #suffix,
				price = 100,
				sell_price = 40,
				box = { 1, 2, 3, 4 },
				max_armor = 50,
				max_energy = 60,
				max_speed = 70,
			},
		},
		quests = {
			{
				name = "TestQuest" .. suffix,
				title = "Test Quest",
				giver = "TestTown" .. suffix,
				reward_credits = 25,
				stages = { "Find the thing", "Bring it back" },
			},
		},
		screens = {
			{
				name = "TestScreen" .. suffix,
				layout = "ui/layouts/main_menu",
				title_key = "menu.title",
			},
		},
	}
end

test("content text and toml expose the loaded modules", function()
	expect_true(content.text == vangers.content.text)
	expect_true(content.toml == vangers.content.toml)
	expect_true(content.text == vangers.content.text)
	expect_true(content.toml == vangers.content.toml)
	local parsed = content.toml.parse("[section]\nvalue = 3\n")
	expect_equal(parsed.section.value, 3)
	local catalog = content.text.from_toml('[strings]\nturret.label = "Turret"\n')
	expect_equal(content.text.get(catalog, "turret.label"), "Turret")
end)

test("content pack validates and registers every domain", function()
	content.clear()
	local valid, err = content.validate(sample_pack())
	expect_true(valid, err)
	local registered, register_err = content.register(sample_pack())
	expect_true(registered, register_err)
	expect_equal(content.count("item"), 1)
	expect_equal(content.count("mech"), 1)
	expect_equal(content.count("world"), 1)
	expect_equal(content.count("town"), 1)
	expect_equal(content.count("quest"), 1)
	expect_equal(content.count("screen"), 1)
	expect_equal(content.find("item", "TEST_PACK_ITEM").param2, 9)
	expect_equal(content.find("quest", "TestQuest").stages[2], "Bring it back")
	-- Returned entries are copies, so scripts cannot mutate the registry.
	content.find("item", "TEST_PACK_ITEM").param2 = 0
	expect_equal(content.find("item", "TEST_PACK_ITEM").param2, 9)
end)

test("content pack rejects duplicates and unknown references", function()
	local duplicate = sample_pack()
	duplicate.items[2] = duplicate.items[1]
	local valid, err = content.validate(duplicate)
	expect_nil(valid)
	expect_true(err:find("duplicate") ~= nil, err)

	local unknown = sample_pack()
	unknown.towns[1].world = "MissingWorld"
	valid, err = content.validate(unknown)
	expect_nil(valid)
	expect_true(err:find("unknown world") ~= nil, err)

	local bad_mech = sample_pack()
	bad_mech.mechs[1].box = { 1, 2, 3 }
	valid, err = content.validate(bad_mech)
	expect_nil(valid)
	expect_true(err:find("4 entries") ~= nil, err)

	local duplicate_type = sample_pack()
	duplicate_type.items[2] = {
		name = "SECOND_ITEM",
		type = duplicate_type.items[1].type,
		size = 0,
		count = 1,
	}
	valid, err = content.validate(duplicate_type)
	expect_nil(valid)
	expect_true(err:find("duplicates") ~= nil, err)

	local unknown_section = sample_pack()
	unknown_section.vehicles = {}
	valid, err = content.validate(unknown_section)
	expect_nil(valid)
	expect_true(err:find("unknown content section") ~= nil, err)
end)

test("content pack rejects duplicate registry names", function()
	content.clear()
	local first, err = content.register(sample_pack("2"))
	expect_true(first, err)
	local second, second_err = content.register(sample_pack("2"))
	expect_nil(second)
	expect_true(second_err:find("duplicate") ~= nil, second_err)
end)

test("content pack loads from TOML definitions", function()
	local pack = vangers.content.from_toml([=[
[[worlds]]
name = "TomlWorld"
x_power = 9
y_power = 10

[[towns]]
name = "TomlTown"
world = "TomlWorld"
kind = "escave"
x = 1
y = 2

[[items]]
name = "TOML_ITEM"
type = 777
size = 2
count = 1

[[quests]]
name = "TomlQuest"
title = "Toml Quest"
giver = "TomlTown"
stages = ["start", "finish"]

[[screens]]
name = "TomlScreen"
layout = "ui/layouts/main_menu"
]=])
	local valid, err = content.validate(pack)
	expect_true(valid, err)
	expect_equal(pack.items[1].name, "TOML_ITEM")
	expect_equal(pack.towns[1].kind, "escave")
	expect_equal(pack.quests[1].stages[2], "finish")
end)

test("toml parser reads sections, arrays and comments", function()
	local parsed = vangers.content.toml.parse([=[
# comment
name = "screen"
width = 640
visible = true
tags = ["a", "b"]
[[widgets]]
id = "one"
x = 1
[[widgets]]
id = "two"
x = 2
]=])
	expect_equal(parsed.name, "screen")
	expect_equal(parsed.width, 640)
	expect_true(parsed.visible)
	expect_equal(#parsed.tags, 2)
	expect_equal(parsed.tags[2], "b")
	expect_equal(#parsed.widgets, 2)
	expect_equal(parsed.widgets[2].id, "two")
end)

test("toml parser rejects malformed input", function()
	expect_error(function()
		vangers.content.toml.parse("name = 1\nname = 2\n")
	end, "duplicate key")
	expect_error(function()
		vangers.content.toml.parse("name = [1, 2\n")
	end, "unterminated array")
	expect_error(function()
		vangers.content.toml.parse("name without equals\n")
	end, "missing equals")
	expect_error(function()
		vangers.content.toml.parse("name = \"unterminated\n")
	end, "unterminated string")
end)

test("text catalog falls back and formats placeholders", function()
	local catalog = text.new("en", {
		menu = "Menu",
		greeting = "Hello, $(name)!",
		score = "Score: {value}",
	}, {
		menu = "Menyu",
		missing = "Fallback",
	})
	expect_equal(text.get(catalog, "menu"), "Menu")
	expect_equal(text.get(catalog, "missing"), "Fallback")
	expect_equal(text.get(catalog, "greeting", { name = "Vanger" }), "Hello, Vanger!")
	expect_equal(text.get(catalog, "score", { value = 10 }), "Score: 10")
	expect_nil(text.get(catalog, "absent"))
	expect_true(text.has(catalog, "missing"))
	expect_false(text.has(catalog, "absent"))
	local value, err = text.format(catalog, "absent")
	expect_nil(value)
	expect_true(err:find("missing text key") ~= nil, err)
	expect_error(function()
		text.get(catalog, "greeting", {})
	end, "missing placeholder")
end)

test("text catalog loads from TOML", function()
	local catalog = vangers.content.text.from_toml([=[
language = "ru"
[strings]
title = "Вангеры"
greeting = "Привет, $(name)!"
]=])
	expect_equal(catalog.language, "ru")
	expect_equal(vangers.content.text.get(catalog, "title"), "Вангеры")
	expect_equal(vangers.content.text.get(catalog, "greeting", { name = "Тест" }), "Привет, Тест!")
end)

test("text catalog merges languages and keeps missing keys visible", function()
	local base = text.new("en", { a = "A", b = "B" })
	local overlay = text.new("ru", { b = "B2", c = "C" }, { a = "A-fallback" })
	local merged = text.merge(base, overlay)
	expect_equal(merged.language, "ru")
	expect_equal(text.get(merged, "a"), "A")
	expect_equal(text.get(merged, "b"), "B2")
	expect_equal(text.get(merged, "c"), "C")
	expect_equal(text.phrase(merged, "missing", nil, true), "missing")
	expect_nil(text.phrase(merged, "missing"))
end)
