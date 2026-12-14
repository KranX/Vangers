-- Deployable turret side mod.
--
-- Press Y to deploy one turret in front of the local mech. The turret is a
-- replicated entity, so every client renders it. Its owner fires a radial
-- volley of replicated fireballs every two seconds. Every client checks its own
-- player against the fireballs and applies small local chip damage; the legacy
-- shell update then replicates the armor/energy change to the other clients.
--
-- The mod does not register a game mode. It uses its own content types and
-- roles, so it can be loaded next to checkpoint/timed/scripted modes.

local TURRET_TYPE = "turret:turret"
local FIREBALL_TYPE = "turret:fireball"
local TURRET_ROLE = "turret"
local FIREBALL_ROLE = "turret_fireball"

local FIRE_INTERVAL_MS = 2000
local FIREBALL_COUNT = 8
local FIREBALL_LIFETIME_MS = 1800
local FIREBALL_SPEED = 220
local FIREBALL_UPDATE_MS = 50
local FIREBALL_HIT_RADIUS = 64
-- Each hit removes this percentage of the target's maximum armor. The legacy
-- fallback is used only when the actor snapshot has no maximum armor.
local FIREBALL_DAMAGE_PERCENT = 10
local FIREBALL_DAMAGE = 9000
-- The renderer keeps at most 64 scripted world objects. Leave room for
-- turrets, mode markers and labels when several players deploy at once.
local MAX_ACTIVE_FIREBALLS = 48
local TURRET_LIFETIME_MS = 120000
local SPAWN_DISTANCE = 160

local TURRET_MODEL = "BtrEng"
local FIREBALL_MODEL = "Elec"
local TURRET_SCALE = 220
local FIREBALL_SCALE = 140
-- z is the height above the lower terrain level. Keep the turret grounded and
-- spread the volley across the mech body instead of firing above it.
local TURRET_Z = 0
local FIREBALL_Z_MIN = 8
local FIREBALL_Z_MAX = 56

local station = -1
local world = -1
local last_now = nil
local turret_state = {}
local fireball_state = {}
local create_error_count = 0
local damage_error_count = 0

local function log_error(message)
	if create_error_count < 3 then
		create_error_count = create_error_count + 1
		vangers.log("turret: " .. message)
	end
end

local function log_damage_error(message)
	if damage_error_count < 3 then
		damage_error_count = damage_error_count + 1
		vangers.log("turret: " .. message)
	end
end

local function net_ready()
	if type(vangers.net) ~= "table" or type(vangers.net.station) ~= "function" then
		return false
	end
	local value = vangers.net.station()
	return type(value) == "number" and value > 0
end

local function refresh_identity()
	local value = vangers.net.station()
	if type(value) == "number" and value > 0 then
		station = value
	end
	value = vangers.net.world()
	if type(value) == "number" and value >= 0 then
		world = value
	end
end

local function map_size()
	local width, height = vangers.net.map_size()
	if type(width) ~= "number" or width <= 0 then
		width = 0
	end
	if type(height) ~= "number" or height <= 0 then
		height = 0
	end
	return width, height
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

local function state_of(entity, name)
	if entity and entity.state then
		return entity.state[name]
	end
	return nil
end

local function own_turrets()
	return vangers.net.entities({ type = TURRET_TYPE, owner = station })
end

local function remove_own_turrets()
	for _, turret in ipairs(own_turrets()) do
		vangers.net.delete(turret.id)
	end
end

local function deploy_turret()
	if not net_ready() then
		vangers.log("turret: network game required")
		return
	end
	local player = vangers.game.player()
	if not player or not player.has_unit then
		return
	end

	refresh_identity()
	local width, height = map_size()
	local radians = (player.angle or 0) * (2 * math.pi / 4096)
	local x = math.floor(player.x + math.cos(radians) * SPAWN_DISTANCE)
	local y = math.floor(player.y + math.sin(radians) * SPAWN_DISTANCE)
	x = math.floor(wrap(x, width))
	y = math.floor(wrap(y, height))

	remove_own_turrets()
	local ok, err = vangers.net.create({
		type = TURRET_TYPE,
		world = world,
		x = x,
		y = y,
		radius = 48,
		state = {
			role = TURRET_ROLE,
			visibility = "global",
			model = TURRET_MODEL,
			label = "Turret " .. tostring(station),
			z = TURRET_Z,
			scale_percent = TURRET_SCALE,
		},
	})
	if not ok then
		log_error("deploy failed: " .. tostring(err))
		return
	end
	vangers.log("turret: deployed station=" .. tostring(station))
end

