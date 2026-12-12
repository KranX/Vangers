-- Shop assortment helpers shared by headless generators and UI scripts.
-- The legacy escave/spot loops stock every Poponka bottle except the reserved
-- id; full live assortment generation still runs in uvs.
vangers.universe = vangers.universe or {}
local shop = vangers.universe.shop or {}
vangers.universe.shop = shop

-- Legacy stock roll: 4 + RND(5) + 4.
function shop.stock_quantity(random_offset)
	assert(
		math.type(random_offset) == "integer",
		"stock random offset must be an integer"
	)
	return 4 + random_offset + 4
end

function shop.poponka_quantity(poponka_max)
	assert(math.type(poponka_max) == "integer", "poponka max must be an integer")
	return poponka_max > 0 and poponka_max - 1 or 0
end

function shop.next_poponka_index(index, skip, poponka_max)
	assert(math.type(index) == "integer", "poponka index must be an integer")
	assert(math.type(skip) == "integer", "poponka skip must be an integer")
	assert(math.type(poponka_max) == "integer", "poponka max must be an integer")
	if poponka_max <= 0 then
		return 0
	end
	index = index + 1
	if index == skip then
		index = index + 1
	end
	if index >= poponka_max then
		index = 0
	end
	return index
end

-- uvsVanger::get_shop buy counter after collecting goods.
function shop.clamp_buy_counter(buy, count, quantity)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(count) == "integer", "count must be an integer")
	assert(math.type(quantity) == "integer", "quantity must be an integer")
	local next_value = buy - count
	if next_value > quantity then
		return quantity
	end
	return next_value
end

-- Draws a random bottle id, re-rolling while it equals the reserved skip id.
function shop.select_random_poponka(rolls, skip)
	assert(type(rolls) == "table", "rolls must be a table")
	assert(math.type(skip) == "integer", "skip must be an integer")
	local index = 1
	local value = rolls[index]
	index = index + 1
	while value == skip do
		value = rolls[index]
		index = index + 1
	end
	return value
end

-- Expands per-trade-item quantities into item entries. param1 receives the
-- world index in the high word; poponka entries get sequential param2 values,
-- skipping the reserved bottle id. Requests are `{type=..., count=...,
-- poponka=...}`; non-poponka entries use param2 = -1 to preserve the item
-- table default.
function shop.build_stock_plan(requests, world_index, poponka_max, poponka_id)
	assert(type(requests) == "table", "requests must be a table")
	assert(math.type(world_index) == "integer", "world index must be an integer")
	assert(math.type(poponka_max) == "integer", "poponka max must be an integer")
	assert(math.type(poponka_id) == "integer", "poponka id must be an integer")

	local plan = {}
	for _, request in ipairs(requests) do
		assert(math.type(request.type) == "integer", "request type must be an integer")
		assert(math.type(request.count) == "integer", "request count must be an integer")
		assert(
			request.poponka == nil or type(request.poponka) == "boolean",
			"request poponka must be a boolean"
		)
		local bottle = 0
		for _ = 1, request.count do
			plan[#plan + 1] = {
				type = request.type,
				param1 = world_index * 65536,
				param2 = request.poponka and bottle or -1,
			}
			if request.poponka then
				bottle = shop.next_poponka_index(bottle, poponka_id, poponka_max)
			end
		end
	end
	return plan
end

-- Tabutask offers need a non-network game and more than one "may tabu" point.
-- Points are the world-specific delivery totals; all_items is the debug build.
function shop.may_tabu(
	world,
	nymbos_total,
	phlegma_total,
	heroin_total,
	shrub_total,
	poponka_total,
	toxick_total,
	all_items,
	network
)
	assert(math.type(world) == "integer", "world must be an integer")
	assert(type(all_items) == "boolean", "all_items must be a boolean")
	assert(type(network) == "boolean", "network must be a boolean")
	if network then
		return false
	end
	local may_tabu = all_items and 2 or 0
	if world == 0 then
		may_tabu = may_tabu + nymbos_total + phlegma_total
	elseif world == 1 then
		may_tabu = may_tabu + heroin_total + shrub_total
	elseif world == 2 then
		may_tabu = may_tabu + poponka_total + toxick_total
	end
	return may_tabu > 1
