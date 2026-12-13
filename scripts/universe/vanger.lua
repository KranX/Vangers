-- Vanger event table, mirroring core::DecideVangerEvent and uvsVanger::Event.
vangers.universe = vangers.universe or {}
local vanger = vangers.universe.vanger or {}
vangers.universe.vanger = vanger

vanger.event = {
	death = 1,
	go_spot = 2,
	go_escave = 3,
	go_passage = 4,
	go_from_escave = 5,
	go_from_spot = 6,
	go_aim = 7,
	go_cirt = 8,
	go_kill = 9,
	go_corn = 10,
	go_new_escave = 11,
	spot_arrival = 12,
	escave_arrival = 13,
	passage_arrival = 14,
	aim_arrival = 15,
	thief = 16,
	thief_from_shop = 17,
	go_new_world = 18,
	fatality = 19,
}

vanger.action = {
	none = "none",
	thief_escave = "thief_escave",
	thief_shop = "thief_shop",
	go_from_escave = "go_from_escave",
	go_from_spot = "go_from_spot",
	go_cirt = "go_cirt",
	go_new_escave = "go_new_escave",
	spot_arrival = "spot_arrival",
	escave_arrival = "escave_arrival",
	aim_arrival = "aim_arrival",
	destroy = "destroy",
}

vanger.status = {
	unchanged = "unchanged",
	go_new_escave = "go_new_escave",
	spot_sleeping = "spot_sleeping",
	shopping = "shopping",
	escave_sleeping = "escave_sleeping",
	passage_gap = "passage_gap",
	go_new_world = "go_new_world",
}

vanger.timer = {
	unchanged = "unchanged",
	loc = "loc",
	one = "one",
	passage_gap = "passage_gap",
}

local function decision(action, status, timer, shift_orders)
	return {
		action = action,
		status = status,
		timer = timer,
		shift_orders = shift_orders or false,
	}
end

-- Returns the action/status/timer for one UVS_EVENT code. The gamer branch
-- only differs for go_new_escave, spot_arrival, escave_arrival and
-- passage_arrival.
function vanger.event_decision(event, is_gamer)
	assert(math.type(event) == "integer", "event must be an integer")
	assert(type(is_gamer) == "boolean", "is_gamer must be a boolean")
	local unchanged = vanger.status.unchanged
	local no_timer = vanger.timer.unchanged
	if event == vanger.event.thief then
		return decision(vanger.action.thief_escave, unchanged, no_timer)
	elseif event == vanger.event.thief_from_shop then
		return decision(vanger.action.thief_shop, unchanged, no_timer)
	elseif event == vanger.event.go_from_escave then
		return decision(vanger.action.go_from_escave, unchanged, no_timer)
	elseif event == vanger.event.go_from_spot then
		return decision(vanger.action.go_from_spot, unchanged, no_timer)
	elseif event == vanger.event.go_cirt then
		return decision(vanger.action.go_cirt, unchanged, no_timer)
	elseif event == vanger.event.go_new_escave then
		if is_gamer then
			return decision(vanger.action.none, vanger.status.go_new_escave, no_timer)
		end
		return decision(vanger.action.go_new_escave, unchanged, no_timer)
	elseif event == vanger.event.spot_arrival then
		if is_gamer then
			return decision(vanger.action.spot_arrival, vanger.status.shopping, vanger.timer.loc)
		end
		return decision(vanger.action.spot_arrival, vanger.status.spot_sleeping, no_timer)
	elseif event == vanger.event.escave_arrival then
		if is_gamer then
			return decision(vanger.action.escave_arrival, vanger.status.shopping, vanger.timer.loc)
		end
		return decision(vanger.action.escave_arrival, vanger.status.escave_sleeping, no_timer)
	elseif event == vanger.event.passage_arrival then
		return decision(
			vanger.action.none,
			vanger.status.passage_gap,
			is_gamer and vanger.timer.one or vanger.timer.passage_gap,
			not is_gamer
		)
	elseif event == vanger.event.aim_arrival then
		return decision(vanger.action.aim_arrival, unchanged, no_timer)
	elseif event == vanger.event.go_new_world then
		return decision(vanger.action.none, vanger.status.go_new_world, no_timer)
	elseif event == vanger.event.fatality then
		return decision(vanger.action.destroy, unchanged, no_timer)
	end
	return decision(vanger.action.none, unchanged, no_timer)
