vangers.rules = vangers.rules or {}
vangers.rules.devices = vangers.rules.devices or {}

vangers.rules.devices.sensor_randomize_action = {
	charge_weapons = "charge_weapons",
	discharge_weapons = "discharge_weapons",
	fill_energy = "fill_energy",
	empty_energy = "empty_energy",
	charge_rigs = "charge_rigs",
	discharge_rigs = "discharge_rigs",
}

-- RANDOMIZE_UPDATE station roll.
function vangers.rules.devices.plan_sensor_randomize(roll6)
	assert(math.type(roll6) == "integer", "roll6 must be an integer")
	local action = vangers.rules.devices.sensor_randomize_action
	if roll6 == 0 then
		return action.charge_weapons
	elseif roll6 == 1 then
		return action.discharge_weapons
	elseif roll6 == 2 then
		return action.fill_energy
	elseif roll6 == 3 then
		return action.empty_energy
	elseif roll6 == 4 then
		return action.charge_rigs
	end
	return action.discharge_rigs
end

vangers.rules.devices.sensor_luck_outcome = {
	none = "none",
	toggle_door = "toggle_door",
	disable_sensors = "disable_sensors",
	open_tiristor = "open_tiristor",
}

-- Door/tiristor luck check used by the SENSOR touch branch.
function vangers.rules.devices.plan_sensor_luck(tiristor, luck, roll, ai_cut_luck, door_open)
	assert(type(tiristor) == "boolean", "tiristor must be a boolean")
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(roll) == "integer", "roll must be an integer")
	assert(math.type(ai_cut_luck) == "integer", "ai_cut_luck must be an integer")
	assert(type(door_open) == "boolean", "door_open must be a boolean")
	local outcome = vangers.rules.devices.sensor_luck_outcome
	if luck > 0 then
		if roll <= ai_cut_luck then
			if tiristor then
				return outcome.open_tiristor
			end
			return outcome.toggle_door
		end
		return outcome.disable_sensors
	end
	if luck >= -ai_cut_luck then
		if tiristor then
			if door_open then
				return outcome.none
			end
			return outcome.open_tiristor
		end
		return outcome.toggle_door
	end
	return outcome.none
end

function vangers.rules.devices.oxygen_checkpoint_ready(checkpoint_data, checkpoint_count)
	assert(math.type(checkpoint_data) == "integer", "checkpoint_data must be an integer")
	assert(math.type(checkpoint_count) == "integer", "checkpoint_count must be an integer")
	return checkpoint_data == checkpoint_count
end

function vangers.rules.devices.armor_sensor_restore_needed(armor, max_armor)
	assert(math.type(armor) == "integer", "armor must be an integer")
	assert(math.type(max_armor) == "integer", "max_armor must be an integer")
	return armor < max_armor
end

-- Device install rules extracted from VangerUnit::CheckInDevice and
-- uvsUnitType::CheckInDevice. The caller maps legacy item/ActInt ids to the
-- semantic flags accepted here.
vangers.rules = vangers.rules or {}
vangers.rules.devices = vangers.rules.devices or {}

-- Gates that run before the active pickup probe or the AI resolve consume.
-- Returns "out", "add" (seed stack) or "in" (continue).
function vangers.rules.devices.check_preconditions(state)
	if state.is_protractor and state.threall_destroy then
		return "out"
	end
	if state.is_seed_device and state.seed_stack_available then
		return "add"
	end
	if state.armor <= 0 or state.energy <= state.drop_energy then
		return "out"
	end
	return "in"
end

-- Full CheckInDevice decision. For active units state.pickup_allowed must be
-- probed first; for inactive units state.ai_stuff_resolved must reflect the
-- pending UNIT_ORDER_STUFF resolution.
function vangers.rules.devices.check_install(state)
	local preconditions = vangers.rules.devices.check_preconditions(state)
	if preconditions ~= "in" then
		return preconditions
	end
	if not state.active then
		if state.ai_stuff_resolved or state.utility_device then
			return "in"
		end
		return "out"
	end
	if state.pickup_allowed then
		return "in"
	end
	return "out"
end

vangers.rules.devices.detach_effect = {
	none = "none",
	kill_live_weezyks = "kill_live_weezyks",
	dead_self_weezyk = "dead_self_weezyk",
	kill_live_eleechs = "kill_live_eleechs",
	dead_self_eleech = "dead_self_eleech",
	clear_protractor = "clear_protractor",
	clear_messiah = "clear_messiah",
	disable_automatics = "disable_automatics",
}