end

-- First pass starts at task_id + roll, then the whole range is retried.
-- `is_available` is called with a zero-based/legacy task index.
function shop.find_tabu_task(task_id, task_count, roll, is_available)
	assert(math.type(task_id) == "integer", "task_id must be an integer")
	assert(math.type(task_count) == "integer", "task_count must be an integer")
	assert(math.type(roll) == "integer", "roll must be an integer")
	assert(type(is_available) == "function", "is_available must be a function")
	if task_count <= 0 then
		return nil
	end
	local offset = roll % task_count
	if offset < 0 then
		offset = offset + task_count
	end
	local last = task_id + task_count - 1
	for i = task_id + offset, last do
		if is_available(i) then
			return i
		end
	end
	for i = task_id, last do
		if is_available(i) then
			return i
		end
	end
	return nil
end

-- The passenger item is offered once: after a completed tabutask or in the
-- ALL_ITEM_IN_SHOP debug build.
function shop.may_passenger(all_items, tabu_task_good, passenger_wait)
	assert(type(all_items) == "boolean", "all_items must be a boolean")
	assert(math.type(tabu_task_good) == "integer", "tabu_task_good must be an integer")
	assert(type(passenger_wait) == "boolean", "passenger_wait must be a boolean")
	if passenger_wait then
		return false
	end
	return all_items or tabu_task_good > 0
end

shop.item_status = {
	artifact = 1,
	weapon = 2,
	device = 3,
	ammo = 4,
	goods = 5,
	thing = 6,
	treasure = 7,
	mechos_part = 8,
}

local function trunc_div(value, divisor)
	if value >= 0 then
		return math.floor(value / divisor)
	end
	return math.ceil(value / divisor)
end

-- Item price after the per-status coefficient and the single-player dominance
-- adjustment. `param2` must already be the effective prepared parameter.
function shop.item_price(input)
	assert(type(input) == "table", "price input must be a table")
	local buy = assert(input.base_buy, "base_buy is required")
	local sell = assert(input.base_sell, "base_sell is required")
	local status = assert(input.status, "status is required")
	local param2 = assert(input.param2, "param2 is required")
	local terminator = input.terminator == true
	local dead_world = input.dead_world == true
	local network = input.network == true
	local cq = input.cq or 1
	local mq = input.mq or 1
	local coefficient = input.goods_coefficient or 0
	local dominance = input.dominance or 0
	local add_dominance = input.add_dominance or 0

	if mq <= 0 then
		mq = 1
	end

	if status == shop.item_status.weapon or status == shop.item_status.device then
		if terminator then
			buy = buy * param2
			sell = sell * param2
		end
		buy = math.floor((buy * 1.5 * cq + buy * (mq - cq)) / mq)
		sell = math.floor((sell * cq + sell * 0.5 * (mq - cq)) / mq)
	elseif status == shop.item_status.ammo then
		buy = buy * param2
		sell = sell * param2
		buy = math.floor((buy * 1.5 * cq + buy * (mq - cq)) / mq)
		sell = math.floor((sell * cq + sell * 0.5 * (mq - cq)) / mq)
	elseif status == shop.item_status.goods then
		local factor = 100 + coefficient - 5
		buy = buy * factor // 100
		sell = sell * factor // 100
	end

	if network then
		return { buy = buy, sell = sell }
	end

	local t = (dominance + add_dominance) / 100.0
	if t > 1.0 then
		t = 1.0
	elseif t < -1.0 then
		t = -1.0
	end
	if t > 0.0 then
		local dt = trunc_div(buy - sell, 2)
		buy = math.floor(buy - t * dt)
		sell = math.floor(sell + t * dt)
	else
		buy = math.floor(buy * (1.0 - t))
		sell = math.floor(sell * (1.0 + t))
	end

	if sell == 0 then
		sell = 1
	end
	if buy == 0 then
		buy = 1
	end
	if sell > buy then
		sell = buy
	end
	if dead_world then
		buy = 0
		sell = 0
	end
	return { buy = buy, sell = sell }
