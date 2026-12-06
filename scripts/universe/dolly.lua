-- Dolly movement, tail marks and cirt capture strength.
vangers.universe = vangers.universe or {}
local dolly = vangers.universe.dolly or {}
vangers.universe.dolly = dolly

dolly.tail_length = 10
dolly.tail_period = 20
dolly.cirt_range = 32000
dolly.cirt_radius = 4096

-- Moves a dolly with the legacy power-of-two world wrap and advances the tail
-- marker. The caller still rolls RND(128) for a speed change.
function dolly.advance(
	x,
	y,
	x_speed,
	y_speed,
	world_width,
	world_height,
	tail_index,
	tail_counter
)
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")
	assert(math.type(x_speed) == "integer", "x_speed must be an integer")
	assert(math.type(y_speed) == "integer", "y_speed must be an integer")
	assert(math.type(world_width) == "integer", "world_width must be an integer")
	assert(math.type(world_height) == "integer", "world_height must be an integer")
	assert(math.type(tail_index) == "integer", "tail_index must be an integer")
	assert(math.type(tail_counter) == "integer", "tail_counter must be an integer")

	local result = {
		x = x,
		y = y,
		tail_slot = tail_index,
		tail_index = tail_index,
		tail_counter = tail_counter,
		tail_marked = false,
	}
	if world_width > 0 and world_height > 0 then
		result.x = (x + x_speed) & (world_width - 1)
		result.y = (y + y_speed) & (world_height - 1)
	end
	if tail_counter == 0 then
		result.tail_marked = true
		result.tail_index = (tail_index + 1) % dolly.tail_length
		result.tail_counter = 1
	else
		result.tail_counter = tail_counter + 1
		if result.tail_counter == dolly.tail_period then
			result.tail_counter = 0
		end
	end
	return result
end

local function sqrt_floor(value)
	return math.floor(math.sqrt(value))
end

-- Cirt capture strength 0..7 from the closest tail point, packed at
-- dolly_index * 3. tail_x/tail_y are 1-based arrays of equal length.
function dolly.cirt_strength(tail_x, tail_y, x, y, dolly_index)
	assert(type(tail_x) == "table", "tail_x must be a table")
	assert(type(tail_y) == "table", "tail_y must be a table")
	assert(#tail_x == #tail_y, "tail arrays must have the same length")
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")
	assert(math.type(dolly_index) == "integer", "dolly_index must be an integer")

	local range = dolly.cirt_range
	for i = 1, #tail_x do
		assert(math.type(tail_x[i]) == "integer", "tail x must be an integer")
		assert(math.type(tail_y[i]) == "integer", "tail y must be an integer")
		local dx = tail_x[i] - x
		local dy = tail_y[i] - y
		local length = sqrt_floor(dx * dx + dy * dy)
		if length < range then
			range = length
		end
	end

	local band = 0
	if range < dolly.cirt_radius then
		if range >= dolly.cirt_radius // 2 then
			band = 1
		elseif range >= dolly.cirt_radius // 4 then
			band = 2
		elseif range >= dolly.cirt_radius // 6 then
			band = 3
		elseif range >= dolly.cirt_radius // 8 then
			band = 4
		elseif range >= dolly.cirt_radius // 16 then
			band = 5
		elseif range >= dolly.cirt_radius // 40 then
			band = 6
		else
			band = 7
		end
	end
	return band << (dolly_index * 3)
end

dolly.quant_mode = {
	idle = "idle",
	abort = "abort",
	move = "move",
}

-- Quant guard: status 0 moves, CATCH/UNABLE (1/2) idle, other values abort.
function dolly.decide_quant(status)
	assert(math.type(status) == "integer", "status must be an integer")
	if status == 0 then
		return dolly.quant_mode.move
	elseif status == 1 or status == 2 then
		return dolly.quant_mode.idle
	end
	return dolly.quant_mode.abort
end

dolly.target_mode = {
	wander = "wander",
	approach = "approach",
	catch = "catch",
}

-- Active-dolly target choice for the nearest empty conlarver.
function dolly.decide_target(target_found, distance, target_radius)
	assert(type(target_found) == "boolean", "target_found must be a boolean")
	assert(math.type(distance) == "integer", "distance must be an integer")
	assert(math.type(target_radius) == "integer", "target_radius must be an integer")
	if not target_found or distance >= 80 then
		return dolly.target_mode.wander
	end
	if distance < target_radius * 2 then
		return dolly.target_mode.catch
	end
	return dolly.target_mode.approach
end