end

vanger.bunch_slave_escave_action = {
	none = "none",
	go_to_gamer = "go_to_gamer",
	wait = "wait",
	add_to_game = "add_to_game",
	go_from_escave = "go_from_escave",
	go_cirt = "go_cirt",
}

-- Bunch-slave escave sleep logic. The caller keeps the isBunchReady/may_go
-- guard and only rolls RND(2) for the corresponding flags.
function vanger.bunch_slave_escave(
	killer_ready,
	game_soon,
	game_soon_roll_nonzero,
	game_now,
	go_out_roll_zero
)
	assert(type(killer_ready) == "boolean", "killer_ready must be a boolean")
	assert(type(game_soon) == "boolean", "game_soon must be a boolean")
	assert(
		type(game_soon_roll_nonzero) == "boolean",
		"game_soon_roll_nonzero must be a boolean"
	)
	assert(type(game_now) == "boolean", "game_now must be a boolean")
	assert(type(go_out_roll_zero) == "boolean", "go_out_roll_zero must be a boolean")
	local action = vanger.bunch_slave_escave_action
	if killer_ready then
		return action.go_to_gamer
	elseif game_soon and game_soon_roll_nonzero then
		return action.wait
	elseif game_now then
		return action.add_to_game
	elseif go_out_roll_zero then
		return action.go_from_escave
	end
	return action.go_cirt
end

vanger.bunch_slave_spot_action = {
	none = "none",
	wait = "wait",
	add_to_game = "add_to_game",
	go_from_spot = "go_from_spot",
}

-- Bunch-slave spot sleep logic. RND(3) is only rolled when game_soon is set.
function vanger.bunch_slave_spot(game_soon, wait_roll_zero, game_now)
	assert(type(game_soon) == "boolean", "game_soon must be a boolean")
	assert(type(wait_roll_zero) == "boolean", "wait_roll_zero must be a boolean")
	assert(type(game_now) == "boolean", "game_now must be a boolean")
	local action = vanger.bunch_slave_spot_action
	if game_soon and wait_roll_zero then
		return action.wait
	elseif game_now then
		return action.add_to_game
	end
	return action.go_from_spot
end

vanger.caravan_escave_action = {
	none = "none",
	wait = "wait",
	add_to_game = "add_to_game",
	thief = "thief",
	thief_shop = "thief_shop",
	go_from_escave = "go_from_escave",
	go_new_escave = "go_new_escave",
}

-- Caravan/ranger/thief escave sleep logic. Thieves skip the thief-event rolls.
function vanger.caravan_escave(
	thief_shape,
	game_soon,
	game_now,
	thief_roll_zero,
	shop_roll_zero,
	go_out_roll_zero
)
	assert(type(thief_shape) == "boolean", "thief_shape must be a boolean")
	assert(type(game_soon) == "boolean", "game_soon must be a boolean")
	assert(type(game_now) == "boolean", "game_now must be a boolean")
	assert(type(thief_roll_zero) == "boolean", "thief_roll_zero must be a boolean")
	assert(type(shop_roll_zero) == "boolean", "shop_roll_zero must be a boolean")
	assert(type(go_out_roll_zero) == "boolean", "go_out_roll_zero must be a boolean")
	local action = vanger.caravan_escave_action
	if game_soon then
		return action.wait
	elseif game_now then
		return action.add_to_game
	elseif not thief_shape and thief_roll_zero then
		return action.thief
	elseif not thief_shape and shop_roll_zero then
		return action.thief_shop
	elseif go_out_roll_zero then
		return action.go_from_escave
	end
	return action.go_new_escave
