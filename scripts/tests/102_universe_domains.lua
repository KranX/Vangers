-- World state machine and generation/resource rule tests.

vangers.api.require("universe/state")
vangers.api.require("universe/generation")

local state = vangers.universe.state
local generation = vangers.universe.generation

test("world state machine covers town and passage transitions", function()
	local current = state.new("flying", "spot", { name = "Podish" })
	local next_state, err = state.apply(current, state.event.enter_town, {
		place = { name = "Podish" },
	})
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "entering")
	next_state, err = state.apply(next_state, state.event.arrive_town)
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "docked")
	next_state, err = state.apply(next_state, state.event.leave_town)
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "leaving")
	next_state, err = state.apply(next_state, state.event.leave_town)
	expect_nil(next_state)
	expect_true(err:find("invalid state transition") ~= nil, err)
end)

test("world state machine handles passages and respawn", function()
	local current = state.new("flying", "world", { name = "Fostral" })
	local next_state, err = state.apply(current, state.event.enter_passage, {
		place = { from = "Fostral", to = "Glorx" },
	})
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "in_passage")
	expect_equal(next_state.kind, "passage")
	next_state, err = state.apply(next_state, state.event.arrive_passage, {
		place = { name = "Glorx" },
	})
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "flying")
	expect_equal(next_state.place.name, "Glorx")

	next_state, err = state.apply(next_state, state.event.die)
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "dead")
	next_state, err = state.apply(next_state, state.event.enter_town)
	expect_nil(next_state)
	next_state, err = state.apply(next_state or current, state.event.respawn, {
		place = { name = "Fostral" },
	})
	-- The failed transition returned nil; respawn from the dead state is valid.
	local dead = state.new("dead", "world")
	next_state, err = state.apply(dead, state.event.respawn, { place = { name = "Fostral" } })
	expect_true(next_state ~= nil, err)
	expect_equal(next_state.status, "flying")
	expect_equal(next_state.place.name, "Fostral")
end)

test("world state machine rejects invalid kind transitions", function()
	local passage = state.new("in_passage", "passage")
	local next_state, err = state.apply(passage, state.event.enter_town)
	expect_nil(next_state)
	expect_true(err:find("invalid state transition") ~= nil, err)

	local escave = state.new("flying", "escave")
	next_state, err = state.apply(escave, state.event.enter_passage)
	expect_nil(next_state)
	expect_true(err:find("invalid state transition") ~= nil, err)

	expect_error(function()
		state.new("flying", "unknown")
	end, "unknown kind")
end)

test("world state script runs a full town round trip", function()
	local result, err = state.run(state.new("flying", "escave"), {
		{ event = "enter_town", payload = { place = { name = "Podish" } } },
		{ event = "arrive_town" },
		{ event = "leave_town" },
		{ event = "die" },
		{ event = "respawn", payload = { place = { name = "Fostral" } } },
	})
	expect_true(result ~= nil, err)
	expect_equal(result.status, "flying")
	expect_equal(result.place.name, "Fostral")
end)

test("generation places initial items by class", function()
	local all = generation.item_worlds("other", true, -1, 0, 4)
	expect_equal(#all, 4)
	expect_equal(all[1], 0)
	expect_equal(all[4], 3)

	local heavy = generation.item_worlds("heavy_weapon", false, -1, 1, 3)
	expect_equal(#heavy, 1)
	expect_equal(heavy[1], 1)

	local fixed = generation.item_worlds("device", false, 2, 0, 3)
	expect_equal(fixed[1], 2)

	local rolled = generation.item_worlds("device", false, -1, 2, 3)
	expect_equal(rolled[1], 2)

	local none = generation.item_worlds("device", false, 5, 0, 3)
	expect_equal(#none, 0)

	local lights = generation.item_worlds("light_weapon", false, -1, 0, 3)
	expect_equal(#lights, 3)
end)

test("generation selects crypt items with legacy retry loops", function()
	local sizes = { [21] = 0, [22] = 2, [23] = 2 }
	local rolls = { 1, 0, 2 }
	local index = 0
	local function next_roll()
		index = index + 1
		return rolls[index]
	end
	local ranges = {
		armo_light = { start = 20, count = 4 },
		armo_heavy = { start = 20, count = 4 },
		device = { start = 10, count = 5 },
		ammo = { start = 40, count = 5 },
	}
	local item, err = generation.crypt_item("armo_light", ranges, function(value)
		return sizes[value] or 2
	end, next_roll)
	expect_true(item ~= nil, err)
	expect_equal(item, 21)

	index = 0
	rolls = { 2, 0, 1 }
	item, err = generation.crypt_item("armo_heavy", ranges, function(value)
		return sizes[value] or 2
	end, next_roll)
	expect_true(item ~= nil, err)
	expect_equal(item, 22)

	index = 0
	rolls = { 3 }
	item = generation.crypt_item("device", ranges, function()
		return 0
	end, next_roll)
	expect_equal(item, 13)
end)

test("generation restocks resources and validates stock rolls", function()
	expect_true(generation.should_restock(true, true, true))
	expect_false(generation.should_restock(true, true, false))
	expect_false(generation.should_restock(false, true, true))
	expect_false(generation.should_restock(true, false, true))
	expect_equal(generation.stock_quantity(0), 8)
	expect_equal(generation.stock_quantity(4), 12)
	expect_error(function()
		generation.stock_quantity(5)
	end, "stock range")
	expect_equal(generation.resource_step(1, true, false), 0)
	expect_equal(generation.resource_step(2, false, true), 0)
	expect_equal(generation.resource_step(3, false, false), 0)
	expect_equal(generation.resource_step(0, false, false), 0)
end)
