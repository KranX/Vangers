-- Tabutask and cult-game helpers shared by headless quest code and UI scripts.
-- The values mirror UVS_KRON_FLAG and UVS_TABUTASK_STATUS from the legacy
-- headers; C++ remains the authority until the quest domain is enabled.
vangers.universe = vangers.universe or {}
local quests = vangers.universe.quests or {}
vangers.universe.quests = quests

quests.kron = {
	spetle = 0x00000001,
	fly = 0x00000002,
	ritual = 0x00000004,
	raffa = 0x00000008,
	elipod = 0x00000010,
	beebo = 0x00000020,
	zeex = 0x00000040,
	alien = 0x00000080,
	elerec = 0x00000100,
	pip = 0x00000200,
	kern = 0x00000400,
	zeexl = 0x00000800,
}

quests.tabu_status = {
	active = 1,
	good = 2,
	bad = 4,
	sleep = 8,
	ok = 16,
}

-- Mask built when a vanger is killed. Race status wins over the world/cycle
-- origin; the mech color then adds the origin flag.
function quests.kill_flag_mask(is_race, is_race_hunter, color, world, cycle)
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(is_race_hunter) == "boolean", "is_race_hunter must be a boolean")
	assert(math.type(color) == "integer", "color must be an integer")
	assert(math.type(world) == "integer", "world must be an integer")
	assert(math.type(cycle) == "integer", "cycle must be an integer")

	local mask = 0
	if is_race then
		mask = mask | quests.kron.elerec
	elseif is_race_hunter then
		mask = mask | quests.kron.zeexl
	elseif world == 1 and cycle == 1 then
		mask = mask | quests.kron.pip
	elseif world == 1 and cycle == 2 then
		mask = mask | quests.kron.kern
	end

	if color == 0 then
		mask = mask | quests.kron.elipod
	elseif color == 1 then
		mask = mask | quests.kron.beebo
	elseif color == 2 then
		mask = mask | quests.kron.zeex
	end
	return mask
end

-- KILL tabutasks compare only the 0x000000F0 and 0x00000F00 groups. A zero
-- group in the requirement matches every kill.
function quests.kill_flags_match(need_flags, kill_mask)
	assert(math.type(need_flags) == "integer", "need flags must be an integer")
	assert(math.type(kill_mask) == "integer", "kill mask must be an integer")
	local mech = 0x000000F0
	local origin = 0x00000F00
	if need_flags & mech ~= 0 and kill_mask & mech == 0 then
		return false
	end
	if need_flags & origin ~= 0 and kill_mask & origin == 0 then
		return false
	end
	return true
end

-- SHOT tabutask matching. The low nibble is the weapon/ammo group and must
-- match exactly; zero mech/origin groups in the requirement accept any value.
function quests.shot_flags_match(need_flags, kron_flags)
	assert(math.type(need_flags) == "integer", "need flags must be an integer")
	assert(math.type(kron_flags) == "integer", "kron flags must be an integer")
	local matched = kron_flags & need_flags
	local weapon = 0x0000000F
	local mech = 0x000000F0
	local origin = 0x00000F00
	if matched & weapon ~= need_flags & weapon then
		return false
	end
	if need_flags & mech ~= 0 and matched & mech == 0 then
		return false
	end
	if need_flags & origin ~= 0 and matched & origin == 0 then
		return false
	end
	return true
end

-- RACE END_RACE matching before the mech/raffa parameter check.
function quests.race_task_matches(
	kron_count,
	item_count,
	my_result,
	real_count,
	my_item,
	item
)
	assert(math.type(kron_count) == "integer", "kron count must be an integer")
	assert(math.type(item_count) == "integer", "item count must be an integer")
	assert(math.type(my_result) == "integer", "my result must be an integer")
	assert(math.type(real_count) == "integer", "real count must be an integer")
	assert(math.type(my_item) == "integer", "my item must be an integer")
	assert(math.type(item) == "integer", "item must be an integer")
	return kron_count >= item_count
		and (my_result == real_count or real_count == -1)
		and my_item == item
end

