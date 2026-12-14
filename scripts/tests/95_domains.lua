-- Domain registry and migration coverage.

vangers.api.require("core/domains")

local domains = vangers.domains

test("domain registry covers the built-in rule modules", function()
	local coverage = assert(domains.coverage(domains.default))
	expect_true(coverage.total >= 20)
	expect_equal(coverage.covered, coverage.total)
	expect_equal(coverage.percent, 100)
	expect_equal(#coverage.missing, 0)
end)

test("domain registry reports missing modules", function()
	local registry = domains.new()
	assert(domains.register(registry, "present", "rules/armor"))
	assert(domains.register(registry, "missing", "rules/not_a_module"))
	local coverage = assert(domains.coverage(registry))
	expect_equal(coverage.total, 2)
	expect_equal(coverage.covered, 1)
	expect_equal(coverage.percent, 50)
	expect_equal(#coverage.missing, 1)
	expect_equal(coverage.missing[1], "missing")
end)

test("domain registry validates entries", function()
	local registry = domains.new()
	local ok, error_message = domains.register(registry, "", "rules/armor")
	expect_nil(ok)
	expect_true(type(error_message) == "string")
	ok, error_message = domains.register(registry, "x", "rules/armor", 0)
	expect_nil(ok)
	expect_true(type(error_message) == "string")
	assert(domains.register(registry, "x", "rules/armor"))
	ok, error_message = domains.register(registry, "x", "rules/weapons")
	expect_nil(ok)
	expect_true(type(error_message) == "string")
end)