-- CheckOutDevice plan. below_safe_cap mirrors the legacy SAFE_STUFF_MAX check
-- for phlegma/toxick (matching count <= 3). The caller keeps the device-list
-- scans and engine side effects.
function vangers.rules.devices.detach_plan(kind, active, automat, below_safe_cap)
	assert(type(kind) == "string", "kind must be a string")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(automat) == "boolean", "automat must be a boolean")
	assert(type(below_safe_cap) == "boolean", "below_safe_cap must be a boolean")

	local effect = vangers.rules.devices.detach_effect
	local plan = {
		change_dominance = active,
		close_matching_gun = not active,
		effect = effect.none,
	}
	if kind == "phlegma" then
		if below_safe_cap then
			plan.effect = effect.kill_live_weezyks
		end
	elseif kind == "weezyk" then
		plan.effect = effect.dead_self_weezyk
	elseif kind == "toxick" then
		if below_safe_cap then
			plan.effect = effect.kill_live_eleechs
		end
	elseif kind == "eleech" then
		plan.effect = effect.dead_self_eleech
	elseif kind == "protractor" then
		plan.effect = effect.clear_protractor
	elseif kind == "messiah" then
		plan.effect = effect.clear_messiah
	elseif kind == "peelot" then
		if active and automat then
			plan.effect = effect.disable_automatics
		end
	end
	return plan
end

-- Trap/explosion area: only positive distances strictly inside the radius.
function vangers.rules.devices.trap_triggers(distance, radius)
	return distance > 0 and distance < radius
end
-- Impulse falls off as base * (radius - distance) / distance.
function vangers.rules.devices.trap_impulse(distance, radius, base_impulse)
	if not vangers.rules.devices.trap_triggers(distance, radius) then
		return 0
	end
	return base_impulse * (radius - distance) // distance
end

-- EngineModeList values and door lock bits used by the helpers below.
vangers.rules.devices.door_mode = {
	wait = 6,
	open = 7,
}
vangers.rules.devices.door_lock = {
	open = 1,
	close = 2,
}
vangers.rules.devices.cyclic_mode = {
	accept_process = 0,
	accept_delay = 1,
	accept_process_end = 2,
	send_process = 3,
}

local function round(number)
	if number >= 0 then
		return math.floor(number + 0.5)
	end
	return math.ceil(number - 0.5)
end

-- Legacy cyclic sensor delay in game ticks, at least one tick.
function vangers.rules.devices.cyclic_delay(legacy_delay, time_coefficient)
	assert(math.type(legacy_delay) == "integer", "legacy delay must be an integer")
	local ticks = round((legacy_delay + 1) * time_coefficient)
	return ticks > 0 and ticks or 1
end

function vangers.rules.devices.door_can_open(mode, lock_flags)
	return mode ~= vangers.rules.devices.door_mode.open
		and lock_flags & vangers.rules.devices.door_lock.open == 0
end

function vangers.rules.devices.door_can_close(mode, lock_flags)
	return mode ~= vangers.rules.devices.door_mode.wait
		and lock_flags & vangers.rules.devices.door_lock.close == 0
end

function vangers.rules.devices.tiristor_can_open(mode, lock_flags, touch_count)
	return touch_count ~= 0
		and vangers.rules.devices.door_can_open(mode, lock_flags)
end

-- Advances the tiristor latch. go_finish is MLLink->isGoFinish(); network
-- synchronization stays in the caller.
function vangers.rules.devices.tiristor_tick(
	frozen,
	go_finish,
	mode,
	lock_flags,
	touch_count
)
	local result = {
		mode = mode,
		process = false,
		activate = false,
		deactivate = false,
		sound = false,
		clear_touch = false,
	}
	if frozen then
		result.deactivate = mode ~= vangers.rules.devices.door_mode.wait
		result.mode = vangers.rules.devices.door_mode.wait
		result.clear_touch = true
		return result
	end
	if not go_finish then
		return result
	end
	result.clear_touch = true
	if
		vangers.rules.devices.tiristor_can_open(mode, lock_flags, touch_count)
	then
		result.mode = vangers.rules.devices.door_mode.open
		result.process = true
		result.activate = true
		result.sound = true
	end
	return result
end