end

vanger.caravan_spot_action = {
	none = "none",
	wait = "wait",
	add_to_game = "add_to_game",
	thief_from_spot = "thief_from_spot",
	go_from_spot = "go_from_spot",
}

function vanger.caravan_spot(thief_shape, game_soon, game_now, thief_roll_zero)
	assert(type(thief_shape) == "boolean", "thief_shape must be a boolean")
	assert(type(game_soon) == "boolean", "game_soon must be a boolean")
	assert(type(game_now) == "boolean", "game_now must be a boolean")
	assert(type(thief_roll_zero) == "boolean", "thief_roll_zero must be a boolean")
	local action = vanger.caravan_spot_action
	if game_soon then
		return action.wait
	elseif game_now then
		return action.add_to_game
	elseif not thief_shape and thief_roll_zero then
		return action.thief_from_spot
	end
	return action.go_from_spot
end

vanger.tabutask_sleep_action = {
	none = "none",
	go_from_spot = "go_from_spot",
	go_from_escave = "go_from_escave",
	go_new_escave = "go_new_escave",
}

-- Tabutask sleeping: spots always leave, escaves pick GO_FROM_ESCAVE on
-- RND(2)==0 and GO_NEW_ESCAVE otherwise.
function vanger.tabutask_sleep(at_spot, roll_zero)
	assert(type(at_spot) == "boolean", "at_spot must be a boolean")
	assert(type(roll_zero) == "boolean", "roll_zero must be a boolean")
	local action = vanger.tabutask_sleep_action
	if at_spot then
		return action.go_from_spot
	end
	if roll_zero then
		return action.go_from_escave
	end
	return action.go_new_escave
end

vanger.shape = {
	gamer = 1,
	bunch_slave = 2,
	assasin = 3,
	ranger = 4,
	thief = 5,
	killer = 6,
	caravan = 7,
	gamer_slave = 8,
	tabutask = 9,
	network = 10,
}

-- Jump into a world whose color stage is unavailable: reassign color to 3 and
-- turn bunch slaves into rangers, except player slaves.
function vanger.jump_color(color, color_world_unable, shape)
	assert(math.type(color) == "integer", "color must be an integer")
	assert(type(color_world_unable) == "boolean", "color_world_unable must be a boolean")
	assert(math.type(shape) == "integer", "shape must be an integer")
	local result = { reassign = false, color = color, shape = shape }
	if color < 3 and color_world_unable and shape ~= vanger.shape.gamer_slave then
		result.reassign = true
		result.color = 3
		if shape == vanger.shape.bunch_slave then
			result.shape = vanger.shape.ranger
		end
	end
	return result
end

vanger.spot_arrival_action = {
	none = "none",
	free_items = "free_items",
	bring_goods = "bring_goods",
	gamer = "gamer",
}

-- uvsVanger::spotArrival plan. The caller keeps the legacy branch order and
-- evaluates only the flagged rolls: bunch slaves roll RND(2) for the list
-- refresh, caravans and thieves roll RND(10) before selling.
function vanger.spot_arrival(shape, first_visit)
	assert(math.type(shape) == "integer", "shape must be an integer")
	assert(type(first_visit) == "boolean", "first_visit must be a boolean")

	local plan = {
		action = vanger.spot_arrival_action.none,
		bring_goods = false,
		free_items = false,
		update_list_always = false,
		roll_update_list = false,
		roll_sell_move = false,
		roll_sell_treasure = false,
		gamer_first_visit = false,
	}
	if shape == vanger.shape.tabutask then
		plan.action = vanger.spot_arrival_action.free_items
		plan.free_items = true
	elseif shape == vanger.shape.bunch_slave then
		plan.action = vanger.spot_arrival_action.bring_goods
		plan.bring_goods = true
		plan.free_items = true
		plan.roll_update_list = true
	elseif shape == vanger.shape.caravan then
		plan.action = vanger.spot_arrival_action.bring_goods
		plan.bring_goods = true
		plan.roll_sell_move = true
	elseif shape == vanger.shape.ranger then
		plan.action = vanger.spot_arrival_action.bring_goods
		plan.bring_goods = true
		plan.free_items = true
		plan.update_list_always = true
	elseif shape == vanger.shape.thief then
		plan.action = vanger.spot_arrival_action.bring_goods
		plan.bring_goods = true
		plan.roll_sell_treasure = true
	elseif shape == vanger.shape.gamer then
		plan.action = vanger.spot_arrival_action.gamer
		plan.gamer_first_visit = first_visit
	end
	return plan
