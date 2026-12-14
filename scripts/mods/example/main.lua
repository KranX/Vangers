-- Example scripted multiplayer modes (schema 2).
--
-- Restored test modes for the revision 6 live runtime:
--   * example:control_point  - hold the hot zone and finish through a shared result
--   * example:snake          - nine checkpoints, taken in numeric order (zig-zag)
--   * example:timed_race     - four checkpoints with a shared countdown timer
--   * example:snake_campaign - short three-checkpoint campaign route
--
-- All durable state lives in replicated objects from ctx.net.objects; mode-local
-- tables are presentation and timing helpers only.

local mod = ...
local ctx = nil

local checkpoint_type = nil
local progress_type = nil
local timer_type = nil
local marker_type = nil
local score_type = nil
local result_type = nil

local SNAKE_POINTS = {
	{ 0, 0 },
	{ 300, 0 },
	{ 600, 0 },
	{ 600, 300 },
	{ 300, 300 },
	{ 0, 300 },
	{ 0, 600 },
	{ 300, 600 },
	{ 600, 600 },
}

local TIMED_POINTS = {
	{ 0, 0 },
	{ 300, 0 },
	{ 300, 300 },
	{ 0, 300 },
}

local CAMPAIGN_POINTS = {
	{ 0, 0 },
	{ 300, 0 },
	{ 600, 0 },
}

local function display_props(properties)
	properties.model = { type = "text", max_text = 64 }
	properties.label = { type = "text", max_text = 64 }
	properties.z = { type = "int", min = 0, max = 4096 }
	properties.scale_percent = { type = "int", min = 1, max = 1000 }
	return properties
end

local function actor_x(actor)
	if type(actor.x) == "function" then
		return actor:x()
	end
	return actor.x
end

local function actor_y(actor)
	if type(actor.y) == "function" then
		return actor:y()
	end
	return actor.y
end

local function actor_angle(actor)
	if type(actor.angle) == "function" then
		return actor:angle()
	end
	return actor.angle or 0
end

local function actor_has_unit(actor)
	if actor == nil then
		return false
	end
	if actor.has_unit ~= nil then
		return actor.has_unit == true
	end
	return actor.x ~= nil or type(actor.x) == "function"
end

local function origin_for(points, map_size)
	local min_x = points[1][1]
	local max_x = points[1][1]
	local min_y = points[1][2]
	local max_y = points[1][2]
	for _, point in ipairs(points) do
		min_x = math.min(min_x, point[1])
		max_x = math.max(max_x, point[1])
		min_y = math.min(min_y, point[2])
		max_y = math.max(max_y, point[2])
	end
	local map_x = map_size and map_size.x or 0
	local map_y = map_size and map_size.y or 0
	return math.floor(map_x / 2 - (min_x + max_x) / 2),
		math.floor(map_y / 2 - (min_y + max_y) / 2)
end

