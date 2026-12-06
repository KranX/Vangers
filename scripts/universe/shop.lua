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
