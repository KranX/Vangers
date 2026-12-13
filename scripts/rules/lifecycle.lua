-- Legacy pickup/drop/use lifecycle plans. C++ still owns world objects and
-- ActInt buffers; these functions decide whether a lifecycle command is valid
-- and which slot/effect it maps to.
vangers.rules = vangers.rules or {}
vangers.rules.lifecycle = vangers.rules.lifecycle or {}

local lifecycle = vangers.rules.lifecycle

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

-- Legacy slot fit: an item of `size` occupies a slot; unused capacity of a
-- smaller slot spills into the next. Mirrors vangers::uvs::FitsItemBox.
function lifecycle.fits_box(box, used, size, count)
	assert(type(box) == "table" and #box == 4, "box must contain four slots")
	assert(type(used) == "table" and #used == 4, "used must contain four slots")
	check_integer(size, "item size", 0)
	check_integer(count, "item count", 0)
	if size > 3 then
		return false
	end
	local capacity = { box[1], box[2], box[3], box[4] }
	local occupied = { used[1], used[2], used[3], used[4] }
	occupied[size + 1] = occupied[size + 1] + count
	for slot = 1, 4 do
		if occupied[slot] > capacity[slot] then
			return false
		end
		if slot < 4 then
			capacity[slot + 1] = capacity[slot + 1] + capacity[slot] - occupied[slot]
		end
	end
	return true
end

-- Pickup plan: `existing` is the number of already owned items of this type.
-- Returns the target slot (0-based) and the remaining count to create.
function lifecycle.plan_pickup(box, used, size, count, existing)
	assert(type(existing) == "table" or existing == nil, "existing must be a table")
	local plan = {
		allowed = lifecycle.fits_box(box, used, size, count),
		slot = -1,
		create = 0,
		stack = 0,
	}
	if not plan.allowed then
		return plan
	end
	local stack = existing and existing.count or 0
	local max_stack = existing and existing.max or 0
	if stack > 0 and (max_stack == 0 or stack + count <= max_stack) then
		plan.stack = count
		plan.slot = existing.slot or -1
		return plan
	end
	plan.create = count
	return plan
end

-- Drop plan: remove up to `count` owned instances; dropping more than owned is
-- rejected atomically.
function lifecycle.plan_drop(owned, count)
	check_integer(owned, "owned count", 0)
	check_integer(count, "drop count", 1)
	if count > owned then
		return { allowed = false, remaining = owned }
	end
	return { allowed = true, remaining = owned - count }
end

lifecycle.use_effect = {
	none = "none",
	fire = "fire",
	reload = "reload",
	heal = "heal",
	scan = "scan",
	deploy = "deploy",
}

-- Use plan. `kind` is fire/reload/heal/scan/deploy; `timer` is the item
-- cooldown, `charge` its remaining charge and `energy` the owner resource.
function lifecycle.plan_use(kind, timer, charge, energy, minimum_energy)
	assert(lifecycle.use_effect[kind] ~= nil or kind == "device", "unknown use kind")
	check_integer(timer or 0, "use timer", 0)
	check_integer(charge or 0, "use charge", 0)
	check_integer(energy or 0, "use energy", 0)
	check_integer(minimum_energy or 0, "minimum energy", 0)
	if kind == "reload" and charge == 0 then
		return { allowed = false, effect = lifecycle.use_effect.none, reason = "empty" }
	end
	if kind ~= "reload" and timer > 0 then
		return { allowed = false, effect = lifecycle.use_effect.none, reason = "cooldown" }
	end
	if kind ~= "reload" and energy < minimum_energy then
		return { allowed = false, effect = lifecycle.use_effect.none, reason = "energy" }
	end
	local effect = lifecycle.use_effect[kind] or lifecycle.use_effect.deploy
	return {
		allowed = true,
		effect = effect,
		timer_after = 0,
		charge_after = charge > 0 and charge - 1 or 0,
		reason = "ok",
	}
end
