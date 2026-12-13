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
local finish_seen = false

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
	local x = config_int("zone_x", 0)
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
		radius = config_int("zone_radius", 200),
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

local function ensure_host_entities(ctx)
	local now = ctx.now_ms or 0
	if last_ensure ~= 0 and now - last_ensure < 1500 then
		return
	end
	last_ensure = now
	if not find_first({ type = ZONE_TYPE, role = "zone", limit = 1 }) then
		create_zone(ctx)
	end
	if not find_first({ type = RESULT_TYPE, role = "result", limit = 1 }) then
		create_result(ctx)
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
		role = "score",
		state = { station = ctx.station },
		limit = 1,
	})
end

local handlers = {}

function handlers.on_start(ctx)
	last_now = ctx.now_ms
	last_sync = 0
	last_ensure = 0
	finish_seen = false
	if not own_score(ctx) then
		create_score(ctx)
	end
end

function handlers.on_host_start(ctx)
	last_ensure = 0
	ensure_host_entities(ctx)
end

function handlers.on_tick(ctx)
	local now = ctx.now_ms or 0
	local delta = 0
	if last_now ~= nil then
		delta = math.max(0, math.min(250, now - last_now))
	end
	last_now = now

	if ctx.host then
		ensure_host_entities(ctx)
	end

	local zone = find_first({ type = ZONE_TYPE, role = "zone", limit = 1 })
	if not zone then
		return
	end
	vangers.mode.set_compass(zone.x, zone.y, zone.world)

	local result = find_first({ type = RESULT_TYPE, role = "result", limit = 1 })
	if result and state_of(result, "finished") == 1 then
		if not finish_seen then
			finish_seen = true
			vangers.mode.finish("score_target")
		end
		return
	end

	local score = own_score(ctx)
	if not score then
		create_score(ctx)
		return
	end

	local inside = false
	local player = vangers.game.player()
	if player and ctx.world == zone.world and player.world == ctx.world_name then
		local dx = player.x - zone.x
		local dy = player.y - zone.y
		local radius = zone.radius or 0
		inside = dx * dx + dy * dy <= radius * radius
	end

	local hold = state_of(score, "hold_ms") or 0
	local target = state_of(score, "target_ms") or config_int("target_ms", 30000)
	if inside and delta > 0 and hold < target then
		hold = math.min(target, hold + delta)
		if now - last_sync >= 500 or hold >= target then
			last_sync = now
			local ok, err = vangers.net.update({
				id = score.id,
				state = { hold_ms = hold },
			})
			if not ok then
				vangers.log("hot_zone: score update failed: " .. tostring(err))
			end
		end
	end

	if ctx.host and hold >= target then
		if result then
			local ok = vangers.net.update({
				id = result.id,
				state = { finished = 1, winner = ctx.station },
			})
			if not ok then
				return
			end
		end
		if not finish_seen then
			finish_seen = true
			vangers.mode.finish("score_target")
		end
	end
end

function handlers.on_finish(ctx)
	vangers.log("hot_zone: finished reason=" .. tostring(ctx.reason or ""))
end

vangers.mode.register(MODE_NAME, handlers)
