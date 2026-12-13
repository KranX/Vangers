# Пример: `control_point` (Lua-режим)

Режим создаёт точку, которую нужно удержать. Хост владеет точкой и
результатом; каждый клиент завершает матч из replicated result.

## Манифест

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode", "net.objects", "world.read"]
dependencies = []
```

## `mod_schema`

```lua
local mod = ...

function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("example:control_point_marker", {
		visible_to = "everyone",
		properties = {
			holder_station = {
				type = "int",
				min = 0,
				max = 255,
			},
			active = {
				type = "bool",
			},
		},
	})

	local result_type = mod_schema:add_object_type("example:control_point_result", {
		visible_to = "everyone",
		properties = {
			finished = {
				type = "bool",
			},
			winner_station = {
				type = "int",
				min = 0,
				max = 255,
			},
		},
	})

	local mode = mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
			result = result_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
			result = {
				create = "host",
				update = "everyone",
				delete = "host",
			},
		},
		settings = {
			hold_ms = {
				type = "int",
				min = 1000,
				max = 600000,
			},
		},
	})
end
```

Почему `result.update = "everyone"`: если хост перестал тикать, любой
выживший клиент может записать результат. Это осознанное решение
режима, а не default.

## Поведение

```lua
function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)

	local marker = nil
	local result = nil
	local marker_pending = false
	local result_pending = false
	local held_ms = 0
	local finished = false

	local function find_one(object_type)
		local list = ctx.net.objects.find({
			object_type = object_type,
			limit = 1,
		})
		return list[1]
	end

	local function create_marker(mode_ctx)
		local marker_creation = ctx.net.objects.create(
			ctx.multiplayer_mode.object_type("control_point"),
			{
				world_id = mode_ctx.world_id,
				x = 1500,
				y = 900,
				radius = 500,
				visible_to = "everyone",
				properties = {
					holder_station = 0,
					active = true,
				},
				view = {
					model = "Teleport",
					height = 128,
					scale = 2.0,
					label = "Control point",
				},
			}
		)

		if marker_creation == nil then
			marker_pending = false
			mode_ctx.multiplayer_mode.finish("spawn_failed")
			return
		end

		marker_creation:on_created(function(object)
			marker_pending = false
			marker = object
		end)

		marker_creation:on_rejected(function(error)
			marker_pending = false
			ctx.log("marker rejected", error.code, error.message)
			mode_ctx.multiplayer_mode.finish("spawn_failed")
		end)
	end

	local function create_result(mode_ctx)
		local result_creation = ctx.net.objects.create(
			ctx.multiplayer_mode.object_type("result"),
			{
				world_id = mode_ctx.world_id,
				x = 1500,
				y = 900,
				radius = 1,
				visible_to = "everyone",
				properties = {
					finished = false,
					winner_station = 0,
				},
				view = {
					label = "Control point result",
				},
			}
		)

		if result_creation == nil then
			result_pending = false
			mode_ctx.multiplayer_mode.finish("spawn_failed")
			return
		end

		result_creation:on_created(function(object)
			result_pending = false
			result = object
		end)

		result_creation:on_rejected(function(error)
			result_pending = false
			ctx.log("result rejected", error.code, error.message)
			mode_ctx.multiplayer_mode.finish("spawn_failed")
		end)
	end

	local function ensure_objects(mode_ctx)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end

		if marker == nil or not marker:is_valid() then
			marker = find_one(mode_ctx.multiplayer_mode.object_type("control_point"))
			if marker == nil and not marker_pending then
				marker_pending = true
				create_marker(mode_ctx)
			end
		end

		if result == nil or not result:is_valid() then
			result = find_one(mode_ctx.multiplayer_mode.object_type("result"))
			if result == nil and not result_pending then
				result_pending = true
				create_result(mode_ctx)
			end
		end
	end

	mode:on_start(function(mode_ctx)
		marker = nil
		result = nil
		marker_pending = false
		result_pending = false
		held_ms = 0
		finished = false

		ensure_objects(mode_ctx)
		mode_ctx.multiplayer_mode.show_message("Hold the center")
	end)

	mode:on_host_start(function(mode_ctx)
		marker_pending = false
		result_pending = false
		ensure_objects(mode_ctx)
	end)

	mode:on_tick(function(mode_ctx, dt_ms)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end

		ensure_objects(mode_ctx)

		if marker == nil or not marker:is_valid() then
			return
		end

		local players = mode_ctx.world.find({
			actor_kind = "player",
			near = {
				x = marker:x(),
				y = marker:y(),
				radius = marker:radius(),
			},
			limit = 8,
		})

		local holder = 0
		if #players > 0 then
			holder = players[1]:station_id()
			held_ms = held_ms + dt_ms
		else
			held_ms = 0
		end

		if marker:get("holder_station") ~= holder then
			marker:set("holder_station", holder)
			marker:set_view({
				label = holder == 0
					and "Control point"
					or ("Held by station " .. holder),
			})
		end

		if result == nil or not result:is_valid() then
			return
		end

		if held_ms >= mode_ctx.settings.hold_ms then
			if not result:get("finished") then
				result:set("finished", true)
				result:set("winner_station", holder)
				result:set_view({
					label = "Winner: station " .. holder,
				})
			end
		end
	end)

	ctx.net.objects.on("updated", function(object)
		if finished then
			return
		end
		if object:object_type() ~= ctx.multiplayer_mode.object_type("result") then
			return
		end
		if not object:get("finished") then
			return
		end

		finished = true
		ctx.multiplayer_mode.finish("held")
	end)

	mode:on_finish(function(mode_ctx, reason)
		if reason == "held" then
			mode_ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end

return mod
```

## Разбор

### Хост создаёт, все читают

- `create` точки и результата — `host`;
- `update` результата — `everyone`, чтобы матч можно было завершить,
  если хост пропал;
- `update` точки — `host`, потому что только хост считает удержание;
- `finish` — локальный: каждый клиент завершает режим, увидев
  `finished = true` в результате.

Сервер не завершает игру. Он только хранит и пересылает result.

### Почему `object_type("result")`

Слоты позволяют не хардкодить canonical name в двух местах. Если объект
переименован, меняется только `mod:init` и слот.

### Почему `ensure_objects` идемпотентен

`on_start` и `on_host_start` могут вызвать его дважды. Функция сначала
ищет существующую запись, потом создаёт. Это защита от дублей после
миграции хоста.

### Почему `held_ms` — local

Это не durable state. После миграции хоста новый хост начинает счёт
заново; если нужен перенос, храните `held_ms` в свойстве маркера.

### Почему `marker_creation`

`marker_creation` — это создание маркера, а не абстрактный `request`.
Имя переменной говорит, что произойдёт.

## Проверка

```text
vangers mod validate mods/example
vangers mod schema mods/example
```

Ожидаемый dump содержит:

- объект `example:control_point_marker` со свойствами
  `holder_station`, `active`;
- объект `example:control_point_result` со свойствами `finished`,
  `winner_station`;
- режим `example:control_point` со слотами `control_point`, `result`,
  доступом и настройкой `hold_ms`.

## Что можно добавить

- счёт по станциям в отдельном объекте `score`;
- `ctx.multiplayer_mode.set_compass` на маркер;
- `ctx.audio.play_music` на старт;
- `mode:on_host_start` с восстановлением `held_ms` из свойства.
