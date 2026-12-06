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
