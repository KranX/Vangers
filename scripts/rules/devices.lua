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
