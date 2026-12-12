-- Fly farmer lifetime, movement and corn rules.
vangers.universe = vangers.universe or {}
local fly_farmer = vangers.universe.fly_farmer or {}
vangers.universe.fly_farmer = fly_farmer

fly_farmer.first_time = 200
fly_farmer.live = 5400
fly_farmer.corn_delta = 512

-- Moves a fly farmer and advances its lifetime. `corn_check` tells the caller
-- to roll RND(144) before growing corn; `remove_check` tells it to roll RND(10)
-- and remove on zero, otherwise removal is unconditional.
function fly_farmer.advance(
	x,
	y,
	x_speed,
	y_speed,
	world_width,
	world_height,
	timer,
	corn
)
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")
	assert(math.type(x_speed) == "integer", "x_speed must be an integer")
	assert(math.type(y_speed) == "integer", "y_speed must be an integer")
	assert(math.type(world_width) == "integer", "world_width must be an integer")
	assert(math.type(world_height) == "integer", "world_height must be an integer")
	assert(math.type(timer) == "integer", "timer must be an integer")
	assert(type(corn) == "boolean", "corn must be a boolean")

	local result = {
		x = x,
		y = y,
		timer = timer + 1,
		corn_check = false,
		remove_check = false,
	}
	if world_width > 0 and world_height > 0 then
		result.x = (x + x_speed) & (world_width - 1)
		result.y = (y + y_speed) & (world_height - 1)
	end
	result.corn_check = result.timer > fly_farmer.first_time and corn
	result.remove_check = result.timer <= fly_farmer.live
	return result
end

-- Adds roll+1 and caps a carried corn stack at 10.
function fly_farmer.corn_stack(current, roll)
	assert(math.type(current) == "integer", "current must be an integer")
	assert(math.type(roll) == "integer", "roll must be an integer")
	local amount = current + roll + 1
	if amount > 10 then
		amount = 10
	end
	return amount
end

-- Nearby vangers accept corn: not the player or a player slave, moving, and
-- bunch slaves only for the beebo color.
function fly_farmer.can_receive_corn(
	is_vanger,
	same_world,
	is_player,
	is_player_slave,
	is_moving,
	is_bunch_slave,
	bunch_color_is_beebo,
	nearby
)
	assert(type(is_vanger) == "boolean", "is_vanger must be a boolean")
	assert(type(same_world) == "boolean", "same_world must be a boolean")
	assert(type(is_player) == "boolean", "is_player must be a boolean")
	assert(type(is_player_slave) == "boolean", "is_player_slave must be a boolean")
	assert(type(is_moving) == "boolean", "is_moving must be a boolean")
	assert(type(is_bunch_slave) == "boolean", "is_bunch_slave must be a boolean")
	assert(
		type(bunch_color_is_beebo) == "boolean",
		"bunch_color_is_beebo must be a boolean"
	)
	assert(type(nearby) == "boolean", "nearby must be a boolean")
	if not is_vanger or not same_world or is_player or is_player_slave or not is_moving then
		return false
	end
	if is_bunch_slave and not bunch_color_is_beebo then
		return false
	end
	return nearby
end

-- Post-move actions. `grow_roll_zero` is only meaningful when corn_check is
-- set and `remove_roll_zero` only when remove_check is set, matching the
-- legacy short-circuit RND calls.
function fly_farmer.decide_quant(
	corn_check,
	remove_check,
	grow_roll_zero,
	remove_roll_zero,
	speed_roll_zero
)
	assert(type(corn_check) == "boolean", "corn_check must be a boolean")
	assert(type(remove_check) == "boolean", "remove_check must be a boolean")
	assert(type(grow_roll_zero) == "boolean", "grow_roll_zero must be a boolean")
	assert(type(remove_roll_zero) == "boolean", "remove_roll_zero must be a boolean")
	assert(type(speed_roll_zero) == "boolean", "speed_roll_zero must be a boolean")
	return {
		grow_corn = corn_check and grow_roll_zero,
		remove_target = not remove_check or remove_roll_zero,
		change_speed = speed_roll_zero,
	}
end