end

-- uvsVanger::goNewEscave preparation branches: thieves and tabutasks only add
-- their inventory; other shapes try the killer role and fall back to a caravan
-- on RND(10)==0. The caller keeps the exact roll order.
function vanger.new_escave_plan(shape)
	assert(math.type(shape) == "integer", "shape must be an integer")
	local plan = {
		add_inventory = false,
		try_killer = false,
		try_caravan_on_killer_failure = false,
	}
	if shape == vanger.shape.thief or shape == vanger.shape.tabutask then
		plan.add_inventory = true
	else
		plan.try_killer = true
		plan.try_caravan_on_killer_failure = true
	end
	return plan
end

vanger.killer_approach_action = {
	same_world = "same_world",
	route = "route",
	wait = "wait",
}

-- uvsVanger::go_to_GAMER approach: same world uses a direct VANGER order;
-- otherwise only main-world targets get a route, and the rest wait.
function vanger.killer_approach(same_world, target_main_world)
	assert(type(same_world) == "boolean", "same_world must be a boolean")
	assert(type(target_main_world) == "boolean", "target_main_world must be a boolean")
	if same_world then
		return vanger.killer_approach_action.same_world
	end
	if target_main_world then
		return vanger.killer_approach_action.route
	end
	return vanger.killer_approach_action.wait
end

-- uvsVanger::destroy respawn world. roll3 is in [0, 2]; if that bunch is
-- unavailable, the first available of worlds 0..2 is used, keeping the rolled
-- world when all three are unavailable.
function vanger.respawn_world(roll3, unavailable)
	assert(math.type(roll3) == "integer", "roll3 must be an integer")
	assert(roll3 >= 0 and roll3 <= 2, "roll3 must be in [0, 2]")
	assert(type(unavailable) == "table", "unavailable must be a table")
	if not unavailable[roll3 + 1] then
		return roll3
	end
	for i = 1, 3 do
		if not unavailable[i] then
			return i - 1
		end
	end
	return roll3
end

-- uvsVanger::emuStep: one off-screen step toward the target. `roll(n)` must
-- return the legacy RND(n) value; RND(2) and RND(5) are only requested when
-- the target row differs.
function vanger.emu_step(x, y, target_x, target_y, speed, roll)
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")
	assert(math.type(target_x) == "integer", "target_x must be an integer")
	assert(math.type(target_y) == "integer", "target_y must be an integer")
	assert(math.type(speed) == "integer", "speed must be an integer")
	assert(type(roll) == "function", "roll must be a function")

	if target_y > y then
		local dy = speed + roll(2)
		local dx = roll(5) - 2
		return { x = x + dx, y = y + dy }
	elseif target_y < y then
		local dy = speed + roll(2)
		local dx = roll(5) - 2
		return { x = x + dx, y = y - dy }
	elseif target_x > x then
		return { x = x + 1, y = y }
	elseif target_x < x then
		return { x = x - 1, y = y }
	end
	return { x = x, y = y }
end

