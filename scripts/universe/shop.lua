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
