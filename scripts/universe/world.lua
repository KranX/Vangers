-- World route and cirt chase decisions.
vangers.universe = vangers.universe or {}
local world = vangers.universe.world or {}
vangers.universe.world = world

-- One 4-bit world hop from the legacy ChainMap linkage word. Hop indexes
-- outside 0..7 return 0.
function world.route_hop(linkage, hop_index)
	assert(math.type(linkage) == "integer", "linkage must be an integer")
	assert(math.type(hop_index) == "integer", "hop_index must be an integer")
	if hop_index < 0 or hop_index >= 8 then
		return 0
	end
	return (linkage >> (4 * hop_index)) & 0x0000000F
end

-- uvsVanger::buildWay main-world hops. Stops at to_world, treats hops outside
-- world_count as the destination, and starts at first_hop.
function world.plan_route(linkage, from_world, to_world, world_count, first_hop)
	assert(math.type(linkage) == "integer", "linkage must be an integer")
	assert(math.type(from_world) == "integer", "from_world must be an integer")
	assert(math.type(to_world) == "integer", "to_world must be an integer")
	assert(math.type(world_count) == "integer", "world_count must be an integer")
	assert(math.type(first_hop) == "integer", "first_hop must be an integer")
	local route = {}
	if from_world == to_world then
		return route
	end
	local start = first_hop < 0 and 0 or first_hop
	for hop_index = start, 7 do
		local hop = world.route_hop(linkage, hop_index)
		local next_world = (hop < 0 or hop >= world_count) and to_world or hop
		route[#route + 1] = next_world
		if next_world == to_world then
			break
		end
	end
	return route
end

world.cirt_outcome = {
	blocked = "blocked",
	chase = "chase",
	capture = "capture",
	retreat = "retreat",
}

-- `roll_zero` must only be evaluated by the caller in the caught branch,
-- matching the legacy RND(10) short-circuit.
function world.cirt_chase(harvest_mech, dolly_world, caught, killer_count, roll_zero)
	assert(type(harvest_mech) == "boolean", "harvest_mech must be a boolean")
	assert(math.type(dolly_world) == "integer", "dolly_world must be an integer")
	assert(type(caught) == "boolean", "caught must be a boolean")
	assert(math.type(killer_count) == "integer", "killer_count must be an integer")
	assert(type(roll_zero) == "boolean", "roll_zero must be a boolean")
	if not harvest_mech or dolly_world > 3 then
		return world.cirt_outcome.blocked
	end
	if not caught then
		return world.cirt_outcome.chase
	end
	if roll_zero and killer_count < 2 then
		return world.cirt_outcome.capture
	end
	return world.cirt_outcome.retreat
end

-- Town passenger wait ticks once per resource update. roll5_zero/roll3_zero
-- are only meaningful when the legacy short-circuit reaches RND(5)/RND(3).
function world.passenger_wait(wait, roll5_zero, roll3_zero)
	assert(math.type(wait) == "integer", "wait must be an integer")
	assert(type(roll5_zero) == "boolean", "roll5_zero must be a boolean")
	assert(type(roll3_zero) == "boolean", "roll3_zero must be a boolean")
	if wait ~= 0 then
		wait = wait + 1
	end
	if wait > 1 and roll5_zero then
		wait = 0
	end
	if wait > 2 and roll3_zero then
		wait = 0
	end
	if wait > 3 then
		wait = 0
	end
	return wait
end

-- uvsEscave::QuantChange marks a mech as used when its type is at most
-- main_half + counter.
function world.mech_usable_for_quest(mech_type, counter, main_half)
	assert(math.type(mech_type) == "integer", "mech_type must be an integer")
	assert(math.type(counter) == "integer", "counter must be an integer")
	assert(math.type(main_half) == "integer", "main_half must be an integer")
	return mech_type <= main_half + counter
end

-- uvsWorld::updateResource: world 1 releases the waiting Boorawchick treasure.
function world.should_release_boorawchick(world_index, treasure_param, in_wait)
	assert(math.type(world_index) == "integer", "world_index must be an integer")
	assert(math.type(treasure_param) == "integer", "treasure_param must be an integer")
	assert(math.type(in_wait) == "integer", "in_wait must be an integer")
	return world_index == 1 and treasure_param == in_wait
end