-- Advances the door latch. go_finish is MLLink->isGoFinish(); network
-- synchronization stays in the caller. reset means a frozen latch was forced
-- back to wait without a close animation sound.
function vangers.rules.devices.door_tick(
	frozen,
	go_finish,
	mode,
	lock_flags,
	time,
	process_flag,
	touch_count,
	hold_open
)
	local result = {
		mode = mode,
		time = time,
		process = process_flag,
		num_touch_objects = touch_count,
		hide = false,
		activate = false,
		deactivate = false,
		reset = false,
		sound = false,
		clear_touch = false,
	}
	if frozen then
		result.reset = mode ~= vangers.rules.devices.door_mode.wait
		result.mode = vangers.rules.devices.door_mode.wait
		result.time = 0
		result.process = false
		result.num_touch_objects = 0
		result.hide = true
		return result
	end
	if not go_finish then
		return result
	end
	result.process = false
	if time > 0 then
		result.time = time - 1
		result.clear_touch = true
		return result
	end
	if touch_count ~= 0 then
		if vangers.rules.devices.door_can_open(mode, lock_flags) then
			result.mode = vangers.rules.devices.door_mode.open
			result.activate = true
			result.process = true
			result.sound = true
		end
		result.clear_touch = true
		return result
	end
	if not hold_open and vangers.rules.devices.door_can_close(mode, lock_flags) then
		result.mode = vangers.rules.devices.door_mode.wait
		result.deactivate = true
		result.process = true
		result.sound = true
	end
	return result
end

-- Impulse escave/spot latch. door_processing is DoorLink->ProcessFlag ~= 0.
function vangers.rules.devices.impulse_escave_tick(
	frozen,
	use_flag,
	action_flag,
	door_processing,
	door_mode
)
	local result = {
		use_flag = use_flag,
		action_flag = action_flag,
		release = false,
		lock = false,
		close_door = false,
		disable_impulse = false,
		enable_action = false,
		disable_action = false,
	}
	if frozen then
		if use_flag ~= 0 then
			result.release = true
			result.use_flag = 0
			result.disable_impulse = true
			result.action_flag = false
		end
		return result
	end
	if use_flag == 0 then
		if door_mode ~= vangers.rules.devices.door_mode.wait then
			result.lock = true
			result.use_flag = 1
		end
	elseif use_flag == 1 then
		if
			door_mode == vangers.rules.devices.door_mode.wait
			and not door_processing
		then
			result.release = true
			result.use_flag = 0
			result.disable_impulse = true
		elseif
			action_flag
			and not door_processing
			and door_mode == vangers.rules.devices.door_mode.open
		then
			result.close_door = true
		end
		result.action_flag = false
	elseif use_flag == 2 then
		if
			door_mode == vangers.rules.devices.door_mode.wait
			and not door_processing
		then
			result.release = true
			result.use_flag = 0
			result.disable_impulse = true
		end
		result.action_flag = false
	end
	return result
end

function vangers.rules.devices.impulse_spot_tick(
	frozen,
	use_flag,
	door_processing,
	door_mode
)
	local result = {
		use_flag = use_flag,
		release = false,
		lock = false,
		close_door = false,
		disable_impulse = false,
		enable_action = false,
		disable_action = false,
	}
	if frozen then
		if use_flag ~= 0 then
			result.release = true
			result.use_flag = 0
			result.disable_impulse = true
			result.enable_action = true
		end
		return result
	end
	if use_flag == 0 then
		if door_mode ~= vangers.rules.devices.door_mode.wait then
			result.lock = true
			result.use_flag = 1
			result.disable_action = true
		end
	elseif use_flag == 1 then
		if
			door_mode == vangers.rules.devices.door_mode.wait
			and not door_processing
		then
			result.release = true
			result.use_flag = 0
			result.enable_action = true
		end
	elseif use_flag == 2 then
		if
			door_mode == vangers.rules.devices.door_mode.wait
			and not door_processing
		then
			result.release = true
			result.use_flag = 0
			result.disable_impulse = true
			result.enable_action = true
		end
	end
	return result
end

