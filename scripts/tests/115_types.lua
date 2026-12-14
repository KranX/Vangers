-- Read-only ext-type registry. The fixture catalog comes from GameData, so
-- these tests cover the bridge, not the C++ registry internals (script_types).

test("types expose the sealed base catalog", function()
	local types = vangers.content.types
	expect_true(types ~= nil)
	expect_true(types.sealed())
	expect_equal(types.count("item"), 2)
	expect_equal(types.count("mech"), 3)
	expect_equal(types.count("world"), 2)
	expect_equal(types.count("town"), 2)
	expect_equal(types.count("passage"), 2)
	expect_equal(types.count("bunch"), 1)
	expect_equal(types.count("music"), 10)

	local gun = types.get("item", "TEST_GUN")
	expect_true(gun ~= nil)
	expect_equal(gun.name, "base:item/TEST_GUN")
	expect_equal(gun.category, "item")
	expect_equal(gun.source, "base")
	expect_equal(gun.legacy_id, 1)
	expect_equal(gun.runtime_id, 1)
	expect_equal(types.get("item", "base:item/TEST_GUN").name, gun.name)
	expect_equal(types.get("item", "base:TEST_GUN").name, gun.name)
	expect_true(types.exists("item", "TEST_GUN"))
	expect_equal(types.legacy_id("item", "TEST_GUN"), 1)
	expect_nil(types.get("item", "MISSING"))
	expect_nil(types.legacy_id("item", "MISSING"))

	local list = types.list("item")
	expect_equal(#list, 2)
	expect_true(list[1].name < list[2].name)
end)

test("types expose stable hashes and read-only records", function()
	local types = vangers.content.types
	expect_number(types.sim_hash())
	expect_number(types.content_hash())
	expect_true(types.sim_hash() ~= 0)
	expect_true(types.content_hash() ~= 0)
	expect_equal(#types.categories(), 17)

	local model = types.get("model", "Bug")
	expect_equal(model.legacy_id, 0)

	local gun = types.get("item", "TEST_GUN")
	local ok = pcall(function()
		types.extra = 1
	end)
	expect_false(ok)
	local ok2 = pcall(function()
		gun.name = "changed"
	end)
	expect_false(ok2)
end)

test("types reject unknown categories", function()
	local ok = pcall(function()
		vangers.content.types.get("unknown", "x")
	end)
	expect_false(ok)
end)
