-- World AI message catalog from data/world_messages + ui/panels/world_messages.
-- ActInt keeps the prompt rendering; this pins the message order and language.
vangers.api.require("data/world_messages")
local world_messages = vangers.api.require("ui/panels/world_messages")

test("world messages keep the legacy message count and first entry", function()
	local flat = { world_messages.list("en") }
	expect_equal(flat[1], 52)
	expect_equal(flat[2], 0)
	expect_equal(flat[3], 3)
	expect_equal(flat[4], 90)
	expect_equal(flat[5], 175)
	expect_equal(flat[6], "Passage to Fostral in sight...")
	expect_equal(flat[9], "Spiral discharged. Passage closed!")
	expect_equal(flat[12], "No key - access denied!")
end)

test("world messages switch to Russian without changing the order", function()
	local flat = { world_messages.list("ru") }
	expect_equal(flat[1], 52)
	expect_equal(flat[6], "Виден Коридор на Фострал...")
	expect_equal(flat[9], "Спираль разряжена. Коридор закрыт!")
end)

test("world messages fall back to English for unknown languages", function()
	expect_equal(world_messages.count(), 52)
	local flat = { world_messages.decision(1, "de") }
	expect_equal(flat[1], 0)
	expect_equal(flat[2], 3)
	expect_equal(flat[3], 90)
	expect_equal(flat[4], 175)
	expect_equal(flat[5], "Passage to Fostral in sight...")
end)

test("world messages stay one line per legacy line", function()
	local data = vangers.api.require("data/world_messages")
	expect_equal(#data, 52)
	for _, message in ipairs(data) do
		expect_true(#message.lines > 0)
		for _, line in ipairs(message.lines) do
			expect_true(type(line.en) == "string" and #line.en > 0)
			expect_true(type(line.ru) == "string" and #line.ru > 0)
		end
	end
end)
