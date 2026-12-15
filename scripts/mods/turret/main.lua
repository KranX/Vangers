-- Deployable turret side mod (schema 2).
--
-- Press Y while flying to deploy one turret in front of the local mech. The
-- turret is a replicated object, so every client renders it. Its owner fires a
-- radial volley of replicated fireballs every two seconds. Every client checks
-- its own player against the fireballs and applies small local chip damage; the
-- normal shell update then replicates the resulting armor change.
--
-- The mod does not register a game mode, so it runs next to any active mode.
--
-- Сценарий: по клавише Y локальный игрок создаёт replicated-турель перед
-- своим мехом. Турель принадлежит владельцу; её симуляцию (позиция, TTL,
-- залпы) выполняет только владелец, остальные видят replicated-объекты.
-- Каждые FIRE_INTERVAL_MS владелец создаёт кольцо replicated fireball'ов.
-- Все клиенты локально двигают fireball'ы по начальным angle/speed и проверяют
-- попадание только в своего игрока; урон применяется локально через
-- ctx.world.command.combat.damage, дальше armor реплицируется shell-обновлением.

local mod = ...
local ctx = nil
local turret_type = nil
local fireball_type = nil

-- Константы баланса и визуала; меняются здесь без правки логики.
local TURRET_MODEL = "BtrEng"
local FIREBALL_MODEL = "Elec"
local FIRE_INTERVAL_MS = 2000
local FIREBALL_COUNT = 8
local FIREBALL_LIFETIME_MS = 1800
local FIREBALL_SPEED = 220
local FIREBALL_UPDATE_MS = 50
local FIREBALL_HIT_RADIUS = 64
local FIREBALL_DAMAGE_PERCENT = 10
local FIREBALL_DAMAGE = 9000
local MAX_ACTIVE_FIREBALLS = 48
local TURRET_LIFETIME_MS = 120000
local SPAWN_DISTANCE = 160
local TURRET_SCALE = 220
local FIREBALL_SCALE = 140
local TURRET_Z = 0
local FIREBALL_Z_MIN = 8
local FIREBALL_Z_MAX = 56

-- Локальные кэши симуляции по ID replicated-объекта; не реплицируются
-- и восстанавливаются из свойств объекта после snapshot/реконнекта.
local turret_state = {}
local fireball_state = {}
local last_now = nil
local error_count = 0
local damage_error_count = 0

-- Ошибки логируем с ограничением, чтобы не спамить лог каждый тик.
local function log_error(message)
	if error_count < 10 then
		error_count = error_count + 1
		ctx.log("turret: " .. message)
	end
end

-- Отдельный счётчик для ошибок урона (combat.damage).
local function log_damage_error(message)
	if damage_error_count < 10 then
		damage_error_count = damage_error_count + 1
		ctx.log("turret: " .. message)
	end
end

-- Актёр в live API может быть таблицей с полями или объектом с методами.
local function actor_field(actor, method, field)
	if actor == nil then
		return nil
	end
	local value = actor[field]
	if type(value) == "function" then
		return actor[field](actor)
	end
	if value ~= nil then
		return value
	end
	if type(actor[method]) == "function" then
		return actor[method](actor)
	end
	return nil
end

-- Хелперы читают координаты/угол/ID в обоих вариантах представления актёра.
local function actor_x(actor)
	return actor_field(actor, "x", "x")
end

local function actor_y(actor)
	return actor_field(actor, "y", "y")
end

local function actor_angle(actor)
	local angle = actor_field(actor, "angle", "angle")
	if type(angle) == "number" then
		return angle
	end
	return 0
end

local function actor_id(actor)
	return actor_field(actor, "id", "id")
end

local function actor_has_unit(actor)
	if actor == nil then
		return false
	end
	if actor.has_unit ~= nil then
		return actor.has_unit == true
	end
	return actor_x(actor) ~= nil
end

