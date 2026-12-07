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