function quests.race_task_mech_allowed(
	raffa_required,
	task_param,
	gamer_mech_type,
	gamer_is_raffa
)
	assert(type(raffa_required) == "boolean", "raffa_required must be a boolean")
	assert(math.type(task_param) == "integer", "task param must be an integer")
	assert(math.type(gamer_mech_type) == "integer", "gamer mech type must be an integer")
	assert(type(gamer_is_raffa) == "boolean", "gamer_is_raffa must be a boolean")
	if raffa_required then
		return gamer_mech_type >= 0 and gamer_is_raffa
	end
	return task_param == -1
		or (gamer_mech_type >= 0 and gamer_mech_type == task_param)
end

-- Adds `delta` to a tabutask counter. Returns the new value and whether the
-- task completed; a completed counter resets to zero.
function quests.advance(real_count, item_count, delta)
	assert(math.type(real_count) == "integer", "real count must be an integer")
	assert(math.type(item_count) == "integer", "item count must be an integer")
	assert(math.type(delta) == "integer", "delta must be an integer")
	local next_count = real_count + delta
	if next_count >= item_count then
		return 0, true
	end
	return next_count, false
end

-- DELIVER/DELIVER_ONE need every required count; DELIVER_OR needs any one.
quests.delivery_mode = {
	all = "all",
	any = "any",
}

function quests.delivery_complete(mode, real_counts, required_counts)
	assert(
		mode == quests.delivery_mode.all or mode == quests.delivery_mode.any,
		"delivery mode must be all or any"
	)
	assert(type(real_counts) == "table", "real counts must be a table")
	assert(type(required_counts) == "table", "required counts must be a table")
	if #real_counts ~= #required_counts then
		error("delivery count arrays must have the same length", 2)
	end
	if #real_counts == 0 then
		return mode == quests.delivery_mode.all
	end
	for i = 1, #real_counts do
		assert(math.type(real_counts[i]) == "integer", "real count must be an integer")
		assert(math.type(required_counts[i]) == "integer", "required count must be an integer")
		if mode == quests.delivery_mode.any then
			if real_counts[i] >= required_counts[i] then
				return true
			end
		elseif real_counts[i] < required_counts[i] then
			return false
		end
	end
	return mode == quests.delivery_mode.all
end

-- Selling a tabutask item erases the task and clamps luck at zero.
function quests.tabu_sale_luck(luck)
	assert(math.type(luck) == "integer", "luck must be an integer")
	if luck < 0 then
		return 0
	end
	return luck
end

function quests.tabu_luck(luck, task_luck, good)
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(task_luck) == "integer", "task luck must be an integer")
	assert(type(good) == "boolean", "good must be a boolean")
	if good then
		luck = luck + task_luck
		if luck > 100 then
			luck = 100
		end
	else
		luck = luck - task_luck
		if luck < 0 then
			luck = 0
		end
	end
	return luck
end

function quests.mark(param2, status)
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(math.type(status) == "integer", "status must be an integer")
	return param2 | (status << 16)
end

function quests.harvest_goods(base_count, special_count)
	assert(math.type(base_count) == "integer", "base count must be an integer")
	assert(math.type(special_count) == "integer", "special count must be an integer")
	return base_count + 5 * special_count
end

function quests.harvest_reward(count)
	assert(math.type(count) == "integer", "count must be an integer")
	return 10 * count
end

function quests.race_credits(count, sell_price)
	assert(math.type(count) == "integer", "count must be an integer")
	assert(math.type(sell_price) == "integer", "sell price must be an integer")
	return (count - 1) * sell_price
end

local function apply_luck_win(luck, total, first)
	if total <= 0 then
		return luck
	end
	local gained = total - first
	if gained <= 0 then
		return luck
	end
	luck = luck + gained
	if luck > 100 then
		luck = 100
	end
	return luck
end

local function apply_luck_penalty(luck, amount)
	luck = luck - amount
	if luck < 0 then
		luck = 0
	end
	return luck
end

