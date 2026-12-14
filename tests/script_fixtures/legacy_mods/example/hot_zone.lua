-- Example scripted rule kind. The host runs the rules, but every durable value
-- (zone, per-player hold time, result) lives in replicated entities. A new host
-- can therefore resume from the entity store instead of replaying history.

local MODE_NAME = "example:hot_zone"
local ZONE_TYPE = "example:hot_zone_zone"
local SCORE_TYPE = "example:hot_zone_score"
local RESULT_TYPE = "example:hot_zone_result"

local last_now = nil
local last_sync = 0
local last_ensure = 0
local last_score_ensure = 0
local last_message_second = -1
local last_message_inside = false
local last_message_at = 0
local host_attempts = 0
local score_attempts = 0
local local_hold = nil
local entities_ready = false
local finish_seen = false
local finish_at = nil

local function config_int(name, fallback)
	local value = vangers.mode.config(name)
	if type(value) == "number" then
		return math.floor(value)
	end
	return fallback
end

local function find_first(filter)
	local entities = vangers.net.entities(filter)
	if #entities > 0 then
		return entities[1]
	end
	return nil
end

local function state_of(entity, name)
	if entity and entity.state then
		return entity.state[name]
	end
	return nil
end

local function zone_position(ctx)
	local x = config_int("zone_x", 1500)
	local y = config_int("zone_y", -1)
	if y < 0 then
		-- Keep the zone inside the world, 1000 units above the lower edge.
		local margin = config_int("zone_margin", 1000)
		y = (ctx.map_size_y or 0) - margin
		if y < 0 then
			y = 0
		end
	end
	return x, y
end

local function create_zone(ctx)
	local zone_x, zone_y = zone_position(ctx)
	local ok, err = vangers.net.create({
		type = ZONE_TYPE,
		world = ctx.world,
		x = zone_x,
		y = zone_y,
		radius = config_int("zone_radius", 500),
		state = {
			mode = MODE_NAME,
			role = "zone",
			visibility = "global",
			z = 128,
			scale_percent = 200,
			model = "Teleport",
			label = "Hot Zone",
		},
	})
	if not ok then
		vangers.log("hot_zone: zone create failed: " .. tostring(err))
	end
end

local function create_result(ctx)
	local ok, err = vangers.net.create({
		type = RESULT_TYPE,
		world = ctx.world,
		state = {
			mode = MODE_NAME,
			role = "result",
			visibility = "global",
			finished = 0,
			winner = 0,
		},
	})
	if not ok then
		vangers.log("hot_zone: result create failed: " .. tostring(err))
	end
end

local function ensure_host_entities(ctx, force)
	if not force and host_attempts >= 3 then
		return
	end
	local now = ctx.now_ms or 0
	if last_ensure ~= 0 and now - last_ensure < 1500 then
		return
	end
	last_ensure = now
	if not find_first({ type = ZONE_TYPE, limit = 1 }) then
		create_zone(ctx)
		host_attempts = host_attempts + 1
	end
	if not find_first({ type = RESULT_TYPE, limit = 1 }) then
		create_result(ctx)
		host_attempts = host_attempts + 1
	end
end

local function create_score(ctx)
	local ok, err = vangers.net.create({
		type = SCORE_TYPE,
		world = ctx.world,
		state = {
			mode = MODE_NAME,
			role = "score",
			visibility = "global",
			station = ctx.station,
			hold_ms = 0,
			target_ms = config_int("target_ms", 30000),
		},
	})
	if not ok then
		vangers.log("hot_zone: score create failed: " .. tostring(err))
	end
end

local function own_score(ctx)
	return find_first({
		type = SCORE_TYPE,
		state = { station = ctx.station },
		limit = 1,
	})
end

local function show_status(hold, target, inside, now)
	local elapsed = math.floor(hold / 1000)
	local total = math.floor((target + 999) / 1000)
	local changed = elapsed ~= last_message_second or inside ~= last_message_inside
	if not changed and now - last_message_at < 2000 then
		return
	end
	last_message_second = elapsed
	last_message_inside = inside
	last_message_at = now
	if hold <= 0 and not inside then
		vangers.mode.message("Hot zone: reach the marker and hold for " .. tostring(total) .. " s")
	elseif inside then
		vangers.mode.message("Hot zone: " .. tostring(elapsed) .. " / " .. tostring(total) .. " s")
	else
		vangers.mode.message(
			"Hot zone: "
				.. tostring(elapsed)
				.. " / "
				.. tostring(total)
				.. " s - return to the marker"
		)
	end
end

local handlers = {}

function handlers.on_start(ctx)
	last_now = ctx.now_ms
	last_sync = 0
	last_ensure = 0
	last_score_ensure = ctx.now_ms or 0
	last_message_second = -1
	last_message_inside = false
	last_message_at = 0
	host_attempts = 0
	score_attempts = 0
	local_hold = nil
	entities_ready = false
	finish_seen = false
	finish_at = nil
	if not own_score(ctx) then
		create_score(ctx)
	end
	vangers.mode.message(
		"Hot zone: hold the marker for "
			.. tostring(math.floor((config_int("target_ms", 30000) + 999) / 1000))
			.. " s"
	)
