-- Timed checkpoint race scripted multiplayer mode (schema 2).
--
-- Гонка на время: 4 чекпоинта по квадрату и общий replicated-таймер.
-- Хост создаёт checkpoint'ы и timer и обновляет remaining_ms; каждый игрок
-- владеет своим progress с expected (следующий чекпоинт, -1 — маршрут
-- пройден). По нулю таймера каждый клиент локально завершает режим.
--
-- Four checkpoints and a shared replicated countdown timer.
-- All durable state lives in replicated objects from ctx.net.objects.

local mod = ...
local ctx = nil

local checkpoint_type = nil
local progress_type = nil
local timer_type = nil

-- Смещения checkpoint'ов относительно центра маршрута (origin);
-- позиция в массиве = порядок прохождения.
local TIMED_POINTS = {
	{ 0, 0 },
	{ 300, 0 },
	{ 300, 300 },
	{ 0, 300 },
}

-- Общие replicated-поля визуализации (модель, подпись, высота, масштаб).
local function display_props(properties)
	properties.model = { type = "text", max_text = 64 }
	properties.label = { type = "text", max_text = 64 }
	properties.z = { type = "int", min = 0, max = 4096 }
	properties.scale_percent = { type = "int", min = 1, max = 1000 }
	return properties
end

-- Читаем X актёра: он может быть таблицей с полем или объектом с методом.
local function actor_x(actor)
	if type(actor.x) == "function" then
		return actor:x()
	end
	return actor.x
end

-- Читаем Y актёра в том же формате (поле или метод).
local function actor_y(actor)
	if type(actor.y) == "function" then
		return actor:y()
	end
	return actor.y
end

-- Пока локальный юнит не создан (загрузка мира/смерть), тик режима
-- пропускается: иначе позиция игрока и создание объектов невалидны.
local function actor_has_unit(actor)
	if actor == nil then
		return false
	end
	if actor.has_unit ~= nil then
		return actor.has_unit == true
	end
	return actor.x ~= nil or type(actor.x) == "function"
end

-- Центрируем bounding box маршрута по центру карты: смещения точек
-- заданы относительно origin и одинаковы у всех клиентов.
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

-- В общем хранилище могут быть объекты других режимов/запусков с тем же
-- типом; отбираем только свои по свойству game_mode.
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

-- Ищет checkpoint по его порядковому индексу (свойству index).
local function find_at_index(objects, index)
	for _, object in ipairs(objects) do
		if object:get("index") == index then
			return object
		end
	end
	return nil
end

-- Первый подходящий replicated-объект типа или nil.
local function find_first_type(type_name, mode_name)
	local objects = find_mode_objects(type_name, mode_name)
	if #objects > 0 then
		return objects[1]
	end
	return nil
end

-- Объект, принадлежащий локальной станции (owner/station_id).
local function own_object(objects, station_id)
	for _, object in ipairs(objects) do
		if object:station_id() == station_id then
			return object
		end
	end
	return nil
end