end

shop.passenger_item = {
	none = -1,
	eleepod = 0,
	beeboorat = 1,
	zeex = 2,
}

function shop.passenger_item_for_world(world)
	assert(math.type(world) == "integer", "world must be an integer")
	if world == 0 then
		return shop.passenger_item.eleepod
	elseif world == 1 then
		return shop.passenger_item.beeboorat
	elseif world == 2 then
		return shop.passenger_item.zeex
	end
	return shop.passenger_item.none
end

shop.passenger_target = {
	none = "none",
	first_spot = "first_spot",
	random_spot = "random_spot",
	escave_or_spot = "escave_or_spot",
}

function shop.passenger_target_kind_for_world(world)
	assert(math.type(world) == "integer", "world must be an integer")
	if world == 0 then
		return shop.passenger_target.first_spot
	elseif world == 1 then
		return shop.passenger_target.random_spot
	elseif world == 2 then
		return shop.passenger_target.escave_or_spot
	end
	return shop.passenger_target.none
end

-- World 2 passengers prefer an escave unless the second roll is zero or the
-- chosen world is world 2.
function shop.passenger_target_prefers_escave(world_id, second_roll)
	assert(math.type(world_id) == "integer", "world_id must be an integer")
	assert(type(second_roll) == "boolean", "second_roll must be a boolean")
	return second_roll and world_id ~= 2
end

-- Constructor mechs pack the constructor index in the low two bits above
-- MAX_MECHOS_TYPE - MAX_MECHOS_CONSTRACTOR.
function shop.decode_mechos_constructor(mech_type, first_constructor)
	assert(math.type(mech_type) == "integer", "mech_type must be an integer")
	assert(math.type(first_constructor) == "integer", "first_constructor must be an integer")
	if mech_type < first_constructor then
		return { type = mech_type, constructor = 0, is_constructor = false }
	end
	local packed = mech_type - first_constructor
	return {
		type = first_constructor + (packed >> 2),
		constructor = packed & 3,
		is_constructor = true,
	}
end

local function truncate(value)
	if value >= 0 then
		return math.floor(value)
	end
	return math.ceil(value)
end

local function cycle_bracket(buy, sell, cq, mq)
	if mq == 0 then
		return { buy = buy, sell = sell }
	end
	return {
		buy = truncate((buy * 1.5 * cq + buy * (mq - cq)) / mq),
		sell = truncate((sell * cq + sell * 0.5 * (mq - cq)) / mq),
	}
end

-- ActInt device/weapon export price.
function shop.adjust_device_export_price(
	buy,
	sell,
	param2,
	default_param2,
	terminator,
	network,
	cq,
	mq
)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(math.type(default_param2) == "integer", "default_param2 must be an integer")
	assert(type(terminator) == "boolean", "terminator must be a boolean")
	assert(type(network) == "boolean", "network must be a boolean")
	if terminator then
		buy = buy * param2
		sell = sell * param2
	elseif default_param2 ~= 0 then
		buy = buy - truncate(((default_param2 - param2) * buy) / (default_param2 * 2))
		sell = sell - truncate(((default_param2 - param2) * sell) / (default_param2 * 2))
	end
	if network then
		return { buy = buy, sell = sell }
	end
	return cycle_bracket(buy, sell, cq, mq)
end

-- ActInt ammo export price.
function shop.adjust_ammo_export_price(buy, sell, param2, network, cq, mq)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(type(network) == "boolean", "network must be a boolean")
	if network then
		return { buy = buy * param2, sell = sell * param2 }
	end
	return cycle_bracket(buy * param2, sell * param2, cq, mq)