vanger.emu_order_event = {
	go_spot = "go_spot",
	go_escave = "go_escave",
	go_passage = "go_passage",
	go_corn = "go_corn",
	go_kill = "go_kill",
	go_cirt = "go_cirt",
	other = "other",
}

vanger.emu_arrival_kind = {
	none = "none",
	cirt_aim = "cirt_aim",
	spot = "spot",
	escave = "escave",
	passage = "passage",
	corn = "corn",
	kill = "kill",
	invalid = "invalid",
}

-- uvsVanger::emuCheck arrival snap. The returned position already includes the
-- legacy row snap; column is snapped only for a full target arrival. `invalid`
-- mirrors the legacy "arrival to never" abort.
function vanger.emu_arrival(x, y, target_x, target_y, event, speed_max, cirt_radius)
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")
	assert(math.type(target_x) == "integer", "target_x must be an integer")
	assert(math.type(target_y) == "integer", "target_y must be an integer")
	assert(type(event) == "string", "event must be a string")
	assert(math.type(speed_max) == "integer", "speed_max must be an integer")
	assert(math.type(cirt_radius) == "integer", "cirt_radius must be an integer")

	local kind = vanger.emu_arrival_kind
	if math.abs(target_y - y) > speed_max then
		return { kind = kind.none, x = x, y = y }
	end
	y = target_y
	if event == vanger.emu_order_event.go_cirt and
		math.abs(target_x - x) <= math.floor(cirt_radius / 2) then
		return { kind = kind.cirt_aim, x = x, y = y }
	end
	if math.abs(target_x - x) > speed_max then
		return { kind = kind.none, x = x, y = y }
	end
	x = target_x
	y = target_y
	if event == vanger.emu_order_event.go_spot then
		return { kind = kind.spot, x = x, y = y }
	elseif event == vanger.emu_order_event.go_escave then
		return { kind = kind.escave, x = x, y = y }
	elseif event == vanger.emu_order_event.go_passage then
		return { kind = kind.passage, x = x, y = y }
	elseif event == vanger.emu_order_event.go_corn then
		return { kind = kind.corn, x = x, y = y }
	elseif event == vanger.emu_order_event.go_kill then
		return { kind = kind.kill, x = x, y = y }
	end
	return { kind = kind.invalid, x = x, y = y }
end

-- uvsVanger::KillStatic dominance: the first five kills award 5..1 points,
-- later kills award 1; dominance is capped at 100 and the kill counter grows.
function vanger.kill_static(dominance, gamer_kill)
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	assert(math.type(gamer_kill) == "integer", "gamer_kill must be an integer")
	local delta = 1
	if gamer_kill < 5 then
		delta = 5 - gamer_kill
	end
	local result = {
		dominance = dominance + delta,
		delta = delta,
		gamer_kill = gamer_kill + 1,
	}
	if result.dominance > 100 then
		result.dominance = 100
	end
	return result
end

-- uvsVanger::start_race: only an unstarted race is marked started; a weezyk
-- race without the gamer's own weezyk gets one start-goods item.
function vanger.start_race_plan(is_race, started, has_weezyk, goods_is_weezyk)
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(started) == "boolean", "started must be a boolean")
	assert(type(has_weezyk) == "boolean", "has_weezyk must be a boolean")
	assert(type(goods_is_weezyk) == "boolean", "goods_is_weezyk must be a boolean")
	if not is_race or started then
		return { set_start = false, set_goods_one = false }
	end
	return {
		set_start = true,
		set_goods_one = not has_weezyk and goods_is_weezyk,
	}
end

-- uvsVanger::makeJump: a jump is rejected when either passage end is locked.
function vanger.can_enter_jump_target(passage_locked, world_locked)
	assert(type(passage_locked) == "boolean", "passage_locked must be a boolean")
	assert(type(world_locked) == "boolean", "world_locked must be a boolean")
	return not passage_locked and not world_locked
end