-- Общая оболочка snake/timed_race/snake_campaign: режимы отличаются
-- только config (точки, настройки, таймер, тексты завершения).
local function setup_race_mode(mode, config)
	-- Заголовок и значение настройки по умолчанию для UI выбора режима.
	if config.checkpoint_setting then
		mode:set_title(config.title)
		mode:set_setting_default("checkpoints_number", config.default_count or #config.points)
	elseif config.time_setting then
		mode:set_title(config.title)
		mode:set_setting_default("time_limit_seconds", config.default_seconds)
	else
		mode:set_title(config.title)
	end

	-- Локальное состояние режима (не реплицируется):
	local state = {
		-- Геометрия карты/маршрута, пересчитывается из status.map_size.
		map_x = 0,
		map_y = 0,
		origin_x = 0,
		origin_y = 0,
		-- Какие индексы checkpoint'ов уже отправлены в create (защита от повторов).
		checkpoint_pending = {},
		-- Таймер используется только при config.timed (сейчас — timed_race).
		timer = nil,
		timer_pending = false,
		-- Локальная база отсчёта хоста: (re)стартует от replicated remaining_ms.
		timer_started = 0,
		timer_base = 0,
		last_timer_second = -1,
		-- Личный replicated progress игрока; expected = следующий чекпоинт.
		progress = nil,
		progress_pending = false,
		-- Локальные флаги презентации, кэш последнего тика/прохода и антиспам.
		finished = false,
		route_done = false,
		player_started = false,
		last_world = nil,
		last_now = nil,
		last_pass = -1,
		host_world = nil,
	}

	-- Полный маршрут — config.points; настройка checkpoints_number ограничивает
	-- используемый префикс, не меняя порядок точек.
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

	-- Координаты checkpoint'ов = origin + смещение из config.points;
	-- origin пересчитывается при входе в мир/смене размера карты.
	local function update_origin(points, status)
		local origin_x, origin_y = origin_for(points, status.map_size)
		state.origin_x = origin_x
		state.origin_y = origin_y
		state.map_x = status.map_size and status.map_size.x or 0
		state.map_y = status.map_size and status.map_size.y or 0
	end

	-- Слот кольца выбирается по номеру станции, чтобы игроки появлялись в
	-- разных точках вокруг маршрута. set_spawn публикуется до создания юнита.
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

	-- Checkpoint'ы создаёт только хост (access.create = "host"). Ищем уже
	-- существующие по index, чтобы пережить реконнект/смену хоста.
	local function ensure_host_checkpoints(mode_ctx, status, points)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		if state.map_x <= 0 or state.map_y <= 0 then
			return
		end
		local existing = {}
		for _, object in ipairs(find_mode_objects(config.checkpoint_object_type, config.name)) do
			local index = object:get("index")
			if index ~= nil then
				existing[index] = object
			end
		end
		update_origin(points, status)
		for position = 1, #points do
			local index = position - 1
			-- pending защищает от лавины create, если сервер отклонит запрос.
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

	-- Таймер создаёт только хост и только для режимов с config.timed;
	-- остальные режимы пропускают эту ветку.
	local function ensure_host_timer(mode_ctx, status, now)
		if not config.timed or not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		local timer = find_first_type(config.timer_object_type, config.name)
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

	-- У каждого игрока свой owner-only progress; остальные клиенты видят его
	-- через replicated-статистику, но менять может только владелец.
	local function ensure_progress(mode_ctx, status, player, now, points)
		if state.progress ~= nil and not state.progress:is_valid() then
			state.progress = nil
		end
		if state.progress == nil then
			local progress_objects = find_mode_objects(config.progress_object_type, config.name)
			state.progress = own_object(progress_objects, status.station_id)
		end
		if state.progress ~= nil or state.progress_pending then
			return
		end
		state.progress_pending = true
		local x = actor_x(player)
		local y = actor_y(player)
		-- expected = 0 — первый чекпоинт; -1 означает завершённый маршрут.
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

	-- Сброс локального кэша при входе в режим. Спавн публикуем сразу, если
	-- соединение уже активно и map_size известен.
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

	-- После миграции хоста пересоздаём общие checkpoint'ы/таймер; личные
	-- progress-объекты остаются за своими владельцами.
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
		-- Локальный dt ограничен 250 мс, чтобы пауза/фриз не ломали таймеры.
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

		-- Первый тик в мире после входа/смены мира: показываем стартовую подсказку.
		if not state.player_started or state.last_world ~= status.world_id then
			state.player_started = true
			state.last_world = status.world_id
			mode_ctx.multiplayer_mode.show_message(config.start_message)
		end

		if config.timed then
			-- Общие объекты поддерживает хост; личный progress создаёт каждый клиент.
			ensure_host_timer(mode_ctx, status, now)
		end
		ensure_host_checkpoints(mode_ctx, status, points)
		ensure_progress(mode_ctx, status, player, now, points)

		if config.timed then
			local timer = find_first_type(config.timer_object_type, config.name)
			state.timer = timer
			-- Таймер реплицируется как remaining_ms: хост раз в ~500 мс пишет
			-- новое значение, остальные читают его и показывают HUD; по нулю
			-- каждый клиент завершает режим локально (time_out).
			if timer ~= nil then
				local remaining = timer:get("remaining_ms") or 0
				local limit_ms = timer:get("limit_ms") or 0
				-- После смены хоста заново привязываем локальную базу к
				-- текущему replicated remaining_ms.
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

		-- Без своего progress (ещё не создан/потерян) ждём следующий тик.
		local progress = state.progress
		if progress == nil then
			return
		end
		local expected = progress:get("expected")
		if expected == nil then
			expected = 0
		end

		-- expected = -1: все чекпоинты собраны. finish_on_chain завершает режим
		-- (snake/snake_campaign), timed_race ждёт истечения таймера.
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

		-- Ведём компас к текущему чекпоинту и проверяем попадание в его радиус.
		-- Владелец progress сдвигает expected; сервер и нативный слой выводят
		-- статистику и pass effect из replicated progress/checkpoint-объектов.
		local checkpoint = find_at_index(find_mode_objects(config.checkpoint_object_type, config.name), expected)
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

	-- Текстовое подтверждение завершения режима.
	mode:on_finish(function(mode_ctx, reason)
		if reason == config.finish_reason then
			mode_ctx.multiplayer_mode.show_message(config.finish_message)
		elseif config.timed and reason == "time_out" then
			mode_ctx.multiplayer_mode.show_message(config.finish_message)
		end
	end)
end

-- mod:init — декларативная схема: типы объектов, свойства/видимость,
-- права доступа и настройки режима.
function mod:init(mod_schema)
	-- Общие чекпоинты: видны всем, создаёт/меняет только хост; index 0..N-1.
	checkpoint_type = mod_schema:add_object_type("timed_race:checkpoint", {
		visible_to = "everyone",
		properties = display_props({
			index = { type = "int", min = 0, max = 63, required = true },
			game_mode = { type = "text", max_text = 32 },
		}),
	})
	-- Личный прогресс владельца: expected = следующий чекпоинт или -1.
	progress_type = mod_schema:add_object_type("timed_race:progress", {
		visible_to = "owner",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			expected = { type = "int", min = -1, max = 63 },
		},
	})
	-- Общий таймер: создаёт/обновляет хост, remaining_ms читают все.
	timer_type = mod_schema:add_object_type("timed_race:timer", {
		visible_to = "everyone",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			remaining_ms = { type = "int", min = 0, max = 86400000 },
			limit_ms = { type = "int", min = 0, max = 86400000 },
		},
	})

	-- Слоты object_types/access/settings связывают schema-объекты с Lua.
	mod_schema:add_multiplayer_mode("timed_race:timed_race", {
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
end

-- mod:start — императивная часть: handles типов, view по умолчанию и
-- регистрация режима с его config.
function mod:start(mod_ctx)
	ctx = mod_ctx
	checkpoint_type = mod:register_object_type("timed_race:checkpoint")
	progress_type = mod:register_object_type("timed_race:progress")
	timer_type = mod:register_object_type("timed_race:timer")

	-- Значения view по умолчанию для создаваемых объектов.
	checkpoint_type:set_model("Teleport"):set_height(128):set_scale(2.5):set_label("Checkpoint")
	progress_type:set_label("Race progress")
	timer_type:set_label("Race timer")

	-- config фиксирует маршрут, правила завершения, тексты и параметры режима.
	local mode = mod:register_multiplayer_mode("timed_race:timed_race")
	setup_race_mode(mode, {
		name = "timed_race:timed_race",
		title = "Timed Race",
		points = TIMED_POINTS,
		checkpoint_object_type = "timed_race:checkpoint",
		progress_object_type = "timed_race:progress",
		timer_object_type = "timed_race:timer",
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
end

return mod