-- Advances the sign-play sequencer. Delays are already converted to ticks.
function vangers.rules.devices.sign_play_tick(
	frozen,
	go_finish,
	mode,
	time,
	replay_count,
	num_replay,
	active_ticks,
	deactive_ticks
)
	local result = {
		mode = mode,
		time = time,
		replay_count = replay_count,
		activate = false,
		deactivate = false,
		reset = false,
		sound = false,
	}
	if frozen then
		result.reset = mode ~= vangers.rules.devices.door_mode.wait
		result.mode = vangers.rules.devices.door_mode.wait
		result.time = 0
		return result
	end
	if mode ~= vangers.rules.devices.door_mode.open or not go_finish then
		return result
	end
	if replay_count >= num_replay then
		result.mode = vangers.rules.devices.door_mode.wait
		return result
	end
	if time > 0 then
		result.time = time - 1
		return result
	end
	if replay_count & 1 == 1 then
		result.activate = true
		result.time = active_ticks
	else
		result.deactivate = true
		result.time = deactive_ticks
	end
	result.replay_count = replay_count + 1
	result.sound = true
	return result
end

-- Advances the cyclic sensor mode machine by one finished-animation tick.
-- Geometry/frozen checks stay in the caller.
function vangers.rules.devices.cyclic_tick(
	mode,
	time,
	deactive_time,
	active_time,
	time_coefficient
)
	local result = {
		mode = mode,
		time = time,
		activate = false,
		deactivate = false,
		sound = false,
	}
	if mode == vangers.rules.devices.cyclic_mode.accept_process then
		result.time = time + 1
		if result.time >= vangers.rules.devices.cyclic_delay(deactive_time, time_coefficient) then
			result.mode = vangers.rules.devices.cyclic_mode.accept_delay
			result.time = 0
			result.activate = true
			result.sound = true
		end
	elseif mode == vangers.rules.devices.cyclic_mode.accept_delay then
		result.mode = vangers.rules.devices.cyclic_mode.accept_process_end
	elseif mode == vangers.rules.devices.cyclic_mode.accept_process_end then
		result.time = time + 1
		if result.time >= vangers.rules.devices.cyclic_delay(active_time, time_coefficient) then
			result.mode = vangers.rules.devices.cyclic_mode.send_process
			result.time = 0
			result.deactivate = true
			result.sound = true
		end
	elseif mode == vangers.rules.devices.cyclic_mode.send_process then
		result.mode = vangers.rules.devices.cyclic_mode.accept_process
	end
	return result
end

vangers.rules.devices.elevator_action = {
	none = "none",
	release = "release",
	lock = "lock",
	close_door = "close_door",
}

-- Elevator center logic. door_has_touch is DoorLink->NumTouchObject != 0,
-- door_processing is DoorLink->ProcessFlag != 0.
function vangers.rules.devices.tick_elevator(
	use_flag,
	action_flag,
	door_has_touch,
	door_processing,
	door_mode
)
	assert(type(use_flag) == "boolean", "use_flag must be a boolean")
	assert(type(action_flag) == "boolean", "action_flag must be a boolean")
	assert(type(door_has_touch) == "boolean", "door_has_touch must be a boolean")
	assert(type(door_processing) == "boolean", "door_processing must be a boolean")
	assert(math.type(door_mode) == "integer", "door_mode must be an integer")

	if use_flag then
		if not door_has_touch then
			return vangers.rules.devices.elevator_action.release
		end
		if
			action_flag
			and not door_processing
			and door_mode == vangers.rules.devices.door_mode.open
		then
			return vangers.rules.devices.elevator_action.close_door
		end
		return vangers.rules.devices.elevator_action.none
	end
	if door_has_touch then
		return vangers.rules.devices.elevator_action.lock
	end
	return vangers.rules.devices.elevator_action.none
end

-- Escave center logic. last_open is the Active() latch cleared each tick.
function vangers.rules.devices.tick_escave(use_flag, door_processing, door_mode, last_open)
	assert(type(use_flag) == "boolean", "use_flag must be a boolean")
	assert(type(door_processing) == "boolean", "door_processing must be a boolean")
	assert(math.type(door_mode) == "integer", "door_mode must be an integer")
	assert(type(last_open) == "boolean", "last_open must be a boolean")

	if use_flag then
		if
			door_mode == vangers.rules.devices.door_mode.wait
			and not door_processing
			and not last_open
		then
			return vangers.rules.devices.elevator_action.release
		end
		return vangers.rules.devices.elevator_action.none
	end
	if door_mode ~= vangers.rules.devices.door_mode.wait then
		return vangers.rules.devices.elevator_action.lock
	end
	return vangers.rules.devices.elevator_action.none
end