local function find_mode_objects(type_name, mode_name)
	local found = ctx.net.objects.find({ object_type = type_name, limit = 1024 })
	local result = {}
	for _, object in ipairs(found) do
		if object:get("game_mode") == mode_name then
			result[#result + 1] = object
		end
	end
	return result
end

local function find_at_index(objects, index)
	for _, object in ipairs(objects) do
		if object:get("index") == index then
			return object
		end
	end
	return nil
end

local function find_first_type(type_name, mode_name)
	local objects = find_mode_objects(type_name, mode_name)
	if #objects > 0 then
		return objects[1]
	end
	return nil
end

local function own_object(objects, station_id)
	for _, object in ipairs(objects) do
		if object:station_id() == station_id then
			return object
		end
	end
	return nil
end

local function wrap(value, size)
	if size > 0 then
		value = value % size
		if value < 0 then
			value = value + size
		end
	end
	return value
end

local function setup_control_point(mode)
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)

	local state = {
		marker = nil,
		result = nil,
		score = nil,
		marker_pending = false,
		result_pending = false,
		score_pending = false,
		held_ms = 0,
		finished = false,
		finish_at = nil,
		last_now = nil,
		last_sync = 0,
		last_message_sec = -1,
		last_message_inside = false,
		last_message_at = 0,
		player_started = false,
		last_world = nil,
	}

	local function marker_position(mode_ctx)
		local map_size = ctx.net.status().map_size
		local x = math.floor((map_size and map_size.x or 0) / 2)
		local y = math.floor((map_size and map_size.y or 0) / 2)
		if x <= 0 then
			x = 1500
		end
		if y <= 0 then
			y = 900
		end
		return x, y
	end

	local function create_marker(mode_ctx, status)
		state.marker_pending = true
		local x, y = marker_position(mode_ctx)
		local creation, create_error = ctx.net.objects.create(marker_type, {
			world_id = status.world_id,
			x = x,
			y = y,
			radius = 500,
			visible_to = "everyone",
			properties = {
				holder_station = 0,
				active = true,
				held_ms = 0,
				game_mode = "example:control_point",
				model = "Teleport",
				label = "Hot Zone",
				z = 128,
				scale_percent = 200,
			},
			view = {
				model = "Teleport",
				height = 128,
				scale = 2.0,
				label = "Hot Zone",
			},
		})
		if creation == nil then
			state.marker_pending = false
			ctx.log("control_point: marker create failed", create_error and create_error.code or "?")
			return
		end
		creation:on_created(function(object)
			state.marker_pending = false
			state.marker = object
		end)
		creation:on_rejected(function(error)
			state.marker_pending = false
			ctx.log("control_point: marker rejected", error.code, error.message)
		end)
	end

	local function create_result(mode_ctx, status)
		state.result_pending = true
		local x, y = marker_position(mode_ctx)
		local creation, create_error = ctx.net.objects.create(result_type, {
			world_id = status.world_id,
			x = x,
			y = y,
			radius = 1,
			visible_to = "everyone",
			properties = {
				finished = false,
				winner_station = 0,
				game_mode = "example:control_point",
			},
			view = { label = "Hot zone result" },
		})
		if creation == nil then
			state.result_pending = false
			ctx.log("control_point: result create failed", create_error and create_error.code or "?")
			return
		end
		creation:on_created(function(object)
			state.result_pending = false
			state.result = object
		end)
		creation:on_rejected(function(error)
			state.result_pending = false
			ctx.log("control_point: result rejected", error.code, error.message)
		end)
	end

	local function create_score(status, target_ms, player)
		state.score_pending = true
		local creation, create_error = ctx.net.objects.create(score_type, {
			world_id = status.world_id,
			x = player and actor_x(player) or 0,
			y = player and actor_y(player) or 0,
			radius = 1,
			visible_to = "owner",
			properties = {
				game_mode = "example:control_point",
				station = status.station_id,
				hold_ms = 0,
				target_ms = target_ms,
			},
		})
		if creation == nil then
			state.score_pending = false
			ctx.log("control_point: score create failed", create_error and create_error.code or "?")
			return
		end
		creation:on_created(function(object)
			state.score_pending = false
			state.score = object
		end)
		creation:on_rejected(function(error)
			state.score_pending = false
			ctx.log("control_point: score rejected", error.code, error.message)
		end)
	end

	local function ensure_host_objects(mode_ctx, status)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		if not state.marker or not state.marker:is_valid() then
			state.marker = find_first_type("example:control_point_marker", "example:control_point")
			if not state.marker and not state.marker_pending then
				create_marker(mode_ctx, status)
			end
		end
		if not state.result or not state.result:is_valid() then
			state.result = find_first_type("example:control_point_result", "example:control_point")
			if not state.result and not state.result_pending then
				create_result(mode_ctx, status)
			end
		end
	end

	mode:on_start(function(mode_ctx)
		state.marker = nil
		state.result = nil
		state.score = nil
		state.marker_pending = false
		state.result_pending = false
		state.score_pending = false
		state.held_ms = 0
		state.finished = false
		state.finish_at = nil
		state.last_now = nil
		state.last_sync = 0
		state.last_message_sec = -1
		state.last_message_inside = false
		state.last_message_at = 0
		state.player_started = false
		state.last_world = nil
	end)

	mode:on_host_start(function(mode_ctx)
		state.marker_pending = false
		state.result_pending = false
		state.marker = nil
		state.result = nil
	end)

	mode:on_tick(function(mode_ctx, dt_ms)
		local status = ctx.net.status()
		if not status.connected then
			return
		end
		local now = ctx.world.now_ms()
		local delta = 0
		if state.last_now ~= nil then
			delta = math.max(0, math.min(250, now - state.last_now))
		end
		state.last_now = now

		local player = ctx.world.local_player()
		if player == nil or not actor_has_unit(player) then
			return
		end
		if not state.player_started or state.last_world ~= status.world_id then
			state.player_started = true
			state.last_world = status.world_id
			ensure_host_objects(mode_ctx, status)
			mode_ctx.multiplayer_mode.show_message("Hot zone: hold the center")
		end

		local target_ms = mode_ctx.settings.hold_ms
		local result = find_first_type("example:control_point_result", "example:control_point")
		state.result = result

		if result and result:get("finished") then
			if not state.finished then
				state.finished = true
				state.finish_at = now + 1500
				local winner = result:get("winner_station")
				if winner == status.station_id then
					mode_ctx.multiplayer_mode.show_message("Hot zone: you won! (station " .. tostring(winner) .. ")")
				elseif winner ~= 0 then
					mode_ctx.multiplayer_mode.show_message("Hot zone: station " .. tostring(winner) .. " won")
				else
					mode_ctx.multiplayer_mode.show_message("Hot zone complete")
				end
			end
			if state.finish_at ~= nil and now >= state.finish_at then
				mode_ctx.multiplayer_mode.finish("held")
			end
			return
		end

		ensure_host_objects(mode_ctx, status)
		local marker = find_first_type("example:control_point_marker", "example:control_point")
		state.marker = marker

		local inside = false
		if marker ~= nil then
			local zone_x = marker:x()
			local zone_y = marker:y()
			local zone_radius = marker:radius()
			local zone_world = marker:world_id()
			mode_ctx.multiplayer_mode.set_compass(zone_x, zone_y, zone_world)
			if zone_world == status.world_id then
				local dx = actor_x(player) - zone_x
				local dy = actor_y(player) - zone_y
				inside = dx * dx + dy * dy <= zone_radius * zone_radius
			end
		end

		local score = own_object(find_mode_objects("example:control_point_score", "example:control_point"), status.station_id)
		state.score = score
		if score ~= nil then
			local replicated_hold = score:get("hold_ms") or 0
			if replicated_hold > state.held_ms then
				state.held_ms = replicated_hold
			end
			local score_target = score:get("target_ms") or target_ms
			if score_target > 0 then
				target_ms = score_target
			end
		end
		if inside and delta > 0 and state.held_ms < target_ms then
			state.held_ms = math.min(target_ms, state.held_ms + delta)
		end

		if score == nil and not state.score_pending then
			create_score(status, target_ms, player)
		elseif score ~= nil and (now - state.last_sync >= 500 or state.held_ms >= target_ms or state.held_ms ~= score:get("hold_ms")) then
			state.last_sync = now
			if score:get("hold_ms") ~= state.held_ms then
				score:set("hold_ms", state.held_ms)
			end
		end

		local elapsed = math.floor(state.held_ms / 1000)
		local total = math.floor((target_ms + 999) / 1000)
		if elapsed ~= state.last_message_sec or inside ~= state.last_message_inside
			or now - state.last_message_at >= 2000 then
			state.last_message_sec = elapsed
			state.last_message_inside = inside
			state.last_message_at = now
			if state.held_ms <= 0 and not inside then
				mode_ctx.multiplayer_mode.show_message("Hot zone: reach the marker and hold for " .. tostring(total) .. " s")
			elseif inside then
				mode_ctx.multiplayer_mode.show_message("Hot zone: " .. tostring(elapsed) .. " / " .. tostring(total) .. " s")
			else
				mode_ctx.multiplayer_mode.show_message(
					"Hot zone: " .. tostring(elapsed) .. " / " .. tostring(total) .. " s - return to the marker"
				)
			end
		end

		local best_station = nil
		local best_hold = -1
		for _, entry in ipairs(find_mode_objects("example:control_point_score", "example:control_point")) do
			local entry_target = entry:get("target_ms") or target_ms
			local entry_hold = entry:get("hold_ms") or 0
			if entry_hold >= entry_target and entry_hold > best_hold then
				best_hold = entry_hold
				best_station = entry:get("station") or 0
			end
		end
		if state.held_ms >= target_ms and state.held_ms > best_hold then
			best_hold = state.held_ms
			best_station = status.station_id
		end
		if best_station ~= nil and result ~= nil then
			result:set("finished", true)
			result:set("winner_station", best_station)
		elseif best_station ~= nil and not state.finished then
			state.finished = true
			state.finish_at = now + 1500
			if best_station == status.station_id then
				mode_ctx.multiplayer_mode.show_message("Hot zone: you won! (station " .. tostring(best_station) .. ")")
			else
				mode_ctx.multiplayer_mode.show_message("Hot zone: station " .. tostring(best_station) .. " won")
			end
		end
	end)

	mode:on_finish(function(mode_ctx, reason)
		if reason == "held" then
			mode_ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end

local function setup_race_mode(mode, config)
	if config.checkpoint_setting then
		mode:set_title(config.title)
		mode:set_setting_default("checkpoints_number", config.default_count or #config.points)
	elseif config.time_setting then
		mode:set_title(config.title)
		mode:set_setting_default("time_limit_seconds", config.default_seconds)
	else
		mode:set_title(config.title)
	end

	local state = {
		map_x = 0,
		map_y = 0,
		origin_x = 0,
		origin_y = 0,
		checkpoint_pending = {},
		timer = nil,
		timer_pending = false,
		timer_started = 0,
		timer_base = 0,
		last_timer_second = -1,
		progress = nil,
		progress_pending = false,
		finished = false,
		route_done = false,
		player_started = false,
		last_world = nil,
		last_now = nil,
		last_pass = -1,
		host_world = nil,
	}

	local function active_points(mode_ctx)
		local count = #config.points
		if config.checkpoint_setting then
			local configured = math.floor(mode_ctx.settings.checkpoints_number or count)
			count = math.max(1, math.min(count, configured))
		end
		local points = {}
		for index = 1, count do
			points[index] = config.points[index]
		end
		return points
	end

	local function update_origin(points, status)
		local origin_x, origin_y = origin_for(points, status.map_size)
		state.origin_x = origin_x
		state.origin_y = origin_y
		state.map_x = status.map_size and status.map_size.x or 0
		state.map_y = status.map_size and status.map_size.y or 0
	end

	local function apply_spawn(mode_ctx, status, points)
		update_origin(points, status)
		local slots = math.max(1, config.spawn_ring_slots or 8)
		local slot = 0
		if status.station_id > 0 then
			slot = (status.station_id - 1) % slots
		end
		local angle = slot * (2 * math.pi / slots)
		local spawn_x = state.origin_x + math.floor(math.cos(angle) * config.spawn_radius)
		local spawn_y = state.origin_y + math.floor(math.sin(angle) * config.spawn_radius)
		mode_ctx.multiplayer_mode.set_spawn(spawn_x, spawn_y)
	end

	local function ensure_host_checkpoints(mode_ctx, status, points)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		if state.map_x <= 0 or state.map_y <= 0 then
			return
		end
		local existing = {}
		for _, object in ipairs(find_mode_objects("example:snake_checkpoint", config.name)) do
			local index = object:get("index")
			if index ~= nil then
				existing[index] = object
			end
		end
		update_origin(points, status)
		for position = 1, #points do
			local index = position - 1
			if existing[index] == nil and not state.checkpoint_pending[index] then
				state.checkpoint_pending[index] = true
				local checkpoint_index = index
				local label = tostring(position)
				local creation, create_error = ctx.net.objects.create(checkpoint_type, {
					world_id = status.world_id,
					x = state.origin_x + points[position][1],
					y = state.origin_y + points[position][2],
					radius = 16,
					visible_to = "everyone",
					properties = {
						index = index,
						game_mode = config.name,
						model = config.model,
						label = label,
						z = 128,
						scale_percent = config.scale_percent,
					},
					view = {
						model = config.model,
						height = 128,
						scale = config.scale,
						label = label,
					},
				})
				if creation == nil then
					state.checkpoint_pending[checkpoint_index] = false
					ctx.log("race: checkpoint create failed", create_error and create_error.code or "?")
				else
					creation:on_created(function()
						state.checkpoint_pending[checkpoint_index] = false
					end)
					creation:on_rejected(function(error)
						state.checkpoint_pending[checkpoint_index] = false
						ctx.log("race: checkpoint rejected", error.code, error.message)
					end)
				end
			end
		end
	end

	local function ensure_host_timer(mode_ctx, status, now)
		if not config.timed or not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		local timer = find_first_type("example:race_timer", config.name)
		state.timer = timer
		if timer ~= nil or state.timer_pending then
			return
		end
		local limit_ms = (mode_ctx.settings.time_limit_seconds or config.default_seconds) * 1000
		state.timer_pending = true
		local creation, create_error = ctx.net.objects.create(timer_type, {
			world_id = status.world_id,
			x = state.origin_x,
			y = state.origin_y,
			radius = 1,
			visible_to = "everyone",
			properties = {
				game_mode = config.name,
				remaining_ms = limit_ms,
				limit_ms = limit_ms,
			},
			view = { label = "Race timer" },
		})
		if creation == nil then
			state.timer_pending = false
			ctx.log("race: timer create failed", create_error and create_error.code or "?")
			return
		end
		creation:on_created(function(object)
			state.timer_pending = false
			state.timer = object
			state.timer_started = 0
			state.timer_base = limit_ms
		end)
		creation:on_rejected(function(error)
			state.timer_pending = false
			ctx.log("race: timer rejected", error.code, error.message)
		end)
		state.timer_started = now
		state.timer_base = limit_ms
	end

	local function ensure_progress(mode_ctx, status, player, now, points)
		if state.progress ~= nil and not state.progress:is_valid() then
			state.progress = nil
		end
		if state.progress == nil then
			local progress_objects = find_mode_objects("example:snake_progress", config.name)
			state.progress = own_object(progress_objects, status.station_id)
		end
		if state.progress ~= nil or state.progress_pending then
			return
		end
		state.progress_pending = true
		local x = actor_x(player)
		local y = actor_y(player)
		local creation, create_error = ctx.net.objects.create(progress_type, {
			world_id = status.world_id,
			x = x,
			y = y,
			radius = 1,
			visible_to = "owner",
			properties = {
				game_mode = config.name,
				expected = 0,
			},
			view = { label = "Race progress" },
		})
		if creation == nil then
			state.progress_pending = false
			ctx.log("race: progress create failed", create_error and create_error.code or "?")
			return
		end
		creation:on_created(function(object)
			state.progress_pending = false
			state.progress = object
		end)
		creation:on_rejected(function(error)
			state.progress_pending = false
			ctx.log("race: progress rejected", error.code, error.message)
		end)
	end

	mode:on_start(function(mode_ctx)
		state.checkpoint_pending = {}
		state.timer = nil
		state.timer_pending = false
		state.timer_started = 0
		state.timer_base = 0
		state.last_timer_second = -1
		state.progress = nil
		state.progress_pending = false
		state.finished = false
		state.route_done = false
		state.player_started = false
		state.last_world = nil
		state.last_now = nil
		state.last_pass = -1
		local status = ctx.net.status()
		if status.connected then
			local points = active_points(mode_ctx)
			apply_spawn(mode_ctx, status, points)
		end
	end)

	mode:on_host_start(function(mode_ctx)
		state.checkpoint_pending = {}
		state.timer_pending = false
		state.timer = nil
		state.host_world = nil
	end)

	mode:on_tick(function(mode_ctx, dt_ms)
		local status = ctx.net.status()
		if not status.connected then
			return
		end
		local now = ctx.world.now_ms()
		local delta = 0
		if state.last_now ~= nil then
			delta = math.max(0, math.min(250, now - state.last_now))
		end
		state.last_now = now

		local player = ctx.world.local_player()
		if player == nil or not actor_has_unit(player) then
			return
		end
		local points = active_points(mode_ctx)
		apply_spawn(mode_ctx, status, points)

		if not state.player_started or state.last_world ~= status.world_id then
			state.player_started = true
			state.last_world = status.world_id
			mode_ctx.multiplayer_mode.show_message(config.start_message)
		end

		if config.timed then
			ensure_host_timer(mode_ctx, status, now)
		end
		ensure_host_checkpoints(mode_ctx, status, points)
		ensure_progress(mode_ctx, status, player, now, points)

		if config.timed then
			local timer = find_first_type("example:race_timer", config.name)
			state.timer = timer
			if timer ~= nil then
				local remaining = timer:get("remaining_ms") or 0
				local limit_ms = timer:get("limit_ms") or 0
				if mode_ctx.multiplayer_mode.is_host() then
					if state.timer_started == 0 then
						state.timer_started = now
						state.timer_base = remaining
					end
					local next_remaining = state.timer_base - (now - state.timer_started)
					if next_remaining < 0 then
						next_remaining = 0
					end
					if limit_ms > 0 and next_remaining > limit_ms then
						next_remaining = limit_ms
					end
					if next_remaining ~= remaining
						and (next_remaining == 0 or remaining - next_remaining >= 500) then
						timer:set("remaining_ms", next_remaining)
						remaining = next_remaining
					end
				end
				local seconds = math.floor((remaining + 999) / 1000)
				if seconds ~= state.last_timer_second and remaining > 0 then
					state.last_timer_second = seconds
					mode_ctx.multiplayer_mode.show_message("Time left: " .. tostring(seconds) .. " s")
				end
				if remaining <= 0 then
					if not state.finished then
						state.finished = true
						mode_ctx.multiplayer_mode.finish("time_out")
					end
					return
				end
			end
		end

		local progress = state.progress
		if progress == nil then
			return
		end
		local expected = progress:get("expected")
		if expected == nil then
			expected = 0
		end

		if expected < 0 then
			if config.finish_on_chain and not state.finished then
				state.finished = true
				mode_ctx.multiplayer_mode.finish(config.finish_reason)
				return
			end
			if config.timed and not state.route_done then
				state.route_done = true
				mode_ctx.multiplayer_mode.show_message("Route complete")
			end
			return
		end

		local checkpoint = find_at_index(find_mode_objects("example:snake_checkpoint", config.name), expected)
		if checkpoint ~= nil then
			mode_ctx.multiplayer_mode.set_compass(checkpoint:x(), checkpoint:y(), checkpoint:world_id())
			local dx = actor_x(player) - checkpoint:x()
			local dy = actor_y(player) - checkpoint:y()
			local radius = config.pass_radius
			if dx * dx + dy * dy <= radius * radius then
				local next_expected = expected + 1
				if next_expected >= #points then
					next_expected = -1
				end
				progress:set("expected", next_expected)
				if expected ~= state.last_pass then
					state.last_pass = expected
					if next_expected < 0 then
						mode_ctx.multiplayer_mode.show_message("Final checkpoint reached")
					else
						mode_ctx.multiplayer_mode.show_message("Checkpoint " .. tostring(expected + 1))
					end
				end
			end
		end
	end)

	mode:on_finish(function(mode_ctx, reason)
		if reason == config.finish_reason then
			mode_ctx.multiplayer_mode.show_message(config.finish_message)
		elseif config.timed and reason == "time_out" then
			mode_ctx.multiplayer_mode.show_message(config.finish_message)
		end
	end)
end

function mod:init(mod_schema)
	marker_type = mod_schema:add_object_type("example:control_point_marker", {
		visible_to = "everyone",
		properties = display_props({
			holder_station = { type = "int", min = 0, max = 255 },
			active = { type = "bool" },
			held_ms = { type = "int", min = 0, max = 600000 },
			game_mode = { type = "text", max_text = 32 },
		}),
	})
	score_type = mod_schema:add_object_type("example:control_point_score", {
		visible_to = "owner",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			station = { type = "int", min = 0, max = 255 },
			hold_ms = { type = "int", min = 0, max = 86400000 },
			target_ms = { type = "int", min = 0, max = 86400000 },
		},
	})
	result_type = mod_schema:add_object_type("example:control_point_result", {
		visible_to = "everyone",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			finished = { type = "bool" },
			winner_station = { type = "int", min = 0, max = 255 },
		},
	})
	checkpoint_type = mod_schema:add_object_type("example:snake_checkpoint", {
		visible_to = "everyone",
		properties = display_props({
			index = { type = "int", min = 0, max = 63, required = true },
			game_mode = { type = "text", max_text = 32 },
		}),
	})
	progress_type = mod_schema:add_object_type("example:snake_progress", {
		visible_to = "owner",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			expected = { type = "int", min = -1, max = 63 },
		},
	})
	timer_type = mod_schema:add_object_type("example:race_timer", {
		visible_to = "everyone",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			remaining_ms = { type = "int", min = 0, max = 86400000 },
			limit_ms = { type = "int", min = 0, max = 86400000 },
		},
	})

	mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
			score = score_type,
			result = result_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
			score = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
			result = {
				create = "host",
				update = "everyone",
				delete = "host",
			},
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})

	mod_schema:add_multiplayer_mode("example:snake", {
		default_access = "owner",
		object_types = {
			checkpoint = checkpoint_type,
			progress = progress_type,
		},
		access = {
			checkpoint = {
				create = "host",
				update = "host",
				delete = "host",
			},
			progress = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
		},
		settings = {
			checkpoints_number = { type = "int", min = 1, max = 64 },
		},
	})

	mod_schema:add_multiplayer_mode("example:timed_race", {
		default_access = "owner",
		object_types = {
			checkpoint = checkpoint_type,
			progress = progress_type,
			timer = timer_type,
		},
		access = {
			checkpoint = {
				create = "host",
				update = "host",
				delete = "host",
			},
			progress = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
			timer = {
				create = "host",
				update = "host",
				delete = "host",
			},
		},
		settings = {
			time_limit_seconds = { type = "int", min = 10, max = 3600 },
		},
	})

	mod_schema:add_multiplayer_mode("example:snake_campaign", {
		default_access = "owner",
		object_types = {
			checkpoint = checkpoint_type,
			progress = progress_type,
		},
		access = {
			checkpoint = {
				create = "host",
				update = "host",
				delete = "host",
			},
			progress = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
		},
		settings = {
			checkpoints_number = { type = "int", min = 1, max = 64 },
		},
	})