end

-- Single-player dominance adjustment for exported items.
function shop.adjust_export_dominance(buy, sell, dominance)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	local t = dominance / 100.0
	if t > 1.0 then
		t = 1.0
	elseif t < -1.0 then
		t = -1.0
	end
	if t > 0.0 then
		local dt = (buy - sell) / 2.0
		buy = truncate(buy - t * dt)
		sell = truncate(sell + t * dt)
	else
		buy = truncate(buy * (1.0 - t))
		sell = truncate(sell * (1.0 + t))
	end
	if sell > buy then
		sell = buy
	end
	return { buy = buy, sell = sell }
end

-- Zero clamps, rotten/dead zeroing and the dead-world zero.
function shop.finalize_export_price(buy, sell, rotten, dead_world)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(type(rotten) == "boolean", "rotten must be a boolean")
	assert(type(dead_world) == "boolean", "dead_world must be a boolean")
	if buy == 0 then
		buy = 1
	end
	if sell == 0 then
		sell = 1
	end
	if rotten or dead_world then
		buy = 0
		sell = 0
	end
	return { buy = buy, sell = sell }
end

-- ActInt item export trade coefficient: nonzero coef halves sell per step;
-- zero doubles it.
function shop.apply_export_trade_coefficient(sell, coef)
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(math.type(coef) == "integer", "coef must be an integer")
	if coef ~= 0 then
		local value = sell / (1 << (coef - 1))
		if value >= 0 then
			return math.floor(value)
		end
		return math.ceil(value)
	end
	return sell * 2
end

-- ActInt mech export packs the constructor index above the base type. Only
-- constructor 3 keeps the base price.
function shop.encode_mechos_constructor(mech_type, first_constructor, constructor, base_price)
	assert(math.type(mech_type) == "integer", "mech_type must be an integer")
	assert(math.type(first_constructor) == "integer", "first_constructor must be an integer")
	assert(math.type(constructor) == "integer", "constructor must be an integer")
	assert(math.type(base_price) == "integer", "base_price must be an integer")
	if mech_type < first_constructor then
		return { type = mech_type, price = base_price }
	end
	local packed = mech_type - first_constructor
	return {
		type = first_constructor + (packed << 2) + constructor,
		price = constructor == 3 and base_price or 1,
	}
end

-- Legacy mech export: sell is capped by buy, and a dead world zeroes both.
function shop.clamp_mech_trade_price(buy, sell, dead_world)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(type(dead_world) == "boolean", "dead_world must be a boolean")
	if dead_world then
		return { buy = 0, sell = 0 }
	end
	if sell > buy then
		sell = buy
	end
	return { buy = buy, sell = sell }
end

-- Import one ActInt shop entry: non-goods become items, conlarver/dead-world
-- items keep their prepared params, and passenger goods reset the town wait.
function shop.plan_import(goods, conlarver, dead_world, passenger_good)
	assert(type(goods) == "boolean", "goods must be a boolean")
	assert(type(conlarver) == "boolean", "conlarver must be a boolean")
	assert(type(dead_world) == "boolean", "dead_world must be a boolean")
	assert(type(passenger_good) == "boolean", "passenger_good must be a boolean")
	return {
		create_item = not goods,
		copy_params = not goods and (conlarver or dead_world),
		reset_passenger_wait = goods and passenger_good,
	}
end

-- Automatic weapon restock: missing item, world-stocked type and RND(3) == 0.
function shop.weapon_restock(missing, item_here, roll3_zero)
	assert(type(missing) == "boolean", "missing must be a boolean")
	assert(type(item_here) == "boolean", "item_here must be a boolean")
	assert(type(roll3_zero) == "boolean", "roll3_zero must be a boolean")
	return missing and item_here and roll3_zero
end

-- Automatic ammo restock count: 4 + RND(10).
function shop.ammo_restock_count(roll10)
	assert(math.type(roll10) == "integer", "roll10 must be an integer")
	return 4 + roll10
end
