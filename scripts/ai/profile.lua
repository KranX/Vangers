-- InitAI shape/profile decision. Factor order is preserved because the C++
-- FactorOpen calls overwrite profile fields.
vangers.ai = vangers.ai or {}
local profile = vangers.ai.profile or {}
vangers.ai.profile = profile

profile.shape = {
	gamer = 1,
	bunch_slave = 2,
	ranger = 4,
	thief = 5,
	killer = 6,
	gamer_slave = 8,
}

profile.action = {
	brake = 0,
	auto = 1,
	slave = 3,
	racer = 4,
	farmer = 5,
	ranger = 6,
	thief = 7,
}

profile.item = {
	none = -1,
	eleech = 0,
	kernoboo = 1,
	pipetka = 2,
	weezyk = 3,
}

profile.factor = {
	alarm_freezer = 0,
	alarm_normal = 1,
	alarm_funk = 2,
	target_mono = 3,
	target_freezer = 4,
	other = 5,
	racer = 6,
	ranger = 7,
	thief = 8,
	killer = 9,
	transport = 10,
	other_gamer = 11,
	alarm_gamer = 12,
}

profile.status = {
	other = 0,
	race = 1,
	race_hunter = 2,
}

local function make(action, first_item, factors)
	return {
		vanger_radius = 400,
		item_radius = 400,
		first_item = first_item,
		second_item = profile.item.none,
		action = action,
		factors = factors,
	}
end

function profile.choose(
	shape,
	raffa_gun,
	status,
	glorx_cycle,
	glorx_cycle_one,
	farmer_roll_zero
)
	assert(math.type(shape) == "integer", "shape must be an integer")
	assert(type(raffa_gun) == "boolean", "raffa_gun must be a boolean")
	assert(math.type(status) == "integer", "status must be an integer")
	assert(type(glorx_cycle) == "boolean", "glorx_cycle must be a boolean")
	assert(type(glorx_cycle_one) == "boolean", "glorx_cycle_one must be a boolean")
	assert(type(farmer_roll_zero) == "boolean", "farmer_roll_zero must be a boolean")

	local f = profile.factor
	if shape == profile.shape.gamer_slave then
		return make(profile.action.brake, profile.item.none, {
			f.transport, f.alarm_normal, f.target_mono, f.other,
		})
	elseif shape == profile.shape.gamer then
		return make(profile.action.auto, profile.item.none, {
			f.killer, f.alarm_gamer, f.target_mono, f.other_gamer,
		})
	elseif shape == profile.shape.killer then
		return make(profile.action.ranger, profile.item.none, {
			f.killer, f.alarm_freezer, f.target_mono, f.other,
		})
	elseif shape == profile.shape.thief then
		return make(profile.action.thief, profile.item.none, {
			f.thief, f.alarm_funk, f.target_mono, f.other,
		})
	end

	if raffa_gun then
		return make(profile.action.racer, profile.item.none, {
			f.transport, f.alarm_funk, f.target_mono, f.other,
		})
	end

	if status == profile.status.race then
		return make(profile.action.racer, profile.item.eleech, {
			f.racer, f.alarm_normal, f.target_mono, f.other,
		})
	elseif status == profile.status.race_hunter then
		return make(profile.action.racer, profile.item.weezyk, {
			f.racer, f.alarm_normal, f.target_mono, f.other,
		})
	end

	if glorx_cycle and farmer_roll_zero then
		return make(
			profile.action.farmer,
			glorx_cycle_one and profile.item.pipetka or profile.item.kernoboo,
			{ f.racer, f.alarm_normal, f.target_mono, f.other }
		)
	end

	if shape == profile.shape.ranger then
		return make(profile.action.ranger, profile.item.none, {
			f.ranger, f.alarm_freezer, f.target_freezer, f.other,
		})
	end

	return make(profile.action.slave, profile.item.none, {
		f.transport, f.alarm_normal, f.target_mono, f.other,
	})
end