-- Visit accounting: increment first, then award first-visit dominance (capped
-- at 100). The legacy zero check runs after the increment.
function vanger.plan_world_visit(visit_before, dominance)
	assert(math.type(visit_before) == "integer", "visit_before must be an integer")
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	local visit_after = visit_before + 1
	local first_visit = visit_after == 0
	local dominance_after = dominance
	if first_visit then
		dominance_after = dominance + 10
		if dominance_after > 100 then
			dominance_after = 100
		end
	end
	return {
		visit_after = visit_after,
		first_visit = first_visit,
		show_dominance = first_visit,
		dominance_after = dominance_after,
	}
end

-- Current bunch cycle and unable flag after a world/escave jump.
function vanger.plan_jump_cycle(has_escaves, current_stage, bunch_unable)
	assert(type(has_escaves) == "boolean", "has_escaves must be a boolean")
	assert(math.type(current_stage) == "integer", "current_stage must be an integer")
	assert(type(bunch_unable) == "boolean", "bunch_unable must be a boolean")
	if not has_escaves then
		return { cycle = 0, world_unable = false }
	end
	return { cycle = current_stage, world_unable = bunch_unable }
end

-- Every shape except the thief rolls 3 + RND(V_SPEED_MAX) on a jump.
function vanger.jump_rolls_speed(is_thief)
	assert(type(is_thief) == "boolean", "is_thief must be a boolean")
	return not is_thief
end

vanger.exit_destination = {
	none = "none",
	random_spot = "random_spot",
	spot = "spot",
	escave = "escave",
}

-- go_from_escave destination order: no trade name picks a random spot; a trade
-- name prefers a spot, then an escave.
function vanger.plan_escave_exit(has_trade_name, spot_found, escave_found)
	assert(type(has_trade_name) == "boolean", "has_trade_name must be a boolean")
	assert(type(spot_found) == "boolean", "spot_found must be a boolean")
	assert(type(escave_found) == "boolean", "escave_found must be a boolean")
	local destination = vanger.exit_destination
	if not has_trade_name then
		return destination.random_spot
	end
	if spot_found then
		return destination.spot
	end
	if escave_found then
		return destination.escave
	end
	return destination.none
end

-- go_from_spot destination order: no trade name picks the world's first escave;
-- a trade name prefers a spot, then an escave.
function vanger.plan_spot_exit(has_trade_name, spot_found, escave_found)
	assert(type(has_trade_name) == "boolean", "has_trade_name must be a boolean")
	assert(type(spot_found) == "boolean", "spot_found must be a boolean")
	assert(type(escave_found) == "boolean", "escave_found must be a boolean")
	local destination = vanger.exit_destination
	if not has_trade_name then
		return destination.escave
	end
	if spot_found then
		return destination.spot
	end
	if escave_found then
		return destination.escave
	end
	return destination.none
end

-- The gamer buys the trade item from an escave/spot unless they are a thief.
function vanger.exit_buys_trade_item(has_trade, is_thief)
	assert(type(has_trade) == "boolean", "has_trade must be a boolean")
	assert(type(is_thief) == "boolean", "is_thief must be a boolean")
	return has_trade and not is_thief
end

vanger.emu_quant_action = {
	none = "none",
	step = "step",
}

-- uvsVanger::prepare_killer eligibility/activation.
function vanger.plan_killer_preparation(bunch_flag, killer_count, sleeping, mech_killer)
	assert(type(bunch_flag) == "boolean", "bunch_flag must be a boolean")
	assert(math.type(killer_count) == "integer", "killer_count must be an integer")
	assert(type(sleeping) == "boolean", "sleeping must be a boolean")
	assert(type(mech_killer) == "boolean", "mech_killer must be a boolean")
	local eligible = bunch_flag and killer_count < 2 and sleeping
	return { eligible = eligible, activate = eligible and mech_killer }
end