-- Размер карты из status; 0 означает, что размер ещё неизвестен.
local function map_size(status)
	local width = status.map_size and status.map_size.x or 0
	local height = status.map_size and status.map_size.y or 0
	if width <= 0 then
		width = 0
	end
	if height <= 0 then
		height = 0
	end
	return width, height
end

-- Координаты на карте циклические: переносим их по модулю размера.
local function wrap(value, size)
	if size > 0 then
		value = value % size
		if value < 0 then
			value = value + size
		end
	end
	return value
end

-- Все replicated-объекты типа (включая чужие/других миров).
local function find_type(type_name)
	return ctx.net.objects.find({ object_type = type_name, limit = 1024 })
end

-- Турели, принадлежащие локальной станции (создатель/владелец).
local function own_turrets(status)
	local result = {}
	for _, object in ipairs(find_type("turret:turret")) do
		if object:station_id() == status.station_id then
			result[#result + 1] = object
		end
	end
	return result
end

-- Перед новым деплоем удаляем старые турели владельца (одна активная).
local function remove_own_turrets(status)
	for _, turret in ipairs(own_turrets(status)) do
		turret:delete()
	end
end

-- Деплой: точка перед игроком по углу, координаты wrap по карте,
-- сервер проверит права owner на create. Возвращает ObjectCreation или nil, error.
local function deploy_turret(player)
	local status = ctx.net.status()
	if not status.connected then
		return nil, {
			code = "not_connected",
			message = "turret requires a multiplayer session",
		}
	end

	player = player or ctx.world.local_player()
	if player == nil or not actor_has_unit(player) then
		return nil, {
			code = "no_player",
			message = "local player is not in a world",
		}
	end

	local width, height = map_size(status)
	local radians = actor_angle(player) * (2 * math.pi / 4096)
	local x = math.floor(actor_x(player) + math.cos(radians) * SPAWN_DISTANCE)
	local y = math.floor(actor_y(player) + math.sin(radians) * SPAWN_DISTANCE)
	x = math.floor(wrap(x, width))
	y = math.floor(wrap(y, height))

	remove_own_turrets(status)
	local label = "Turret " .. tostring(status.station_id)
	local creation, creation_error = ctx.net.objects.create(turret_type, {
		world_id = status.world_id,
		x = x,
		y = y,
		radius = 48,
		visible_to = "everyone",
		properties = {
			angle = actor_angle(player) % 4096,
			speed = 100,
			model = TURRET_MODEL,
			label = label,
			z = TURRET_Z,
			scale_percent = TURRET_SCALE,
		},
		view = {
			model = TURRET_MODEL,
			height = TURRET_Z,
			scale = 2.2,
			label = label,
		},
	})
	if creation == nil then
		log_error("deploy failed: " .. tostring(creation_error and creation_error.code or creation_error))
		return nil, creation_error
	end
	creation:on_created(function(object)
		ctx.log("turret deployed", object:id())
	end)
	creation:on_rejected(function(error)
		ctx.log("turret rejected", error.code, error.message)
	end)
	return creation
end

-- Залп владельца: 8 fireball'ов по кругу; z распределяем "лесенкой",
-- чтобы снаряды не сливались; соблюдаем лимит активных fireball'ов.
local function fire_volley(turret, status, now)
	local state = turret_state[turret:id()]
	if state ~= nil then
		state.next_fire = now + FIRE_INTERVAL_MS
	end
	local active = #find_type("turret:fireball")
	if active + FIREBALL_COUNT > MAX_ACTIVE_FIREBALLS then
		return
	end
	local width, height = map_size(status)
	local origin_x = turret:x()
	local origin_y = turret:y()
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
		local creation, creation_error = ctx.net.objects.create(fireball_type, {
			world_id = turret:world_id(),
			x = x,
			y = y,
			radius = FIREBALL_HIT_RADIUS,
			visible_to = "everyone",
			properties = {
				angle = angle,
				speed = FIREBALL_SPEED,
				damage_percent = FIREBALL_DAMAGE_PERCENT,
				damage = FIREBALL_DAMAGE,
				model = FIREBALL_MODEL,
				label = " ",
				z = z,
				scale_percent = FIREBALL_SCALE,
			},
			view = {
				model = FIREBALL_MODEL,
				height = z,
				scale = 1.4,
				label = " ",
			},
		})
		if creation == nil then
			log_error("fireball create failed: " .. tostring(creation_error and creation_error.code or creation_error))
		end
	end
end

-- Симуляцию турели ведёт только владелец (own_turrets): создаёт залпы
-- и удаляет истёкшие/ушедшие в другой мир объекты. Остальные клиенты
-- просто видят replicated-турель.
local function simulate_turrets(status, now)
	local seen = {}
	for _, turret in ipairs(own_turrets(status)) do
		local id = turret:id()
		seen[id] = true
		if turret:world_id() ~= status.world_id then
			turret:delete()
		else
			local state = turret_state[id]
			if state == nil then
				state = { born = now, next_fire = now + FIRE_INTERVAL_MS }
				turret_state[id] = state
			end
			if now - state.born >= TURRET_LIFETIME_MS then
				turret:delete()
				turret_state[id] = nil
			elseif now >= state.next_fire then
				fire_volley(turret, status, now)
			end
		end
	end
	for id in pairs(turret_state) do
		if not seen[id] then
			turret_state[id] = nil
		end
	end
end

-- Урон считаем локально от max_armor; combat.damage меняет armor
-- локального игрока, а shell-обновление реплицирует его. fireball.hit
-- не даёт нанести урон дважды на одном клиенте.
local function damage_player(player, fireball)
	if fireball.hit then
		return
	end
	local percent = fireball.damage_percent or FIREBALL_DAMAGE_PERCENT
	local max_armor = actor_field(player, "max_armor", "max_armor") or 0
	local damage = math.floor(max_armor * percent / 100)
	if damage < 1 then
		damage = fireball.damage or FIREBALL_DAMAGE
	end
	local player_id = actor_id(player)
	if player_id == nil then
		return
	end
	local ok, err = ctx.world.command.combat.damage(player_id, damage)
	if ok then
		fireball.hit = true
	else
		log_damage_error("damage failed: " .. tostring(err))
	end
end

-- Все клиенты детерминированно двигают каждый fireball по angle/speed.
-- Владелец обновляет позицию в сети раз в FIREBALL_UPDATE_MS и удаляет
-- снаряд по TTL; каждый клиент проверяет только своего локального игрока.
local function simulate_fireballs(status, now)
	local width, height = map_size(status)
	local player = ctx.world.local_player()
	local seen = {}
	for _, entity in ipairs(find_type("turret:fireball")) do
		local id = entity:id()
		if entity:world_id() ~= status.world_id then
			if entity:station_id() == status.station_id then
				entity:delete()
			end
		else
			seen[id] = true
			local fireball = fireball_state[id]
			if fireball == nil then
				local angle = entity:get("angle") or 0
				local speed = entity:get("speed") or FIREBALL_SPEED
				local radians = angle * (2 * math.pi / 4096)
				-- Начальные параметры берём из replicated-свойств, дальше движение локальное.
				fireball = {
					x = entity:x(),
					y = entity:y(),
					vx = math.cos(radians) * speed,
					vy = math.sin(radians) * speed,
					damage_percent = entity:get("damage_percent") or FIREBALL_DAMAGE_PERCENT,
					damage = entity:get("damage") or FIREBALL_DAMAGE,
					owner = entity:station_id(),
					born = now,
					last_step = now,
					last_update = now,
					hit = false,
				}
				fireball_state[id] = fireball
			end

			local step = math.max(0, math.min(250, now - fireball.last_step))
			fireball.last_step = now
			if step > 0 then
				fireball.x = wrap(fireball.x + fireball.vx * step / 1000, width)
				fireball.y = wrap(fireball.y + fireball.vy * step / 1000, height)
			end

			if fireball.owner == status.station_id then
				if now - fireball.born >= FIREBALL_LIFETIME_MS then
					entity:delete()
					fireball_state[id] = nil
				elseif now - fireball.last_update >= FIREBALL_UPDATE_MS then
					fireball.last_update = now
					entity:set_position(math.floor(fireball.x), math.floor(fireball.y))
				end
			end

			if player ~= nil and actor_has_unit(player) then
				local dx = actor_x(player) - fireball.x
				local dy = actor_y(player) - fireball.y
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

-- Тик мира: обновляем турели владельца и все видимые fireball'ы.
local function on_world_tick()
	local status = ctx.net.status()
	if not status.connected then
		last_now = nil
		return
	end
	local now = ctx.world.now_ms()
	last_now = now
	simulate_turrets(status, now)
	simulate_fireballs(status, now)
end

-- pcall-обёртки нужны, чтобы ошибка Lua не роняла весь live-тик.
local function safe_world_tick()
	local ok, err = pcall(on_world_tick)
	if not ok then
		log_error("tick error: " .. tostring(err))
	end
end

-- Обёртка для вызова деплоя из input-события.
local function safe_deploy()
	local ok, err = pcall(deploy_turret)
	if not ok then
		log_error("deploy error: " .. tostring(err))
	end
end

-- mod:init — декларативная схема replicated-типов турели и fireball'а.
function mod:init(mod_schema)
	-- Турель: видна всем, создаётся/меняется владельцем (access.owner).
	turret_type = mod_schema:add_object_type("turret:turret", {
		visible_to = "everyone",
		properties = {
			angle = { type = "int", min = 0, max = 4095, required = true },
			speed = { type = "int", min = 1, max = 1000 },
			model = { type = "text", max_text = 64 },
			label = { type = "text", max_text = 64 },
			z = { type = "int", min = 0, max = 4096 },
			scale_percent = { type = "int", min = 1, max = 1000 },
		},
	})
	-- Снаряд турели: виден всем; угол/скорость/урон — replicated-свойства.
	fireball_type = mod_schema:add_object_type("turret:fireball", {
		visible_to = "everyone",
		properties = {
			angle = { type = "int", min = 0, max = 4095, required = true },
			speed = { type = "int", min = 1, max = 1000, required = true },
			damage = { type = "int", min = 1, max = 100000000 },
			damage_percent = { type = "int", min = 1, max = 100 },
			model = { type = "text", max_text = 64 },
			label = { type = "text", max_text = 64 },
			z = { type = "int", min = 0, max = 4096 },
			scale_percent = { type = "int", min = 1, max = 1000 },
		},
	})
end

-- mod:start — императивная часть: handles типов, публичный mod.deploy,
-- подписки на input.key (Y) и world.tick.
function mod:start(mod_ctx)
	ctx = mod_ctx
	turret_type = mod:register_object_type("turret:turret")
	fireball_type = mod:register_object_type("turret:fireball")

	turret_type:set_model(TURRET_MODEL):set_height(TURRET_Z):set_scale(2.2):set_label("Turret")
	fireball_type:set_model(FIREBALL_MODEL):set_height(FIREBALL_Z_MIN):set_scale(1.4):set_label(" ")

	-- Публичный Lua-API мода; также используется по клавише Y ниже.
	function mod.deploy(player)
		return deploy_turret(player)
	end

	-- Реагируем только на нажатие Y (без повторов удержания).
	ctx.events.on("input.key", function(event)
		if not event.down or event.is_repeat then
			return
		end
		if event.scancode ~= 28 and event.name ~= "Y" and event.name ~= "y" then
			return
		end
		safe_deploy()
	end)

	-- Симуляция турелей и fireball'ов выполняется на каждом тике мира.
	ctx.events.on("world.tick", function()
		safe_world_tick()
	end)
end

return mod
