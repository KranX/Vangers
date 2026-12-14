-- Item rules used by the data/shadow tests. This is the first migrated
-- gameplay formula; keep it small until the C++ shadow harness is green.
vangers.rules = vangers.rules or {}
vangers.rules.items = vangers.rules.items or {}

function vangers.rules.items.stowage(item_id)
	local item = vangers.content.data.item(item_id)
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

-- VangerUnit::WeaponGenerator attack radius.
function vangers.rules.items.weapon_attack_range(lifetime, frame_normal, speed)
	assert(math.type(lifetime) == "integer", "lifetime must be an integer")
	assert(type(frame_normal) == "number", "frame_normal must be a number")
	assert(math.type(speed) == "integer", "speed must be an integer")
	local value = lifetime * frame_normal * speed
	if value >= 0 then
		return math.floor(value + 0.5)
	end
	return math.ceil(value - 0.5)
end

-- VangerUnit::ShellUpdate compact status.
function vangers.rules.items.pack_shell_status(energy, max_energy, armor, max_armor)
	assert(math.type(energy) == "integer", "energy must be an integer")
	assert(math.type(max_energy) == "integer", "max_energy must be an integer")
	assert(math.type(armor) == "integer", "armor must be an integer")
	assert(math.type(max_armor) == "integer", "max_armor must be an integer")
	if max_energy <= 0 or max_armor <= 0 then
		return armor > 0 and 16 or 0
	end
	local status = ((15 * energy) // max_energy) |
		(((15 * armor) // max_armor) << 4)
	if armor > 0 then
		status = status | 16
	end
	return status
end

-- VangerUnit::MapQuant mole sensor refresh.
function vangers.rules.items.plan_mole_sensor(mole_on, last_mole, sensor_enable, enable_ticks, radius)
	assert(math.type(mole_on) == "integer", "mole_on must be an integer")
	assert(math.type(last_mole) == "integer", "last_mole must be an integer")
	assert(math.type(sensor_enable) == "integer", "sensor_enable must be an integer")
	assert(math.type(enable_ticks) == "integer", "enable_ticks must be an integer")
	assert(math.type(radius) == "integer", "radius must be an integer")
	local plan = {
		set_point2 = false,
		point2_radius = 0,
		set_sensor_enable = false,
		sensor_enable = sensor_enable,
		decrement_sensor = false,
	}
	if last_mole == 256 and mole_on ~= 256 then
		plan.set_point2 = true
		plan.point2_radius = radius < 40 and radius or 40
		plan.set_sensor_enable = true
		plan.sensor_enable = enable_ticks
		return plan
	end
	if sensor_enable > 0 then
		plan.sensor_enable = sensor_enable - 1
		plan.decrement_sensor = true
	end
	return plan
end

-- VangerUnit::MoleProcessQuant trail stepping.
function vangers.rules.items.plan_mole_trail(
	trail_valid,
	step,
	trail_ticks,
	moved_from_prev,
	moved_from_trail_prev
)
	assert(type(trail_valid) == "boolean", "trail_valid must be a boolean")
	assert(math.type(step) == "integer", "step must be an integer")
	assert(math.type(trail_ticks) == "integer", "trail_ticks must be an integer")
	assert(type(moved_from_prev) == "boolean", "moved_from_prev must be a boolean")
	assert(type(moved_from_trail_prev) == "boolean", "moved_from_trail_prev must be a boolean")
	local plan = {
		immediate = false,
		early_return = false,
		make_mole = false,
		set_prev_prev = false,
		set_prev_current = false,
		valid = false,
		step = 0,
	}
	if trail_ticks <= 1 then
		plan.immediate = true
		plan.early_return = true
		plan.make_mole = moved_from_prev
		return plan
	end
	if not trail_valid then
		plan.set_prev_prev = true
		plan.valid = true
		plan.step = 1
		if plan.step < trail_ticks then
			plan.early_return = true
			return plan
		end
	else
		plan.step = step + 1
		if plan.step < trail_ticks then
			plan.early_return = true
			return plan
		end
	end
	plan.step = 0
	plan.make_mole = moved_from_trail_prev
	plan.set_prev_current = true
	return plan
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

-- VangerFunctionType::Quant active motion/scale branches.
function vangers.rules.items.plan_function_active_motion(
	jesteroid,
	molerizator,
	scale_up_id,
	scale_down_id,
	beebos_dance,
	prepassage,
	active,
	after_signator_delay,
	at_signator_start,
	molerizator_before_dust,
	molerizator_mole_on,
	z
)
	assert(type(jesteroid) == "boolean", "jesteroid must be a boolean")
	assert(type(molerizator) == "boolean", "molerizator must be a boolean")
	assert(type(scale_up_id) == "boolean", "scale_up_id must be a boolean")
	assert(type(scale_down_id) == "boolean", "scale_down_id must be a boolean")
	assert(type(beebos_dance) == "boolean", "beebos_dance must be a boolean")
	assert(type(prepassage) == "boolean", "prepassage must be a boolean")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(after_signator_delay) == "boolean", "after_signator_delay must be a boolean")
	assert(type(at_signator_start) == "boolean", "at_signator_start must be a boolean")
	assert(type(molerizator_before_dust) == "boolean", "molerizator_before_dust must be a boolean")
	assert(type(molerizator_mole_on) == "boolean", "molerizator_mole_on must be a boolean")
	assert(math.type(z) == "integer", "z must be an integer")
	local plan = {
		jesteroid_impulse = false,
		jesteroid_upward = false,
		molerizator_hold = false,
		molerizator_place = false,
		molerizator_start = false,
		scale_up = false,
		scale_down = false,
		beebos_target = false,
		prepassage_start = false,
	}
	if not active then
		return plan
	end
	if jesteroid and after_signator_delay then
		plan.jesteroid_impulse = true
		plan.jesteroid_upward = z < 400
	end
	if molerizator then
		if after_signator_delay then
			if not molerizator_mole_on then
				plan.molerizator_hold = true
				plan.molerizator_place = molerizator_before_dust
			end
		elseif at_signator_start then
			plan.molerizator_start = true
		end
	end
	plan.scale_up = scale_up_id and at_signator_start
	plan.scale_down = scale_down_id and at_signator_start
	plan.beebos_target = beebos_dance and at_signator_start
	plan.prepassage_start = prepassage and at_signator_start
	return plan
end

-- VangerFunctionType::Quant active mechanical/visual branches.
function vangers.rules.items.plan_function_active_mechanics(
	item_fall,
	beeb_nation,
	unvisible,
	fire_garden,
	palladium,
	active,
	is_active_gamer,
	at_sky_quake,
	at_sky_quake_delay,
	before_sky_quake_delay,
	at_signator_start,
	fire_garden_step
)
	assert(type(item_fall) == "boolean", "item_fall must be a boolean")
	assert(type(beeb_nation) == "boolean", "beeb_nation must be a boolean")
	assert(type(unvisible) == "boolean", "unvisible must be a boolean")
	assert(type(fire_garden) == "boolean", "fire_garden must be a boolean")
	assert(type(palladium) == "boolean", "palladium must be a boolean")
	assert(type(active) == "boolean", "active must be a boolean")
	assert(type(is_active_gamer) == "boolean", "is_active_gamer must be a boolean")
	assert(type(at_sky_quake) == "boolean", "at_sky_quake must be a boolean")
	assert(type(at_sky_quake_delay) == "boolean", "at_sky_quake_delay must be a boolean")
	assert(type(before_sky_quake_delay) == "boolean", "before_sky_quake_delay must be a boolean")
	assert(type(at_signator_start) == "boolean", "at_signator_start must be a boolean")
	assert(type(fire_garden_step) == "boolean", "fire_garden_step must be a boolean")
	local plan = {
		item_fall_quake = false,
		beeb_nation_quake = false,
		beeb_nation_convert = false,
		unvisible_quake = false,
		unvisible_cloak = false,
		fire_garden_quake = false,
		fire_garden_spawn = false,
		palladium_start = false,
	}
	if not active then
		return plan
	end
	plan.item_fall_quake = item_fall and is_active_gamer and at_sky_quake
	if beeb_nation then
		if at_sky_quake then
			plan.beeb_nation_quake = is_active_gamer
		else
			plan.beeb_nation_convert = at_sky_quake_delay
		end
	end
	if unvisible then
		if at_sky_quake then
			plan.unvisible_quake = is_active_gamer
		else
			plan.unvisible_cloak = at_sky_quake_delay
		end
	end
	if fire_garden then
		if before_sky_quake_delay then
			plan.fire_garden_quake = is_active_gamer and at_sky_quake
		else
			plan.fire_garden_spawn = fire_garden_step
		end
	end
	plan.palladium_start = palladium and at_signator_start
	return plan
end

vangers.rules.items.beeb_body_color = {
	green = "green",
	red = "red",
	blue = "blue",
	yellow = "yellow",
	crimson = "crimson",
	gray = "gray",
	rotten = "rotten",
	material3 = "material3",
	material1 = "material1",
	material0 = "material0",
}

local beeb_colors = {
	[0] = vangers.rules.items.beeb_body_color.green,
	[1] = vangers.rules.items.beeb_body_color.red,
	[2] = vangers.rules.items.beeb_body_color.blue,
	[3] = vangers.rules.items.beeb_body_color.yellow,
	[4] = vangers.rules.items.beeb_body_color.crimson,
	[5] = vangers.rules.items.beeb_body_color.gray,
	[6] = vangers.rules.items.beeb_body_color.rotten,
	[7] = vangers.rules.items.beeb_body_color.material3,
	[8] = vangers.rules.items.beeb_body_color.material1,
	[9] = vangers.rules.items.beeb_body_color.material0,
}

-- Beeb-nation conversion color from the mechos color index (0..9).
function vangers.rules.items.beeb_body_color_from_mechos(color)
	assert(math.type(color) == "integer", "color must be an integer")
	return beeb_colors[color]
end

-- VangerUnit::ItemQuant energy regeneration and drop-device discharge.
function vangers.rules.items.plan_energy_regen(
	energy,
	max_energy,
	regen,
	drop_energy,
	drop_time,
	delay_drop,
	has_devices,
	active
)
	assert(math.type(energy) == "integer", "energy must be an integer")
	assert(math.type(max_energy) == "integer", "max_energy must be an integer")
	assert(math.type(regen) == "integer", "regen must be an integer")
	assert(math.type(drop_energy) == "integer", "drop_energy must be an integer")
	assert(math.type(drop_time) == "integer", "drop_time must be an integer")
	assert(math.type(delay_drop) == "integer", "delay_drop must be an integer")
	assert(type(has_devices) == "boolean", "has_devices must be a boolean")
	assert(type(active) == "boolean", "active must be a boolean")
	local plan = {
		energy = energy,
		drop_time = drop_time,
		discharge = false,
		use_last_device = false,
	}
	if energy >= max_energy then
		plan.energy = max_energy
		return plan
	end
	plan.energy = energy + regen
	if plan.energy >= max_energy then
		plan.energy = max_energy
		return plan
	end
	plan.drop_time = drop_time - 1
	if plan.energy < drop_energy and plan.drop_time <= 0 then
		plan.drop_time = delay_drop
		plan.discharge = has_devices
		plan.use_last_device = active
	end
	return plan
end

-- VangerUnit::ItemQuant Gluek use threshold.
function vangers.rules.items.should_use_gluek(armor, max_armor)
	assert(math.type(armor) == "integer", "armor must be an integer")
	assert(math.type(max_armor) == "integer", "max_armor must be an integer")
	return armor < max_armor // 2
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