-- VangerUnit::TerrainQuant barrel scan gate.
function vanger.should_scan_terrain_barrels(world, terrain_type_seven)
	assert(math.type(world) == "integer", "world must be an integer")
	assert(type(terrain_type_seven) == "boolean", "terrain_type_seven must be a boolean")
	return world == 2 and terrain_type_seven
end

-- uvsSpot::may_go_away.
function vanger.plan_spot_departure(has_mech, locked, world_locked)
	assert(type(has_mech) == "boolean", "has_mech must be a boolean")
	assert(type(locked) == "boolean", "locked must be a boolean")
	assert(type(world_locked) == "boolean", "world_locked must be a boolean")
	return {
		missing_mech = not has_mech,
		can_leave = has_mech and not locked and not world_locked,
	}
end

-- VangerUnit::ResolveGenerator farmer seed branch.
function vanger.plan_farmer_seed(seed_sum, no_farmers, world_seed, max_seed, previous_seed, cycle_progress)
	assert(math.type(seed_sum) == "integer", "seed_sum must be an integer")
	assert(type(no_farmers) == "boolean", "no_farmers must be a boolean")
	assert(math.type(world_seed) == "integer", "world_seed must be an integer")
	assert(math.type(max_seed) == "integer", "max_seed must be an integer")
	assert(math.type(previous_seed) == "integer", "previous_seed must be an integer")
	assert(type(cycle_progress) == "boolean", "cycle_progress must be a boolean")
	local plan = { seed = seed_sum, stop_harvest = false }
	if no_farmers and world_seed <= max_seed then
		plan.seed = max_seed
	end
	plan.stop_harvest = plan.seed >= max_seed and
		previous_seed < max_seed and cycle_progress
	return plan
end

-- uvsVanger::destroy respawn constants.
function vanger.plan_respawn(bios_max, speed_max)
	assert(math.type(bios_max) == "integer", "bios_max must be an integer")
	assert(math.type(speed_max) == "integer", "speed_max must be an integer")
	return {
		rating = 1,
		status = 1,
		shape = 2,
		bios_max = bios_max,
		speed_base = 3,
		speed_range = speed_max,
		clear_inventory = true,
		reset_orders = true,
	}
end

-- uvsVanger::destroy(how): nonzero counts as a kill, zero as a failure.
function vanger.destroy_counts_as_kill(how)
	assert(math.type(how) == "integer", "how must be an integer")
	return how ~= 0
end

-- uvsVanger::shiftOrders: the gamer and network vangers keep their order list.
function vanger.can_shift_orders(gamer, network)
	assert(type(gamer) == "boolean", "gamer must be a boolean")
	assert(type(network) == "boolean", "network must be a boolean")
	return not gamer and not network
end

-- uvsVanger::prepare_shop: goods refresh only when the town changed.
function vanger.should_refresh_shop_goods(same_town)
	assert(type(same_town) == "boolean", "same_town must be a boolean")
	return not same_town
end

-- uvsEscave/uvsSpot::real_hunter_now lock gate.
function vanger.can_offer_real_hunter(escave_locked, world_locked)
	assert(type(escave_locked) == "boolean", "escave_locked must be a boolean")
	assert(type(world_locked) == "boolean", "world_locked must be a boolean")
	return not escave_locked and not world_locked
end

-- Off-screen tabs/slaves/rangers/thieves/caravans/killers step while awake;
-- free movement skips the tick when RND(3) is nonzero.
function vanger.plan_emu_quant(emu_shape, active_status, free_movement, roll_nonzero)
	assert(type(emu_shape) == "boolean", "emu_shape must be a boolean")
	assert(type(active_status) == "boolean", "active_status must be a boolean")
	assert(type(free_movement) == "boolean", "free_movement must be a boolean")
	assert(type(roll_nonzero) == "boolean", "roll_nonzero must be a boolean")
	local action = vanger.emu_quant_action
	if not emu_shape or not active_status then
		return action.none
	end
	if free_movement and roll_nonzero then
		return action.none
	end
	return action.step
end