-- End-of-race placement update. Mirrors core::ApplyRaceFinish; the caller
-- handles item deletion and the credit refund.
function quests.race_finish(
	has_goods,
	bzone_no_goods,
	is_podish,
	is_bzone,
	get_eleech,
	race_result,
	total,
	first,
	luck,
	all
)
	assert(type(has_goods) == "boolean", "has_goods must be a boolean")
	assert(type(bzone_no_goods) == "boolean", "bzone_no_goods must be a boolean")
	assert(type(is_podish) == "boolean", "is_podish must be a boolean")
	assert(type(is_bzone) == "boolean", "is_bzone must be a boolean")
	assert(type(get_eleech) == "boolean", "get_eleech must be a boolean")
	assert(math.type(race_result) == "integer", "race result must be an integer")
	assert(math.type(total) == "integer", "total must be an integer")
	assert(math.type(first) == "integer", "first must be an integer")
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(all) == "integer", "all must be an integer")

	local update = {
		result = race_result,
		total = total,
		first = first,
		luck = luck,
		all = all,
		accepted = false,
		counted_total = false,
		last_game_type = 0,
		clear_get_eleech = false,
		luck_message = 0,
	}
	if not has_goods then
		if bzone_no_goods then
			update.total = total + 1
			update.counted_total = true
			update.last_game_type = 4
			update.accepted = true
		end
		return update
	end

	update.result = race_result + 1
	if update.result == 1 then
		local gained = total - first
		update.luck = apply_luck_win(luck, total, first)
		if total > 0 and gained > 0 then
			update.luck_message = gained
		end
		update.first = first + 1
	end
	if update.result <= 6 then
		if is_podish and get_eleech then
			update.last_game_type = 1
			update.clear_get_eleech = true
		elseif is_bzone then
			update.last_game_type = 4
		end
		update.total = total + 1
		update.counted_total = true
	end
	update.all = all + 1
	if update.total <= update.result and update.result > 1 then
		update.luck = apply_luck_penalty(update.luck, 5)
		update.luck_message = -5
	end
	update.accepted = true
	return update
end

-- End-of-harvest placement update. Mirrors core::ApplyHarvestFinish.
function quests.harvest_finish(place, total, first, luck, all, is_lampasso, is_ogorod)
	assert(math.type(place) == "integer", "place must be an integer")
	assert(math.type(total) == "integer", "total must be an integer")
	assert(math.type(first) == "integer", "first must be an integer")
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(all) == "integer", "all must be an integer")
	assert(type(is_lampasso) == "boolean", "is_lampasso must be a boolean")
	assert(type(is_ogorod) == "boolean", "is_ogorod must be a boolean")

	local result = {
		total = total,
		first = first,
		luck = luck,
		all = all + 1,
		counted_total = false,
		last_game_type = 0,
		luck_message = 0,
	}
	if place == 1 then
		local gained = total - first
		result.luck = apply_luck_win(luck, total, first)
		if total > 0 and gained > 0 then
			result.luck_message = gained
		end
		result.first = first + 1
	end
	if place <= 6 then
		result.total = total + 1
		result.counted_total = true
		if result.total > 1 then
			if is_lampasso then
				result.last_game_type = 3
			elseif is_ogorod then
				result.last_game_type = 2
			end
		end
	end
	if result.total <= place and place > 1 then
		result.luck = apply_luck_penalty(result.luck, 5)
		result.luck_message = -5
	end
	return result
end

quests.vanger_work = {
	kill = 0,
	defense = 1,
	go_out = 2,
}

quests.how = {
	arrival = 0,
	failed = 1,
	killed = 2,
}

-- VANGER-target tabutask transitions. The caller applies matched flags to the
-- task status/town counters and the vanger shape.
function quests.tabutask_vanger(work, how, target_matches)
	assert(math.type(work) == "integer", "work must be an integer")
	assert(math.type(how) == "integer", "how must be an integer")
	assert(type(target_matches) == "boolean", "target_matches must be a boolean")
	local decision = {
		matched = false,
		bad = false,
		sleep = false,
		good = false,
		ok = false,
		update_town = false,
		bunch_slave = false,
	}
	if not target_matches then
		return decision
	end
	decision.matched = true
	if work == quests.vanger_work.go_out then
		if how == quests.how.arrival then
			decision.bad = true
			decision.sleep = true
		else
			decision.good = true
			decision.ok = true
			decision.update_town = true
		end
		decision.bunch_slave = true
	elseif work == quests.vanger_work.kill then
		if how == quests.how.failed or how == quests.how.killed then
			decision.good = true
			decision.ok = true
			decision.update_town = true
			decision.bunch_slave = true
		end
	elseif work == quests.vanger_work.defense then
		if how == quests.how.arrival then
			decision.bad = true
			decision.sleep = true
		else
			decision.good = true
			decision.ok = true
			decision.update_town = true
		end
		decision.bunch_slave = true
	end
	return decision
