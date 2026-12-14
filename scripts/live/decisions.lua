-- Scalar decision bridge used by the live C++ rules. Each function keeps the
-- public Lua rule module as the source of truth and returns only primitives so
-- the C++ caller can fall back cleanly when a module is missing or errors.
vangers.live = vangers.live or {}
local decisions = vangers.live.decisions or {}
vangers.live.decisions = decisions

local session = vangers.api.require("session/state")
local vanger = vangers.api.require("universe/vanger")
local bunch = vangers.api.require("universe/bunch")
local quests = vangers.api.require("universe/quests")
local weapons = vangers.api.require("rules/weapons")
local economy = vangers.api.require("rules/economy")
local diagen = vangers.api.require("dialogs/diagen")

-- C++ DialogSpecialRequest order: prefix, postfix, empty, end, block, out, dead.
local special_requests = {
	"prefix",
	"postfix",
	"empty",
	"end",
	"block",
	"out",
	"dead",
}

function decisions.vanger_event(event, is_gamer)
	local result = vanger.event_decision(event, is_gamer)
	return result.action, result.status, result.timer, result.shift_orders
end

-- The timer fields are the part core::TickBunchCycle owns; stage selection is
-- handled by the caller. Passing an empty cycle keeps this decision pure.
function decisions.bunch_tick(
	unable,
	resource,
	cirt_q,
	cirt_max,
	dolly_unavailable,
	has_game,
	network
)
	local result = bunch.tick(
		unable,
		resource,
		cirt_q,
		cirt_max,
		dolly_unavailable,
		has_game,
		network,
		0,
		0,
		{},
		{}
	)
	return result.resource,
		result.reroll,
		result.cirt_q,
		result.cycle_complete,
		result.update_resource,
		result.end_game
end

function decisions.can_receive_cult_goods(awaiting_escave, awaiting_spot)
	return bunch.can_receive_cult_goods(awaiting_escave, awaiting_spot)
end

function decisions.advance_tabu_task(real_count, item_count, delta)
	return quests.advance(real_count, item_count, delta)
end

function decisions.bullet_damage(
	armor,
	energy,
	power,
	original_scale_size,
	scale_size,
	clamp_armor
)
	return weapons.bullet(
		armor,
		energy,
		power,
		original_scale_size,
		scale_size,
		clamp_armor
	)
end

function decisions.collision_damage(armor, damage)
	return weapons.collision(armor, damage)
end

function decisions.mech_trade_price(
	base_buy,
	base_sell,
	cirt_q,
	cirt_max,
	dominance,
	apply_cycle,
	integer_dt
)
	local price = economy.mech_trade_price(
		base_buy,
		base_sell,
		cirt_q,
		cirt_max,
		dominance,
		apply_cycle,
		integer_dt
	)
	return price.buy, price.sell
end

function decisions.clamp_mech_trade_price(buy, sell, dead_world)
	local price = economy.clamp_mech_trade_price(buy, sell, dead_world)
	return price.buy, price.sell
end

function decisions.dialog_special_phrase(
	request,
	has_room,
	has_variant,
	clear_status,
	room_prefix_p,
	spummy_death
)
	local request_name = special_requests[request + 1]
	if request_name == nil then
		error("unknown dialog special request: " .. tostring(request), 2)
	end
	return diagen.select_special_phrase(
		request_name,
		has_room,
		has_variant,
		clear_status,
		room_prefix_p,
		spummy_death
	)
end

function decisions.emu_quant(emu_shape, active_status, free_movement, roll_nonzero)
	return vanger.plan_emu_quant(emu_shape, active_status, free_movement, roll_nonzero)
end

function decisions.escave_exit(has_trade_name, spot_found, escave_found)
	return vanger.plan_escave_exit(has_trade_name, spot_found, escave_found)
end

function decisions.spot_exit(has_trade_name, spot_found, escave_found)
	return vanger.plan_spot_exit(has_trade_name, spot_found, escave_found)
end

function decisions.can_shift_vanger_orders(gamer, network)
	return vanger.can_shift_orders(gamer, network)
end

function decisions.main_menu(quit)
	local next_state, error_message = session.apply(
		session.new("main_menu"),
		quit and "quit" or "new_game"
	)
	if next_state == nil then
		error(error_message, 2)
	end
	if next_state.name == "quit" then
		return "quit"
	end
	return "new_game"
end

return decisions
