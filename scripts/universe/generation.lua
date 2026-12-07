-- World item generation, resource restock and crypt selection plans. The
-- caller still evaluates the legacy RND stream; this module decides which
-- world/type is selected and validates downgrade/retry loops.
vangers.universe = vangers.universe or {}
local generation = vangers.universe.generation or {}
vangers.universe.generation = generation

local function fail(message)
	error(message, 3)
end

local function check_integer(value, label, minimum)
	if math.type(value) ~= "integer" then
		fail(label .. " must be an integer")
	end
	if minimum ~= nil and value < minimum then
		fail(label .. " must be at least " .. minimum)
	end
end

generation.item_class = {
	light_weapon = "light_weapon",
	heavy_weapon = "heavy_weapon",
	device = "device",
	other = "other",
}

-- uvsVanger/uvsItemTable initial item placement. `special_world` is the fixed
-- world for Copte/Crot/Cutte rigs (2/0/1); -1 means the device rolls. A device
-- without a fixed world or roll is not generated in the legacy non-all-items
-- build. Returns an array of zero-based world indexes.
function generation.item_worlds(class, all_items, special_world, roll3, main_world_max)
	assert(generation.item_class[class] ~= nil, "unknown item class: " .. tostring(class))
	assert(type(all_items) == "boolean", "all_items must be a boolean")
	check_integer(special_world, "special_world", -1)
	check_integer(roll3, "roll3", 0)
	check_integer(main_world_max, "main_world_max", 1)
	if all_items then
		local worlds = {}
		for index = 0, main_world_max - 1 do
			worlds[#worlds + 1] = index
		end
		return worlds
	end
	if class == generation.item_class.device then
		if special_world >= 0 and special_world < main_world_max then
			return { special_world }
		end
		if special_world == -1 then
			return { roll3 % main_world_max }
		end
		return {}
	end
	if class == generation.item_class.heavy_weapon then
		return { roll3 % main_world_max }
	end
	local worlds = {}
	for index = 0, main_world_max - 1 do
		worlds[#worlds + 1] = index
	end
	return worlds
end

-- uvsGenerateItemForCrypt. `category` is device/armo_light/armo_heavy/ammo;
-- `ranges` supplies start/count and `size_of` classifies generated types.
-- `next_roll` is a function returning the next RND(count) value so the exact
-- legacy retry loop is preserved.
function generation.crypt_item(category, ranges, size_of, next_roll)
	assert(type(ranges) == "table", "ranges must be a table")
	assert(type(size_of) == "function", "size_of must be a function")
	assert(type(next_roll) == "function", "next_roll must be a function")
	local range = ranges[category]
	if range == nil then
		return nil, "unknown crypt category: " .. tostring(category)
	end
	check_integer(range.start, "crypt range start", 0)
	check_integer(range.count, "crypt range count", 1)
	if category == "device" or category == "ammo" then
		return range.start + next_roll()
	end
	local want_small = category == "armo_light"
	for _ = 1, 1024 do
		local candidate = range.start + next_roll()
		local small = size_of(candidate) == 0
		if small == want_small then
			return candidate
		end
	end
	return nil, "crypt selection did not converge for " .. category
end

-- uvsShop::updateResource weapon/ammo restock gate. The caller only asks for
-- `roll_zero` when the item is missing; `item_here` is the town assortment
-- flag. A missing item is restocked when the roll is zero and the item is in
-- the town list.
function generation.should_restock(missing, item_here, roll_zero)
	assert(type(missing) == "boolean", "missing must be a boolean")
	assert(type(item_here) == "boolean", "item_here must be a boolean")
	assert(type(roll_zero) == "boolean", "roll_zero must be a boolean")
	return missing and item_here and roll_zero
end

-- Initial shop stock quantity: 4 + RND(5) + 4.
function generation.stock_quantity(roll5)
	check_integer(roll5, "stock roll", 0)
	if roll5 > 4 then
		fail("stock roll must be in 0..4")
	end
	return 8 + roll5
end

-- Resource update tick: passenger wait and restock are the only world-level
-- resource changes; generation/crypt produce items once and are not repeated.
function generation.resource_step(passenger_wait, roll5_zero, roll3_zero)
	assert(math.type(passenger_wait) == "integer", "passenger wait must be an integer")
	assert(type(roll5_zero) == "boolean", "roll5_zero must be a boolean")
	assert(type(roll3_zero) == "boolean", "roll3_zero must be a boolean")
	local wait = passenger_wait
	if wait ~= 0 then
		wait = wait + 1
	end
	if wait > 1 and roll5_zero then
		wait = 0
	elseif wait > 2 and roll3_zero then
		wait = 0
	elseif wait > 3 then
		wait = 0
	end
	return wait
end