end

quests.erase_target = {
	passage = "passage",
	race = "race",
	vangers = "vangers",
	escave = "escave",
	spot = "spot",
	dolly = "dolly",
	vanger = "vanger",
	item = "item",
	fly_farmer = "fly_farmer",
	sheild = "sheild",
	swamp = "swamp",
	whirlpool = "whirlpool",
	beeb = "beeb",
	grib = "grib",
	hive = "hive",
	crypt = "crypt",
	raffa = "raffa",
	none = "none",
}

quests.erase_work = {
	go_out = "go_out",
	kill = "kill",
	defense = "defense",
	deliver = "deliver",
	deliver_one = "deliver_one",
	deliver_or = "deliver_or",
	end_cycle_in_water = "end_cycle_in_water",
	change_cycle = "change_cycle",
	none = "none",
}

quests.resolution = {
	none = "none",
	bad = "bad",
	good = "good",
}

-- uvsTabuTaskType::Erase: active tasks resolve GOOD/BAD by target/work; the
-- VANGER good branch demotes a tabutask target to a bunch slave.
function quests.plan_erase(active, target, work)
	assert(type(active) == "boolean", "active must be a boolean")
	local plan = {
		active = active,
		resolution = quests.resolution.none,
		demote_target = false,
	}
	if not active then
		return plan
	end
	local target_kind = quests.erase_target
	if target == target_kind.passage or target == target_kind.race or
		target == target_kind.vangers or target == target_kind.escave or
		target == target_kind.spot or target == target_kind.dolly or
		target == target_kind.sheild or target == target_kind.swamp or
		target == target_kind.whirlpool or target == target_kind.beeb or
		target == target_kind.grib or target == target_kind.hive or
		target == target_kind.crypt or target == target_kind.raffa then
		plan.resolution = quests.resolution.bad
	elseif target == target_kind.vanger then
		if work == quests.erase_work.go_out or work == quests.erase_work.kill or
			work == quests.erase_work.defense then
			plan.resolution = quests.resolution.good
			plan.demote_target = true
		end
	elseif target == target_kind.item then
		if work == quests.erase_work.deliver or work == quests.erase_work.deliver_one or
			work == quests.erase_work.deliver_or then
			plan.resolution = quests.resolution.bad
		end
	end
	return plan
end

-- ActInt goods export: eleech/weezyk sell price scales by min(param low + 1, 3).
function quests.good_price_coefficient(param_low)
	assert(math.type(param_low) == "integer", "param_low must be an integer")
	local coefficient = (param_low & 0xFFFF) + 1
	if coefficient > 3 then
		return 3
	end
	return coefficient
end

function quests.tabutask_cash_eligible(id, task_id, task_count, actint_type, good_type)
	assert(math.type(id) == "integer", "id must be an integer")
	assert(math.type(task_id) == "integer", "task_id must be an integer")
	assert(math.type(task_count) == "integer", "task_count must be an integer")
	assert(math.type(actint_type) == "integer", "actint_type must be an integer")
	assert(math.type(good_type) == "integer", "good_type must be an integer")
	return id >= task_id and id < task_id + task_count and actint_type == good_type
end

-- uvsVanger::get_list_from_ActInt treasure import: rubox entries are dropped
-- from the treasure list and decrement the global rubox counter.
quests.treasure_import_item_action = {
	keep = "keep",
	remove_rubox = "remove_rubox",
}

function quests.plan_treasure_import_item(rubox)
	assert(type(rubox) == "boolean", "rubox must be a boolean")
	if rubox then
		return quests.treasure_import_item_action.remove_rubox
	end
	return quests.treasure_import_item_action.keep
end