end

function mod:start(mod_ctx)
	ctx = mod_ctx
	marker_type = mod:register_object_type("example:control_point_marker")
	score_type = mod:register_object_type("example:control_point_score")
	result_type = mod:register_object_type("example:control_point_result")
	checkpoint_type = mod:register_object_type("example:snake_checkpoint")
	progress_type = mod:register_object_type("example:snake_progress")
	timer_type = mod:register_object_type("example:race_timer")

	marker_type:set_model("Teleport"):set_height(128):set_scale(2.0):set_label("Hot Zone")
	checkpoint_type:set_model("Teleport"):set_height(128):set_scale(2.5):set_label("Checkpoint")
	progress_type:set_label("Race progress")
	timer_type:set_label("Race timer")

	local control_point = mod:register_multiplayer_mode("example:control_point")
	setup_control_point(control_point)

	local snake = mod:register_multiplayer_mode("example:snake")
	setup_race_mode(snake, {
		name = "example:snake",
		title = "Snake",
		points = SNAKE_POINTS,
		checkpoint_setting = true,
		default_count = 9,
		pass_radius = 48,
		spawn_radius = 400,
		spawn_ring_slots = 8,
		model = "Teleport",
		scale = 2.5,
		scale_percent = 250,
		start_message = "This is snake game. Grab checkpoints as zig-zag",
		finish_message = "Snake complete",
		finish_reason = "chain_complete",
		finish_on_chain = true,
	})

	local timed = mod:register_multiplayer_mode("example:timed_race")
	setup_race_mode(timed, {
		name = "example:timed_race",
		title = "Timed Race",
		points = TIMED_POINTS,
		time_setting = true,
		default_seconds = 180,
		pass_radius = 48,
		spawn_radius = 400,
		spawn_ring_slots = 8,
		model = "Teleport",
		scale = 2.5,
		scale_percent = 250,
		start_message = "Collect checkpoints before the timer runs out",
		finish_message = "Time is up",
		finish_reason = "time_out",
		finish_on_chain = false,
		timed = true,
	})

	local campaign = mod:register_multiplayer_mode("example:snake_campaign")
	setup_race_mode(campaign, {
		name = "example:snake_campaign",
		title = "Snake Campaign",
		points = CAMPAIGN_POINTS,
		checkpoint_setting = true,
		default_count = 3,
		pass_radius = 48,
		spawn_radius = 400,
		spawn_ring_slots = 8,
		model = "Teleport",
		scale = 2.5,
		scale_percent = 250,
		start_message = "Stage 1: clear the checkpoints, then follow the compass to the next world",
		finish_message = "Campaign complete",
		finish_reason = "chain_complete",
		finish_on_chain = true,
	})
end

return mod
