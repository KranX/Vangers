-- Server-ready command/event validation.

vangers.api.require("net/validate")

local validate = vangers.net.validate

test("net validation accepts valid commands", function()
	local fields, error_message = validate.command("add_item", 1, "RUBBOX", 2)
	expect_table(fields)
	expect_nil(error_message)
	expect_equal(fields.actor_id, 1)
	expect_equal(fields.item, "RUBBOX")
	expect_equal(fields.count, 2)

	local batch, batch_error = validate.batch({
		{ type = "move", args = { 1, 10, 20 } },
		{ type = "set_energy", args = { 1, 100 } },
	})
	expect_table(batch)
	expect_nil(batch_error)
	expect_equal(#batch, 2)
	expect_equal(batch[1].x, 10)
end)

test("net validation rejects invalid commands", function()
	local fields, error_message = validate.command("add_item", 1, "", 2)
	expect_nil(fields)
	expect_true(type(error_message) == "string")
	fields, error_message = validate.command("missing", 1)
	expect_nil(fields)
	expect_true(type(error_message) == "string")
	local batch, batch_error = validate.batch({
		{ type = "move", args = { 1, 10 } },
	})
	expect_nil(batch)
	expect_true(type(batch_error) == "string")
end)

test("net validation accepts valid events", function()
	local payload = {
		type = "trade.bought",
		actor_id = 1,
		item = "RUBBOX",
		count = 1,
		applied = true,
		error = "",
	}
	expect_equal(validate.event("trade.bought", payload), payload)
	local validated, error_message = validate.event("missing", payload)
	expect_nil(validated)
	expect_true(type(error_message) == "string")
end)