-- After the rubox pass any remaining treasure clears the stored treasure
-- parameter. Without treasure, a stolen escave/spot item triggers the bunch
-- kill flag and the dominance penalty, then points back at the gamer.
function quests.plan_treasure_import_finalize(has_treasure, has_item, treasure_was_stolen)
	assert(type(has_treasure) == "boolean", "has_treasure must be a boolean")
	assert(type(has_item) == "boolean", "has_item must be a boolean")
	assert(type(treasure_was_stolen) == "boolean", "treasure_was_stolen must be a boolean")
	local plan = { clear_import = false, stolen_penalty = false, reset_to_gamer = false }
	if has_treasure then
		plan.clear_import = true
		return plan
	end
	plan.stolen_penalty = has_item and treasure_was_stolen
	plan.reset_to_gamer = plan.stolen_penalty
	return plan
end

-- uvsBunch::end_harvest cleanup predicates.
function quests.harvest_end_removes_fly_farmer(object_type, fly_farmer_type)
	assert(math.type(object_type) == "integer", "object_type must be an integer")
	assert(math.type(fly_farmer_type) == "integer", "fly_farmer_type must be an integer")
	return object_type == fly_farmer_type
end

function quests.harvest_end_resets_farmer(ai_action, farmer_action)
	assert(math.type(ai_action) == "integer", "ai_action must be an integer")
	assert(math.type(farmer_action) == "integer", "farmer_action must be an integer")
	return ai_action == farmer_action
end

-- uvsBunch::end_race removes the race start item when its type matches.
function quests.race_end_clears_start_item(item_type, goods_type)
	assert(math.type(item_type) == "integer", "item_type must be an integer")
	assert(math.type(goods_type) == "integer", "goods_type must be an integer")
	return item_type == goods_type
end

-- uvsBunch::end_race destroyed-goods / gamer-eleech penalty.
function quests.race_end_penalty(destroyed, get_eleech, eleech_goods, luck)
	assert(type(destroyed) == "boolean", "destroyed must be a boolean")
	assert(type(get_eleech) == "boolean", "get_eleech must be a boolean")
	assert(type(eleech_goods) == "boolean", "eleech_goods must be a boolean")
	assert(math.type(luck) == "integer", "luck must be an integer")
	local plan = {
		apply = destroyed or (get_eleech and eleech_goods),
		luck = luck,
		luck_message = 0,
		count_all = false,
		count_sucks = false,
		dead_eleech = false,
		dead_weezyk = false,
	}
	if not plan.apply then
		return plan
	end
	plan.luck = luck - 10
	if plan.luck < 0 then
		plan.luck = 0
	end
	plan.luck_message = -10
	plan.count_all = true
	plan.count_sucks = true
	plan.dead_eleech = eleech_goods
	plan.dead_weezyk = not eleech_goods
	return plan
end

-- uvsEscave::arrest moves every non-matching treasure into the shop.
function quests.arrest_treasure_to_shop(treasure_type, escave_type)
	assert(math.type(treasure_type) == "integer", "treasure_type must be an integer")
	assert(math.type(escave_type) == "integer", "escave_type must be an integer")
	return treasure_type ~= escave_type
end

quests.passenger_bounty_kind = {
	none = "none",
	eleepod = "eleepod",
	beeboorat = "beeboorat",
	zeex = "zeex",
}

-- ActInt passenger export bounties.
function quests.plan_passenger_bounty(kind, abort, task_id, param_high)
	assert(type(abort) == "boolean", "abort must be a boolean")
	assert(math.type(task_id) == "integer", "task_id must be an integer")
	assert(math.type(param_high) == "integer", "param_high must be an integer")
	local plan = { delivered = false, credits = 0 }
	if abort or kind == quests.passenger_bounty_kind.none or
		task_id ~= param_high then
		return plan
	end
	plan.delivered = true
	if kind == quests.passenger_bounty_kind.eleepod then
		plan.credits = 6000
	elseif kind == quests.passenger_bounty_kind.beeboorat then
		plan.credits = 2000
	elseif kind == quests.passenger_bounty_kind.zeex then
		plan.credits = 5000
	end
	return plan
end

