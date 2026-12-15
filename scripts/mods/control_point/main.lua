-- Control Point (hot zone) scripted multiplayer mode (schema 2).
--
-- Сценарий: хост создаёт общий маркер зоны (marker) и объект результата
-- (result), каждый игрок создаёт только свой score. Игрок должен удерживать
-- зону marker_radius мс подряд; кто первым набрал hold_ms, тот побеждает.
-- Долговечное состояние (удержание, победитель) живёт в replicated-объектах
-- ctx.net.objects; локальная таблица state — только кэш ссылок, таймеры и
-- состояние HUD, она не передаётся другим клиентам.
--
-- All durable state lives in replicated objects from ctx.net.objects;
-- mode-local tables are presentation and timing helpers only.

local mod = ...
local ctx = nil

local marker_type = nil
local score_type = nil
local result_type = nil

-- Радиус зоны удержания в координатах карты.
local marker_radius = 500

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

local function setup_control_point(mode)
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)

	-- Локальное состояние режима (не реплицируется):
	local state = {
		-- Кэш ссылок на replicated-объекты; обновляется из net.objects.
		marker = nil,
		result = nil,
		score = nil,
		-- Флаги незавершённого create: не дают повторять запрос каждый тик.
		marker_pending = false,
		result_pending = false,
		score_pending = false,
		-- Локальный таймер удержания; авторитетное значение — score.hold_ms.
		held_ms = 0,
		-- Локальная презентация финиша и HUD (на других клиентов не влияет).
		finished = false,
		finish_at = nil,
		-- Тайминги и антиспам для HUD/синхронизации.
		last_now = nil,
		last_sync = 0,
		last_message_sec = -1,
		last_message_inside = false,
		last_message_at = 0,
		-- Отслеживаем первый тик в мире, чтобы показать стартовую подсказку.
		player_started = false,
		last_world = nil,
	}

	-- Детерминированная цель режима: середина карты по X и точка на 200
	-- выше нижней границы по Y; при неизвестном размере — безопасный fallback.
	local function marker_position(mode_ctx)
		local map_size = ctx.net.status().map_size
		local map_x = map_size and map_size.x or 0
		local map_y = map_size and map_size.y or 0
		local x = math.floor(map_x / 2)
		local y = map_y > 0 and math.floor(map_y - 200) or 0
		if x <= 0 then
			x = 1500
		end
		if y <= 0 then
			y = 900
		end
		return x, y
	end

	-- Маркер создаёт только хост (access.create = "host"), но виден всем:
	-- join-клиенты получают его snapshot'ом и рисуют зону в мире.
	local function create_marker(mode_ctx, status)
		state.marker_pending = true
		local x, y = marker_position(mode_ctx)
		local creation, create_error = ctx.net.objects.create(marker_type, {
			world_id = status.world_id,
			x = x,
			y = y,
			radius = marker_radius,
			visible_to = "everyone",
			properties = {
				holder_station = 0,
				active = true,
				held_ms = 0,
				game_mode = "control_point:control_point",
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

	-- Общий результат: создаёт хост, обновлять может любой клиент
	-- (access.update = "everyone"), чтобы зафиксировать победителя.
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
				game_mode = "control_point:control_point",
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

	-- Личная статистика станции (visible_to = "owner"): в hold_ms хранится
	-- авторитетный прогресс удержания игрока.
	local function create_score(status, target_ms, player)
		state.score_pending = true
		local creation, create_error = ctx.net.objects.create(score_type, {
			world_id = status.world_id,
			x = player and actor_x(player) or 0,
			y = player and actor_y(player) or 0,
			radius = 1,
			visible_to = "owner",
			properties = {
				game_mode = "control_point:control_point",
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

	-- Хост поддерживает marker и result после старта/смены хоста/реконнекта:
	-- сначала ищем существующие реплики, затем создаём недостающие.
	local function ensure_host_objects(mode_ctx, status)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		if not state.marker or not state.marker:is_valid() then
			state.marker = find_first_type("control_point:marker", "control_point:control_point")
			if not state.marker and not state.marker_pending then
				create_marker(mode_ctx, status)
			end
		end
		if not state.result or not state.result:is_valid() then
			state.result = find_first_type("control_point:result", "control_point:control_point")
			if not state.result and not state.result_pending then
				create_result(mode_ctx, status)
			end
		end
	end

	-- Сбрасываем локальный кэш при входе в режим/мир; replicated-состояние
	-- продолжает жить на сервере и в net.objects.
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

	-- При миграции хоста заново найдём существующие marker/result или создадим их.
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
		-- Ограничиваем dt сверху, чтобы пауза/фриз не добавили сразу всё время.
		local delta = 0
		if state.last_now ~= nil then
			delta = math.max(0, math.min(250, now - state.last_now))
		end
		state.last_now = now

		-- Без локального юнита нельзя считать позицию и запускать режим.
		local player = ctx.world.local_player()
		if player == nil or not actor_has_unit(player) then
			return
		end
		-- Первый тик в мире после входа/смены мира: показываем стартовую подсказку.
		if not state.player_started or state.last_world ~= status.world_id then
			state.player_started = true
			state.last_world = status.world_id
			ensure_host_objects(mode_ctx, status)
			mode_ctx.multiplayer_mode.show_message("Hot zone: hold the center")
		end

		local target_ms = mode_ctx.settings.hold_ms
		local result = find_first_type("control_point:result", "control_point:control_point")
		state.result = result

		-- Финал уже реплицирован в result: показываем итог один раз и через
		-- 1.5 секунды просим движок завершить режим локально.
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
		local marker = find_first_type("control_point:marker", "control_point:control_point")
		state.marker = marker

		local zone_x, zone_y = marker_position(mode_ctx)
		local zone_radius = marker_radius
		local zone_world = status.world_id
		if marker ~= nil then
			zone_x = marker:x()
			zone_y = marker:y()
			zone_radius = marker:radius()
			zone_world = marker:world_id()
		end
		-- Компас — локальная подсказка: публикуем детерминированную позицию
		-- сразу, не дожидаясь репликации host-маркера (важно для join-клиента).
		mode_ctx.multiplayer_mode.set_compass(zone_x, zone_y, zone_world)

		-- Проверяем попадание в круг зоны по тем же координатам, что и компас,
		-- поэтому логика работает даже до прихода реплики маркера.
		local inside = false
		if zone_world == status.world_id then
			local dx = actor_x(player) - zone_x
			local dy = actor_y(player) - zone_y
			inside = dx * dx + dy * dy <= zone_radius * zone_radius
		end

		-- Находим свой score; его hold_ms — источник правды о прогрессе.
		-- Не спамим set(): не чаще раза в 500 мс и при изменении/завершении.
		local score = own_object(find_mode_objects("control_point:score", "control_point:control_point"), status.station_id)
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
		-- Удержание растёт только пока игрок внутри зоны и не достиг target_ms.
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

		-- HUD обновляем при смене секунды/зоны, но не чаще раза в 2 секунды.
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

		-- Проверяем все replicated score: если кто-то набрал target_ms,
		-- фиксируем победителя в result (обновить его может любой клиент).
		local best_station = nil
		local best_hold = -1
		for _, entry in ipairs(find_mode_objects("control_point:score", "control_point:control_point")) do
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

	-- Колбэк движка после локального завершения режима.
	mode:on_finish(function(mode_ctx, reason)
		if reason == "held" then
			mode_ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end

-- mod:init — декларативная часть: типы объектов, свойства/видимость,
-- права доступа (кто создаёт/меняет) и настройки режима.
function mod:init(mod_schema)
	-- Общий маркер зоны: виден всем, создаёт/меняет только хост.
	marker_type = mod_schema:add_object_type("control_point:marker", {
		visible_to = "everyone",
		properties = display_props({
			holder_station = { type = "int", min = 0, max = 255 },
			active = { type = "bool" },
			held_ms = { type = "int", min = 0, max = 600000 },
			game_mode = { type = "text", max_text = 32 },
		}),
	})
	-- Личная статистика игрока: видна только владельцу (owner).
	score_type = mod_schema:add_object_type("control_point:score", {
		visible_to = "owner",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			station = { type = "int", min = 0, max = 255 },
			hold_ms = { type = "int", min = 0, max = 86400000 },
			target_ms = { type = "int", min = 0, max = 86400000 },
		},
	})
	-- Общий результат матча: создаёт хост, обновляют все клиенты.
	result_type = mod_schema:add_object_type("control_point:result", {
		visible_to = "everyone",
		properties = {
			game_mode = { type = "text", max_text = 32 },
			finished = { type = "bool" },
			winner_station = { type = "int", min = 0, max = 255 },
		},
	})

	-- Слоты object_types/access/settings связывают schema-объекты с Lua.
	mod_schema:add_multiplayer_mode("control_point:control_point", {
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
end

-- mod:start — императивная часть: handles типов, view по умолчанию и
-- регистрация логики режима.
function mod:start(mod_ctx)
	ctx = mod_ctx
	marker_type = mod:register_object_type("control_point:marker")
	score_type = mod:register_object_type("control_point:score")
	result_type = mod:register_object_type("control_point:result")

	-- View по умолчанию для всех создаваемых маркеров.
	marker_type:set_model("Teleport"):set_height(128):set_scale(2.0):set_label("Hot Zone")

	local control_point = mod:register_multiplayer_mode("control_point:control_point")
	setup_control_point(control_point)
end

return mod
