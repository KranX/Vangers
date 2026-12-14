-- Runtime, save and diagnostics rule domains.

vangers.api.require("core/events")
vangers.api.require("core/diagnostics")
vangers.api.require("core/save_schema")
vangers.api.require("core/commands")

local events = vangers.events
local diagnostics = vangers.diagnostics
local save = vangers.save
local commands = vangers.commands

test("core.events describes and validates known events", function()
	expect_true(events.is_known("trade.bought"))
	expect_false(events.is_known("missing.event"))
	local description = events.describe("trade.bought")
	expect_table(description)
	expect_true(events.validate("trade.bought", {
		type = "trade.bought",
		actor_id = 1,
		item = "RUBBOX",
		count = 1,
		applied = true,
		error = "",
	}))
end)

test("core.events rejects an unknown or incomplete event", function()
	local ok, err = events.validate("missing.event", {})
	expect_nil(ok)
	expect_true(type(err) == "string")
	ok, err = events.validate("trade.bought", { type = "trade.bought" })
	expect_nil(ok)
	expect_true(type(err) == "string")
end)

test("core.save_schema applies a migration", function()
	local key = "lua_test_schema"
	save.schema(key, 2)
	save.migrate(key, 1, function(value)
		return value + 10
	end)
	save.set_versioned(key, 1, 5)
	expect_equal(save.version(key), 1)
	local value, version = save.get_versioned(key, 2, 0)
	expect_equal(value, 15)
	expect_equal(version, 2)
	expect_equal(save.version(key), 1)
end)

test("core.save_schema rejects a future target version", function()
	local key = "lua_test_future"
	save.schema(key, 2)
	save.set_versioned(key, 2, "new")
	expect_error(function()
		save.get_versioned(key, 1, 0)
	end, "future schema")
end)

test("core.diagnostics collects counters and metrics", function()
	diagnostics.reset()
	diagnostics.counter("lua_tests", 2)
	diagnostics.counter("lua_tests", 3)
	diagnostics.metric("lua_tests.value", 42)
	local snapshot = diagnostics.snapshot()
	expect_equal(snapshot.counters.lua_tests, 5)
	expect_equal(snapshot.metrics["lua_tests.value"], 42)
end)

test("core.commands validates a batch before flushing", function()
	local submitted = {}
	local backend = {
		add_item = function(actor_id, item, count)
			submitted[#submitted + 1] = {
				actor_id = actor_id,
				item = item,
				count = count,
			}
			return true
		end,
	}
	local queue = commands.new(backend)
	expect_true(commands.is_known("add_item"))
	expect_false(commands.is_known("missing_command"))
	expect_true(queue:add_item(1, "RUBBOX", 1))
	expect_equal(queue:size(), 1)
	local results = queue:flush()
	expect_table(results)
	expect_equal(results[1].type, "add_item")
	expect_true(results[1].applied)
	expect_equal(#submitted, 1)
	expect_equal(submitted[1].item, "RUBBOX")
end)

test("core.commands rejects invalid payloads synchronously", function()
	local backend = {
		add_item = function()
			return true
		end,
	}
	local queue = commands.new(backend)
	local ok = queue:add_item(1, "", 1)
	expect_false(ok, "empty item")
	ok = queue:add_item(1, "RUBBOX", 0)
	expect_false(ok, "zero count")
	expect_equal(queue:size(), 0)
	local fields, err = commands.validate("move", 1, 10, 20)
	expect_table(fields)
	expect_nil(err)
	fields, err = commands.validate("move", 1, 10)
	expect_nil(fields)
	expect_true(type(err) == "string")
end)
