-- Item rules used by the data/shadow tests. This is the first migrated
-- gameplay formula; keep it small until the C++ shadow harness is green.
vangers.rules = vangers.rules or {}
vangers.rules.items = vangers.rules.items or {}

function vangers.rules.items.stowage(item_id)
	local item = vangers.data.item(item_id)
	if not item then
		return 0
	end
	return item.size * math.max(1, item.count)
end

-- Device/effect timer: decrement while positive; the second result reports
-- expiry at zero. Mirrors core::TickItemTimer.
function vangers.rules.items.tick_timer(time)
	if time > 0 then
		time = time - 1
	end
	return time, time <= 0
end

-- Legacy gun-slot selection: consider candidates in order, prefer the smallest
-- fitting size id and let later equal-power candidates win. Returns the 1-based
-- candidate index or nil.
function vangers.rules.items.select_weapon(slot_size, candidates)
	assert(math.type(slot_size) == "integer", "slot size must be an integer")
	assert(type(candidates) == "table", "candidates must be a table")
	if #candidates == 0 then
		return nil
	end

	local selected = nil
	local best_size = 0
	local best_power = 0
	for index, candidate in ipairs(candidates) do
		assert(type(candidate) == "table", "candidate must be a table")
		assert(
			math.type(candidate.size_id) == "integer",
			"candidate size_id must be an integer"
		)
		assert(
			math.type(candidate.power) == "integer",
			"candidate power must be an integer"
		)
		if candidate.size_id >= best_size and candidate.power >= best_power then
			if candidate.size_id > 0 then
				if candidate.size_id <= slot_size then
					selected = index
					best_size = candidate.size_id
					best_power = candidate.power
				end
			elseif slot_size == 0 then
				selected = index
				best_size = 0
				best_power = candidate.power
			end
		end
	end
	return selected
end

-- Degradator hypnotise effect: half scale, integer division.
function vangers.rules.items.halve_scale(original_scale_size)
	return original_scale_size // 2
end

-- Per-tick weapon contribution: power divided by wait time, or the plain
-- power when there is no wait time.
function vangers.rules.items.weapon_rate(power, wait_time)
	assert(math.type(power) == "integer", "power must be an integer")
	assert(math.type(wait_time) == "integer", "wait_time must be an integer")
	if wait_time == 0 then
		return power
	end
	return power // wait_time
end

-- Legacy LowAmmo latch: every occupied gun slot is empty.
function vangers.rules.items.all_guns_empty(empty_slots, occupied_slots)
	assert(math.type(empty_slots) == "integer", "empty_slots must be an integer")
	assert(math.type(occupied_slots) == "integer", "occupied_slots must be an integer")
	return empty_slots == occupied_slots
end

-- GunSlot::Fire/RemoteFire precheck.
function vangers.rules.items.can_start_gun_fire(ready, beebonation, external_draw)
	assert(type(ready) == "boolean", "ready must be a boolean")
	assert(type(beebonation) == "boolean", "beebonation must be a boolean")
	assert(type(external_draw) == "boolean", "external_draw must be a boolean")
	return ready and not beebonation and external_draw
end

vangers.rules.items.gun_target_source = {
	none = "none",
	locator = "locator",
	ai = "ai",
}

-- GunSlot::Quant rocket-like target choice.
function vangers.rules.items.select_gun_target_source(active, locator_present, ai_target_present)
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(locator_present) == "boolean", "locator_present must be a boolean")
	assert(type(ai_target_present) == "boolean", "ai_target_present must be a boolean")
	local source = vangers.rules.items.gun_target_source
	if active then
		if locator_present then
			return source.locator
		end
		return source.none
	end
	if ai_target_present then
		return source.ai
	end
	return source.none
end

-- GunSlot::Quant jump-ball tape count.
function vangers.rules.items.plan_gun_tape_count(control_mode, tape_size)
	assert(type(control_mode) == "boolean", "control_mode must be a boolean")
	assert(math.type(tape_size) == "integer", "tape_size must be an integer")
	if control_mode then
		return tape_size
	end
	return 1
end

