-- Native ActInt tutorial prompts. The C++ prompt bridge asks this module for
-- the catalog key by the original button/indicator id; the text lives in the
-- shared EN/RU catalog.
vangers.api.require("ui/text")
local prompts = vangers.api.require("ui/panels/tutorial_prompts")
local text = vangers.ui.text

local expected = {
	[83] = "tutorial.inventory",
	[5] = "tutorial.open",
	[2001] = "tutorial.pickup_weapons",
	[2002] = "tutorial.pickup_items",
	[2] = "tutorial.energy",
	[3] = "tutorial.load",
	[6] = "tutorial.device",
	[7] = "tutorial.spiral",
}

test("tutorial prompt ids map to catalog keys", function()
	for id, key in pairs(expected) do
		expect_equal(prompts.key(id), key)
	end
	expect_nil(prompts.key(999))
end)

test("tutorial prompt keys exist in both catalogs", function()
	for _, language in ipairs({ "en", "ru" }) do
		text.select(language)
		for id, key in pairs(expected) do
			local value = vangers.content.text.get(text, key)
			expect_true(type(value) == "string" and #value > 0, tostring(id) .. ": " .. key)
		end
	end
	text.select("en")
end)
