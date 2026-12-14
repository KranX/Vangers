-- Universe state and shop rule domains.

vangers.api.require("universe/bunch")
vangers.api.require("universe/dolly")
vangers.api.require("universe/fly_farmer")
vangers.api.require("universe/quests")
vangers.api.require("universe/shop")
vangers.api.require("universe/vanger")
vangers.api.require("universe/world")
vangers.api.require("universe/world_items")

local bunch = vangers.universe.bunch
local dolly = vangers.universe.dolly
local fly_farmer = vangers.universe.fly_farmer
local quests = vangers.universe.quests
local shop = vangers.universe.shop
local vanger = vangers.universe.vanger
local world = vangers.universe.world
local world_items = vangers.universe.world_items

test("universe.shop stock and poponka helpers", function()
	expect_equal(shop.stock_quantity(3), 11)
	expect_equal(shop.poponka_quantity(5), 4)
	expect_equal(shop.poponka_quantity(0), 0)
	expect_equal(shop.next_poponka_index(0, 99, 5), 1)
	expect_equal(shop.next_poponka_index(4, 99, 5), 0)
	expect_equal(shop.clamp_buy_counter(10, 3, 6), 6)
	expect_true(shop.weapon_restock(true, true, true))
	expect_false(shop.weapon_restock(true, false, true))
	expect_equal(shop.ammo_restock_count(6), 10)
end)

test("universe.bunch stage rotation and locks", function()
	expect_equal(bunch.next_stage(0, 4, {}), 1)
	expect_equal(bunch.next_stage(3, 4, {}), 0)
	expect_nil(bunch.next_stage(0, 0, {}))
	expect_equal(bunch.previous_stage(0, 4, {}), 3)
	expect_true(bunch.cult_town_matches(true, true, true, false))
	expect_false(bunch.cult_town_matches(false, true, true, true))
	expect_true(bunch.game_soon_matches(true, true, false, false, true))
	expect_false(bunch.game_soon_matches(false, true, false, false, true))
	expect_true(bunch.validate_dolly_indices(0, { 1, 2, 3 }))
	expect_false(bunch.validate_dolly_indices(0, { 2, 3, 4 }))
	local start = bunch.plan_harvest_start(true, false)
	expect_true(start.end_harvest)
	expect_equal(start.score_base, 3)
	expect_equal(start.score_range, 5)
	expect_equal(bunch.race_wait_ticks(100, 50), 150)
end)

test("universe.quests counters and rewards", function()
	local next_count, done = quests.advance(2, 5, 2)
	expect_equal(next_count, 4)
	expect_false(done)
	next_count, done = quests.advance(4, 5, 2)
	expect_equal(next_count, 0)
	expect_true(done)
	expect_true(quests.delivery_complete(
		quests.delivery_mode.all,
		{ 2, 1 },
		{ 2, 1 }
	))
	expect_false(quests.delivery_complete(
		quests.delivery_mode.all,
		{ 2, 0 },
		{ 2, 1 }
	))
	expect_equal(quests.tabu_sale_luck(-5), 0)
	expect_equal(quests.tabu_sale_luck(5), 5)
	expect_equal(quests.mark(2, 3), 2 | (3 << 16))
	expect_equal(quests.harvest_goods(10, 2), 20)
	expect_equal(quests.harvest_reward(3), 30)
	expect_equal(quests.race_credits(4, 100), 300)
	expect_equal(quests.good_price_coefficient(0), 1)
	expect_equal(quests.good_price_coefficient(7), 3)
end)

test("universe.vanger event and shop gates", function()
	local plan = vanger.jump_color(1, true, vanger.shape.bunch_slave)
	expect_true(plan.reassign)
	expect_equal(plan.color, 3)
	expect_equal(plan.shape, vanger.shape.ranger)

	plan = vanger.jump_color(4, true, vanger.shape.bunch_slave)
	expect_false(plan.reassign)
	expect_equal(plan.color, 4)

	expect_true(vanger.can_shift_orders(false, false))
	expect_false(vanger.can_shift_orders(true, false))
	expect_true(vanger.should_refresh_shop_goods(false))
	expect_false(vanger.should_refresh_shop_goods(true))
	expect_true(vanger.destroy_counts_as_kill(1))
	expect_false(vanger.destroy_counts_as_kill(0))
	expect_equal(
		vanger.plan_emu_quant(true, true, false, false),
		vanger.emu_quant_action.step
	)
	expect_equal(
		vanger.plan_emu_quant(false, true, false, false),
		vanger.emu_quant_action.none
	)
	expect_true(vanger.can_offer_real_hunter(false, false))
	expect_false(vanger.can_offer_real_hunter(true, false))
end)

test("universe.world passenger and mech gates", function()
	expect_equal(world.passenger_wait(0, false, false), 0)
	expect_equal(world.passenger_wait(1, true, false), 0)
	expect_equal(world.passenger_wait(2, false, false), 3)
	expect_true(world.mech_usable_for_quest(3, 2, 5))
	expect_false(world.mech_usable_for_quest(8, 2, 5))
	expect_true(world.should_release_boorawchick(1, 4, 4))
	expect_false(world.should_release_boorawchick(2, 4, 4))
end)

test("universe.world_items counts", function()
	expect_equal(world_items.resolve_count(true, false, false, 10), 0)
	expect_equal(world_items.resolve_count(false, false, false, 0), 0)
	expect_true(world_items.at_escave(2, 4))
	expect_false(world_items.at_escave(1, 4))
end)

test("universe.dolly movement decisions", function()
	expect_equal(dolly.decide_quant(0), dolly.quant_mode.move)
	expect_equal(dolly.decide_quant(1), dolly.quant_mode.idle)
	expect_equal(dolly.decide_quant(3), dolly.quant_mode.abort)
	expect_equal(dolly.decide_target(false, 0, 5), dolly.target_mode.wander)
	expect_equal(dolly.decide_target(true, 100, 5), dolly.target_mode.wander)
	expect_equal(dolly.decide_target(true, 4, 5), dolly.target_mode.catch)
	expect_equal(dolly.decide_target(true, 20, 5), dolly.target_mode.approach)
end)

test("universe.fly_farmer corn and quant", function()
	expect_equal(fly_farmer.corn_stack(0, 0), 1)
	expect_equal(fly_farmer.corn_stack(10, 5), 10)
	local plan = fly_farmer.decide_quant(true, false, true, true, true)
	expect_true(plan.grow_corn)
	expect_true(plan.remove_target)
end)