end

function handlers.on_host_start(ctx)
	last_ensure = 0
	host_attempts = 0
	ensure_host_entities(ctx, true)
end

function handlers.on_tick(ctx)
	local now = ctx.now_ms or 0
	local delta = 0
	if last_now ~= nil then
		delta = math.max(0, math.min(250, now - last_now))
	end
	last_now = now

	local player = vangers.game.player()
	if player ~= nil and not entities_ready then
		entities_ready = true
		host_attempts = 0
		score_attempts = 0
	end
	if ctx.host and player ~= nil then
		ensure_host_entities(ctx, false)
	end

	local zone = find_first({ type = ZONE_TYPE, limit = 1 })
	if zone and ctx.host and zone.world ~= ctx.world then
		vangers.net.delete(zone.id)
		zone = nil
	end
	local zone_x, zone_y = zone_position(ctx)
	local zone_world = ctx.world
	local zone_radius = config_int("zone_radius", 500)
	if zone then
		zone_x = zone.x
		zone_y = zone.y
		zone_world = zone.world
		if (zone.radius or 0) > 0 then
			zone_radius = zone.radius
		end
		if ctx.host then
			local want_x, want_y = zone_position(ctx)
			local want_radius = config_int("zone_radius", 500)
			if zone.x ~= want_x or zone.y ~= want_y or zone.radius ~= want_radius then
				vangers.net.update({
					id = zone.id,
					x = want_x,
					y = want_y,
					radius = want_radius,
				})
				zone_x, zone_y = want_x, want_y
				zone_radius = want_radius
			end
			local zones = vangers.net.entities({ type = ZONE_TYPE })
			for index = 2, #zones do
				vangers.net.delete(zones[index].id)
			end
		end
	end
	vangers.mode.set_compass(zone_x, zone_y, zone_world)

	local inside = false
	if player and zone_world == ctx.world then
		local dx = player.x - zone_x
		local dy = player.y - zone_y
		inside = dx * dx + dy * dy <= zone_radius * zone_radius
	end

	local result = find_first({ type = RESULT_TYPE, limit = 1 })
	if result and state_of(result, "finished") == 1 then
		if not finish_seen then
			finish_seen = true
			finish_at = now + 2500
			local winner = state_of(result, "winner") or 0
			if winner == ctx.station then
				vangers.mode.message(
					"Hot zone: you won! (station " .. tostring(ctx.station) .. ")"
				)
			elseif winner ~= 0 then
				vangers.mode.message("Hot zone: station " .. tostring(winner) .. " won")
			else
				vangers.mode.message("Hot zone complete")
			end
		end
		if finish_at ~= nil and now >= finish_at then
			vangers.mode.finish("score_target")
		end
		return
	end

	local target = config_int("target_ms", 30000)
	if local_hold == nil then
		local_hold = 0
	end
	if inside and delta > 0 and local_hold < target then
		local_hold = math.min(target, local_hold + delta)
	end

	local score = own_score(ctx)
	if score then
		local replicated_hold = state_of(score, "hold_ms") or 0
		local_hold = math.max(local_hold, replicated_hold)
		target = state_of(score, "target_ms") or target
		if now - last_sync >= 500 or local_hold >= target then
			last_sync = now
			local ok, err = vangers.net.update({
				id = score.id,
				state = { hold_ms = local_hold },
			})
			if not ok then
				vangers.log("hot_zone: score update failed: " .. tostring(err))
			end
		end
	elseif player ~= nil and score_attempts < 3 and now - last_score_ensure >= 1500 then
		last_score_ensure = now
		score_attempts = score_attempts + 1
		create_score(ctx)
	end

	show_status(local_hold, target, inside, now)

	local best_station = nil
	local best_hold = -1
	local scores = vangers.net.entities({ type = SCORE_TYPE })
	for _, entry in ipairs(scores) do
		local entry_target = state_of(entry, "target_ms") or target
		local entry_hold = state_of(entry, "hold_ms") or 0
		if entry_hold >= entry_target and entry_hold > best_hold then
			best_hold = entry_hold
			best_station = state_of(entry, "station") or 0
		end
	end
	if local_hold >= target and local_hold > best_hold then
		best_hold = local_hold
		best_station = ctx.station
	end
	if best_station ~= nil then
		if result then
			-- Shared result: any client can finalize it if the host stops
			-- ticking. The winning station is derived from replicated scores.
			vangers.net.update({
				id = result.id,
				state = { finished = 1, winner = best_station },
			})
		else
			if not finish_seen then
				finish_seen = true
				finish_at = now + 2500
				if best_station == ctx.station then
					vangers.mode.message(
						"Hot zone: you won! (station " .. tostring(ctx.station) .. ")"
					)
				else
					vangers.mode.message(
						"Hot zone: station " .. tostring(best_station) .. " won"
					)
				end
			end
			if finish_at ~= nil and now >= finish_at then
				vangers.mode.finish("score_target")
			end
		end
	end
end

function handlers.on_finish(ctx)
	vangers.log("hot_zone: finished reason=" .. tostring(ctx.reason or ""))
end

vangers.mode.register(MODE_NAME, handlers)