-- GunSlot::Quant fire/wait phase. A firing slot consumes the shot and resets
-- its timer; a waiting slot advances and becomes ready past wait_time.
function vangers.rules.items.plan_gun_slot_tick(fire_status, wait_status, time, wait_time)
	assert(type(fire_status) == "boolean", "fire_status must be a boolean")
	assert(type(wait_status) == "boolean", "wait_status must be a boolean")
	assert(math.type(time) == "integer", "time must be an integer")
	assert(math.type(wait_time) == "integer", "wait_time must be an integer")
	local plan = { fire = false, time = time, ready = false }
	if fire_status then
		plan.fire = true
		plan.time = 0
		return plan
	end
	if wait_status then
		plan.time = time + 1
		plan.ready = plan.time > wait_time
	end
	return plan
end

vangers.rules.items.gun_ammo_action = {
	none = "none",
	fire = "fire",
	reload_primary = "reload_primary",
	reload_secondary = "reload_secondary",
}

-- Ammo gate for guns with primary/secondary ammo devices. A non-positive ammo
-- count requests a reload.
function vangers.rules.items.decide_gun_ammo(ammo, primary_available, secondary_available)
	assert(math.type(ammo) == "integer", "ammo must be an integer")
	assert(type(primary_available) == "boolean", "primary_available must be a boolean")
	assert(type(secondary_available) == "boolean", "secondary_available must be a boolean")
	local action = vangers.rules.items.gun_ammo_action
	if ammo > 0 then
		return action.fire
	end
	if primary_available then
		return action.reload_primary
	end
	if secondary_available then
		return action.reload_secondary
	end
	return action.none
end

-- Terminator only fires while the owner touches the ground.
function vangers.rules.items.can_terminator_fire(ground_contact)
	assert(type(ground_contact) == "boolean", "ground_contact must be a boolean")
	return ground_contact
end

vangers.rules.items.terminator_ammo_outcome = {
	none = "none",
	replace_spare = "replace_spare",
	close = "close",
}

-- After a Terminator shot, an empty magazine swaps in another Terminator
-- device or destroys the gun and closes the slot.
function vangers.rules.items.plan_terminator_ammo_out(ammo, has_spare)
	assert(math.type(ammo) == "integer", "ammo must be an integer")
	assert(type(has_spare) == "boolean", "has_spare must be a boolean")
	local outcome = vangers.rules.items.terminator_ammo_outcome
	if ammo > 0 then
		return outcome.none
	end
	if has_spare then
		return outcome.replace_spare
	end
	return outcome.close
end

vangers.rules.items.beebbanoza_shot = {
	none = "none",
	fire = "fire",
	spend_five_and_fire = "spend_five_and_fire",
}

-- An active gamer needs more than five hot bugs and spends five per shot;
-- every other owner fires for free.
function vangers.rules.items.plan_beebbanoza_shot(active_gamer, hot_bugs)
	assert(type(active_gamer) == "boolean", "active_gamer must be a boolean")
	assert(math.type(hot_bugs) == "integer", "hot_bugs must be an integer")
	local shot = vangers.rules.items.beebbanoza_shot
	if not active_gamer then
		return shot.fire
	end
	if hot_bugs > 5 then
		return shot.spend_five_and_fire
	end
	return shot.none
end

vangers.rules.items.gun_device_timer_action = {
	none = "none",
	discharge = "discharge",
	charge = "charge",
}

-- GunDevice::Quant: an expired charged device becomes empty; an empty device
-- recharges while its timer runs.
function vangers.rules.items.plan_gun_device_timer(expired, charged_device, empty_device)
	assert(type(expired) == "boolean", "expired must be a boolean")
	assert(type(charged_device) == "boolean", "charged_device must be a boolean")
	assert(type(empty_device) == "boolean", "empty_device must be a boolean")
	local action = vangers.rules.items.gun_device_timer_action
	if expired and charged_device then
		return action.discharge
	end
	if empty_device then
		return action.charge
	end
	return action.none
end

-- uvsVanger::addInventory starting inventory gates.
function vangers.rules.items.inventory_grant_allowed(raffa)
	assert(type(raffa) == "boolean", "raffa must be a boolean")
	return not raffa
end

function vangers.rules.items.inventory_grants_radar(killer, caravan, ranger, thief)
	assert(type(killer) == "boolean", "killer must be a boolean")
	assert(type(caravan) == "boolean", "caravan must be a boolean")
	assert(type(ranger) == "boolean", "ranger must be a boolean")
	assert(type(thief) == "boolean", "thief must be a boolean")
	return killer or caravan or ranger or thief