local function fire_volley(turret, now)
	local state = turret_state[turret.id]
	if state then
		state.next_fire = now + FIRE_INTERVAL_MS
	end
	local active = #vangers.net.entities({ type = FIREBALL_TYPE })
	if active + FIREBALL_COUNT > MAX_ACTIVE_FIREBALLS then
		return
	end
	local width, height = map_size()
	local origin_x = turret.x or 0
	local origin_y = turret.y or 0
	for index = 0, FIREBALL_COUNT - 1 do
		local angle = math.floor(index * 4096 / FIREBALL_COUNT)
		local radians = angle * (2 * math.pi / 4096)
		local x = math.floor(wrap(origin_x + math.cos(radians) * 48, width))
		local y = math.floor(wrap(origin_y + math.sin(radians) * 48, height))
		local z = FIREBALL_Z_MIN
		if FIREBALL_COUNT > 1 then
			z = math.floor(
				FIREBALL_Z_MIN
					+ index * (FIREBALL_Z_MAX - FIREBALL_Z_MIN) / (FIREBALL_COUNT - 1)
			)
		end
		local ok, err = vangers.net.create({
			type = FIREBALL_TYPE,
			world = turret.world,
			x = x,
			y = y,
			radius = FIREBALL_HIT_RADIUS,
			state = {
				role = FIREBALL_ROLE,
				visibility = "global",
				model = FIREBALL_MODEL,
				-- A single space suppresses the generic id label without
				-- drawing visible text over the projectile.
				label = " ",
				z = z,
				scale_percent = FIREBALL_SCALE,
				angle = angle,
				speed = FIREBALL_SPEED,
				damage_percent = FIREBALL_DAMAGE_PERCENT,
				damage = FIREBALL_DAMAGE,
			},
		})
		if not ok then
			log_error("fireball create failed: " .. tostring(err))
		end
	end
end

local function simulate_turrets(now)
	local seen = {}
	for _, turret in ipairs(own_turrets()) do
		seen[turret.id] = true
		if turret.world ~= world then
			-- The turret is global so the owner can still see and clean it up
			-- after changing worlds.
			vangers.net.delete(turret.id)
		else
			local state = turret_state[turret.id]
			if not state then
				state = { born = now, next_fire = now + FIRE_INTERVAL_MS }
				turret_state[turret.id] = state
			end
			if now - state.born >= TURRET_LIFETIME_MS then
				vangers.net.delete(turret.id)
				turret_state[turret.id] = nil
			elseif now >= state.next_fire then
				fire_volley(turret, now)
			end
		end
	end
	for id in pairs(turret_state) do
		if not seen[id] then
			turret_state[id] = nil
		end
	end
end

local function damage_player(player, fireball)
	if fireball.hit then
		return
	end
	local percent = fireball.damage_percent or FIREBALL_DAMAGE_PERCENT
	local max_armor = player.max_armor or 0
	local damage = math.floor(max_armor * percent / 100)
	if damage < 1 then
		damage = fireball.damage or FIREBALL_DAMAGE
	end
	local ok, err = vangers.game.command.damage(player.id, damage)
	if ok then
		fireball.hit = true
	else
		log_damage_error("damage failed: " .. tostring(err))
	end
end

local function simulate_fireballs(now, delta)
	local width, height = map_size()
	local player = vangers.game.player()
	local seen = {}
	for _, entity in ipairs(vangers.net.entities({ type = FIREBALL_TYPE })) do
		if entity.world ~= world then
			if entity.owner == station then
				vangers.net.delete(entity.id)
			end
		else
			seen[entity.id] = true
			local fireball = fireball_state[entity.id]
			if not fireball then
				local angle = state_of(entity, "angle") or 0
				local speed = state_of(entity, "speed") or FIREBALL_SPEED
				local radians = angle * (2 * math.pi / 4096)
				fireball = {
					x = entity.x,
					y = entity.y,
					vx = math.cos(radians) * speed,
					vy = math.sin(radians) * speed,
					damage_percent = state_of(entity, "damage_percent")
						or FIREBALL_DAMAGE_PERCENT,
					damage = state_of(entity, "damage") or FIREBALL_DAMAGE,
					owner = entity.owner,
					born = now,
					last_step = now,
					last_update = now,
					hit = false,
				}
				fireball_state[entity.id] = fireball
			end

			local step = math.max(0, math.min(250, now - fireball.last_step))
			fireball.last_step = now
			if step > 0 then
				fireball.x = wrap(fireball.x + fireball.vx * step / 1000, width)
				fireball.y = wrap(fireball.y + fireball.vy * step / 1000, height)
			end

			if fireball.owner == station then
				if now - fireball.born >= FIREBALL_LIFETIME_MS then
					vangers.net.delete(entity.id)
					fireball_state[entity.id] = nil
				elseif now - fireball.last_update >= FIREBALL_UPDATE_MS then
					fireball.last_update = now
					vangers.net.update({
						id = entity.id,
						x = math.floor(fireball.x),
						y = math.floor(fireball.y),
					})
				end
			end

			if player and player.has_unit then
				local dx = player.x - fireball.x
				local dy = player.y - fireball.y
				if dx * dx + dy * dy <= FIREBALL_HIT_RADIUS * FIREBALL_HIT_RADIUS then
					damage_player(player, fireball)
				end
			end
		end
	end
	for id in pairs(fireball_state) do
		if not seen[id] then
			fireball_state[id] = nil
		end
	end
end

local function on_world_tick()
	if not net_ready() then
		return
	end
	refresh_identity()
	local now = vangers.game.now_ms()
	local delta = 0
	if last_now ~= nil then
		delta = math.max(0, math.min(250, now - last_now))
	end
	last_now = now
	simulate_turrets(now)
	simulate_fireballs(now, delta)
end

vangers.events.on("input.key", function(event)
	if not event.down or event.is_repeat then
		return
	end
	if event.scancode ~= 28 and event.name ~= "Y" and event.name ~= "y" then
		return
	end
	local ok, err = pcall(deploy_turret)
	if not ok then
		vangers.log("turret: deploy error: " .. tostring(err))
	end
end)

vangers.events.on("world.tick", on_world_tick)

return { name = "turret" }