-- uvsBunch::end_harvest placement update gate.
function quests.should_apply_harvest_finish(result, game_result, pipetka, kernoboo)
	assert(math.type(result) == "integer", "result must be an integer")
	assert(math.type(game_result) == "integer", "game_result must be an integer")
	assert(type(pipetka) == "boolean", "pipetka must be a boolean")
	assert(type(kernoboo) == "boolean", "kernoboo must be a boolean")
	return result ~= 0 and game_result ~= 0 and (pipetka or kernoboo)
end

-- ActInt inventory import: a TABUTASK item with an empty status word activates
-- its task; only an unstarted task becomes the pending map marker.
function quests.plan_tabutask_item(is_tabutask, high_word_zero, status_zero)
	assert(type(is_tabutask) == "boolean", "is_tabutask must be a boolean")
	assert(type(high_word_zero) == "boolean", "high_word_zero must be a boolean")
	assert(type(status_zero) == "boolean", "status_zero must be a boolean")
	local activate = is_tabutask and high_word_zero
	return { activate = activate, pending = activate and status_zero }
end

quests.activation_target = {
	none = "none",
	first_spot = "first_spot",
	first_escave = "first_escave",
	current_town = "current_town",
}

quests.activation_position = {
	none = "none",
	current_town = "current_town",
	first_passage = "first_passage",
}

-- activateVANGER for GO_OUT/KILL/DEFENSE.
function quests.plan_activation(work, in_escave)
	assert(type(in_escave) == "boolean", "in_escave must be a boolean")
	local plan = {
		go_new_escave = false,
		target = quests.activation_target.none,
		position = quests.activation_position.none,
		add_inventory = false,
		free_movement = false,
	}
	if work == quests.erase_work.go_out then
		plan.go_new_escave = true
		plan.position = quests.activation_position.current_town
		plan.free_movement = true
	elseif work == quests.erase_work.kill then
		if in_escave then
			plan.target = quests.activation_target.first_spot
		else
			plan.target = quests.activation_target.first_escave
		end
		plan.position = quests.activation_position.current_town
		plan.add_inventory = true
		plan.free_movement = true
	elseif work == quests.erase_work.defense then
		plan.target = quests.activation_target.current_town
		plan.position = quests.activation_position.first_passage
		plan.add_inventory = true
		plan.free_movement = true
	end
	return plan
end

-- checkCycleEvent: an active task past its cycle resolves GOOD/BAD by
-- target/work; in-water dolly completion is the only good dolly branch.
function quests.plan_cycle_event(param1, cycle, active, target, work, in_water)
	assert(math.type(param1) == "integer", "param1 must be an integer")
	assert(math.type(cycle) == "integer", "cycle must be an integer")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(in_water) == "boolean", "in_water must be a boolean")
	local plan = {
		triggers = param1 > cycle and active,
		resolution = quests.resolution.none,
		demote_target = false,
	}
	if not plan.triggers then
		return plan
	end
	local target_kind = quests.erase_target
	if target == target_kind.passage or target == target_kind.race or
		target == target_kind.vangers or target == target_kind.escave or
		target == target_kind.spot or target == target_kind.sheild or
		target == target_kind.swamp or target == target_kind.whirlpool or
		target == target_kind.beeb or target == target_kind.grib or
		target == target_kind.hive or target == target_kind.crypt or
		target == target_kind.raffa then
		plan.resolution = quests.resolution.bad
	elseif target == target_kind.dolly then
		if work == quests.erase_work.end_cycle_in_water and in_water then
			plan.resolution = quests.resolution.good
		else
			plan.resolution = quests.resolution.bad
		end
	elseif target == target_kind.vanger then
		if work == quests.erase_work.go_out or work == quests.erase_work.defense then
			plan.resolution = quests.resolution.good
			plan.demote_target = true
		elseif work == quests.erase_work.kill then
			plan.resolution = quests.resolution.bad
			plan.demote_target = true
		end
	elseif target == target_kind.item then
		if work == quests.erase_work.deliver or work == quests.erase_work.deliver_one or
			work == quests.erase_work.deliver_or then
			plan.resolution = quests.resolution.bad
		end
	end
	return plan
end