end

function vangers.rules.items.inventory_grants_copte(roll_zero, item_here)
	assert(type(roll_zero) == "boolean", "roll_zero must be a boolean")
	assert(type(item_here) == "boolean", "item_here must be a boolean")
	return roll_zero and item_here
end

-- Legacy rejection sampler over a deterministic roll list. Returns the first
-- stocked index or -1 when the rolls are exhausted.
function vangers.rules.items.select_stocked_slot(stocked, rolls)
	assert(type(stocked) == "table", "stocked must be a table")
	assert(type(rolls) == "table", "rolls must be a table")
	for i = 1, #rolls do
		local index = rolls[i]
		if index >= 0 and stocked[index + 1] then
			return index
		end
	end
	return -1
end

vangers.rules.items.killer_loadout = { heavy = 1, light = 2, ammo = 10 }

-- GunDevice::DeviceQuant HYPNOTISE branch.
function vangers.rules.items.plan_hypnotise_device(amputator, degradator, expired)
	assert(type(amputator) == "boolean", "amputator must be a boolean")
	assert(type(degradator) == "boolean", "degradator must be a boolean")
	assert(type(expired) == "boolean", "expired must be a boolean")
	local plan = {
		hold = amputator or degradator,
		deform = false,
		reset_scale = false,
		release_control = false,
		discharge = false,
	}
	if plan.hold and expired then
		plan.deform = true
		plan.reset_scale = degradator
		plan.release_control = amputator
		plan.discharge = true
	end
	return plan
end

-- VangerFunctionType::Quant expiry: each function id clears its state.
function vangers.rules.items.plan_function_expiry(
	palladium,
	molerizator,
	scale,
	unvisible,
	prepassage,
	beeb_nation,
	beebos_dance,
	open_spods,
	item_fall
)
	assert(type(palladium) == "boolean", "palladium must be a boolean")
	assert(type(molerizator) == "boolean", "molerizator must be a boolean")
	assert(type(scale) == "boolean", "scale must be a boolean")
	assert(type(unvisible) == "boolean", "unvisible must be a boolean")
	assert(type(prepassage) == "boolean", "prepassage must be a boolean")
	assert(type(beeb_nation) == "boolean", "beeb_nation must be a boolean")
	assert(type(beebos_dance) == "boolean", "beebos_dance must be a boolean")
	assert(type(open_spods) == "boolean", "open_spods must be a boolean")
	assert(type(item_fall) == "boolean", "item_fall must be a boolean")
	return {
		stop_barrier = palladium,
		clear_molerizator = molerizator,
		restore_scale = scale,
		normal_draw = unvisible,
		restore_external_draw = prepassage,
		unconvert_beeb = beeb_nation,
		clear_insect_target = beebos_dance,
		enable_xplo = open_spods,
		drop_devices = item_fall,
	}
end

-- GunDevice::DeviceOut while its timer runs: amputator creates a deform;
-- degradator first restores the owner scale, then creates the deform.
function vangers.rules.items.plan_gun_device_out(timer_active, amputator, degradator)
	assert(type(timer_active) == "boolean", "timer_active must be a boolean")
	assert(type(amputator) == "boolean", "amputator must be a boolean")
	assert(type(degradator) == "boolean", "degradator must be a boolean")
	local plan = { restore_scale = false, create_deform = false }
	plan.create_deform = timer_active and (amputator or degradator)
	plan.restore_scale = plan.create_deform and degradator
	return plan
end

-- StuffObject presence visuals.
function vangers.rules.items.device_archimedean(kernoboo_or_pipetka)
	assert(type(kernoboo_or_pipetka) == "boolean", "kernoboo_or_pipetka must be a boolean")
	if kernoboo_or_pipetka then
		return 255
	end
	return 0
end

function vangers.rules.items.device_modulation_for_passenger(passenger_good)
	assert(type(passenger_good) == "boolean", "passenger_good must be a boolean")
	return passenger_good
end

function vangers.rules.items.device_creates_artefact_target(protractor_family)
	assert(type(protractor_family) == "boolean", "protractor_family must be a boolean")
	return protractor_family
end
