# 10. Моды для мультиплеера

Эта глава описывает multiplayer-моды schema 2: реплицируемые типы объектов,
`lua`-режимы, side-моды, миграцию хоста и контракт сервера. Полный справочник
полей — в [`../../spec/mod-api/08-multiplayer.md`](../../../spec/mod-api/08-multiplayer.md)
и [`07-multiplayer-modes.md`](../../../spec/mod-api/07-multiplayer-modes.md).

## 1. Формы multiplayer-мода

Multiplayer-мод — обычный schema 2 мод (`mod.toml` + `main.lua`):

- **lua-режим** — объявляет `mod_schema:add_multiplayer_mode(...)` в
  `mod:init`, регистрирует режим в `mod:start` и реализует callbacks
  `on_start`, `on_host_start`, `on_tick`, `on_finish`;
- **side-мод** — регистрирует типы объектов и реплики, но не режим; работает
  рядом с любым активным режимом и владеет своими типами/слотами.

Оба используют один канал реплицируемых объектов и одну серверную валидацию.

## 2. Требования и handshake

- Сервер объявляет `VANGERS-MODS/2`, `VANGERS-OBJECTS/4` и
  `VANGERS-GAMECONFIG/4`.
- На всех клиентах одинаковые файлы модов. `package_hash` покрывает весь
  каталог мода (Lua, TOML, README); `manifest_hash`, `mod_schema_hash`,
  `behavior_hash` и агрегированные хеши должны совпадать с сервером.
- Сервер хранит, валидирует и пересылает записи объектов и настройки режимов;
  он не исполняет Lua и не определяет победителя.
- Join отклоняется при несовпадении manifest/schema/behavior/config.

## 3. Объявление реплицируемых типов

Типы объявляются в `mod:init(mod_schema)`:

```lua
local mod = ...

function mod:init(mod_schema)
	local zone = mod_schema:add_object_type("example:hot_zone_zone", {
		visible_to = "everyone",
		properties = {
			target_ms = { type = "int", min = 1000, max = 600000 },
		},
	})

	local score = mod_schema:add_object_type("example:hot_zone_score", {
		visible_to = "owner",
		properties = {
			hold_ms = { type = "int", min = 0, max = 1000000 },
			finished = { type = "bool" },
		},
	})

	mod_schema:add_multiplayer_mode("example:hot_zone", {
		default_access = "owner",
		object_types = {
			zone = zone,
			score = score,
		},
		access = {
			zone = { create = "host", update = "host", delete = "host" },
			score = { create = "owner", update = "owner", delete = "owner" },
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end
```

Правила:

- `visible_to` — `same_world`, `owner`, `team` или `everyone`; `team` (0..31)
  требует `visible_to = "team"`;
- `properties` проверяются по типам/диапазонам/max_text; required-свойства
  обязательны при создании;
- правила `access` (`owner`, `host`, `everyone`) действуют по имени слота в
  режиме и наследуют `default_access` для side-модов;
- лимиты B.2: 64 типа, 32 свойства, 16 режимов, 32 слота/access/настройки на
  режим.

## 4. Регистрация lua-режима

```lua
function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:hot_zone")
	mode:set_title("Hot Zone")
	mode:set_setting_default("hold_ms", 30000)

	mode:on_start(function(mode_ctx)
		mode_ctx.multiplayer_mode.show_message("Hold the center")
	end)

	mode:on_tick(function(mode_ctx, dt_ms)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		local zone_type = mode_ctx.multiplayer_mode.object_type("zone")
		if zone_type == nil then
			return
		end
		-- обновляйте реплицируемое состояние через ctx.net.objects / Object
	end)

	mode:on_host_start(function(mode_ctx)
		-- стали хостом: восстановите общие объекты и таймеры из реплик
	end)

	mode:on_finish(function(mode_ctx, reason)
		mode_ctx.log("finished", reason)
	end)
end
```

Контекст режима:

- `mode_ctx.multiplayer_mode.setting(name)` читает разрешённую настройку;
- `mode_ctx.settings` содержит разрешённые значения настроек;
- `mode_ctx.multiplayer_mode.object_type(slot)` возвращает `ObjectType` handle
  для слота или `nil, error`;
- `mode_ctx.multiplayer_mode.context()` возвращает
  `{ multiplayer_mode_name, multiplayer_mode_version, world_id, station_id,
  host_station_id, tick, time_ms, map_size = {x, y}, settings = {...} }`;
- `is_host()`, `show_message(text)`, `finish(reason)`, `set_compass(x, y,
  world?)`, `set_spawn(x, y)` — локальные presentation-интенты;
- `finish` локален: сначала реплицируйте результат, затем завершайте режим на
  каждом клиенте.

Встроенные драйверы выбираются в `mod:start` через
`mode:use_checkpoint_race()` или `mode:use_timed_race()` и их сеттеры
(`set_pass_radius`, `set_progress_field`, `set_timer_field`, ...). Они требуют
соответствующие слоты/настройки; см.
[`examples/checkpoint-race.md`](../../../spec/mod-api/examples/checkpoint-race.md).

## 5. Реплицируемые объекты

При `requires = ["net.objects", ...]` мод получает `ctx.net`:

```lua
function mod:start(ctx)
	local marker_type = mod:register_object_type("example:control_point_marker")

	local creation = ctx.net.objects.create(marker_type, {
		world_id = ctx.net.status().world_id,
		x = 1500,
		y = 900,
		radius = 500,
		visible_to = "everyone",
		properties = { holder_station = 0, active = true },
		view = { model = "Teleport", height = 128, scale = 2.0, label = "Point" },
	})

	creation:on_created(function(object)
		object:set("active", true)
		object:set_visible_to("team", 3)
		object:set_view({ label = "Blue point" })
	end)

	creation:on_rejected(function(error)
		ctx.log("rejected", error.code, error.message)
	end)
end
```

- `create(object_type, options)` возвращает `ObjectCreation` (или `nil, error`
  для неизвестного типа, неверных свойств или полной очереди). `state()` —
  `pending`, `created`, `rejected` или `cancelled`; terminal callbacks
  вызываются один раз.
- `get(id)` возвращает `Object` handle или `nil`;
  `find({ object_type, world_id, station_id, visible_to, team, properties,
  near, limit })` возвращает snapshot до 1024 записей;
  `delete(id)` ставит удаление в очередь.
- `Object:get/set`, `:set_view`, `:set_visible_to`, `:delete`, `:revision`,
  `:is_valid`, `:can_update`, `:can_delete`,
  `:on("updated"/"removed"/"rejected", fn)`.
- `ctx.net.objects.on("created" | "updated" | "removed" | "rejected", fn)`
  подписывает мод целиком; `created` вызывается, когда создатель связывает
  локальный объект, `rejected` получает `(creation, error)`.
- Обновления объединяются на объект за тик; чтение использует локальные
  revision handle, устаревшее обновление отклоняется `stale_revision`.
- Лимиты: 32 поставленных в очередь create/update/delete, 1024 активных
  объекта на мод, 256 событий объектов за тик, значения из приложения B.3.

## 6. Видимость, access и миграция хоста

| Кому видно | Получатели | Между мирами |
| --- | --- | --- |
| `same_world` | игроки мира объекта | нет |
| `owner` | станция-владелец | да |
| `team` | игроки той же команды | да |
| `everyone` | все игроки | да |

`team` без явного значения использует цвет владельца. Правила access
проверяются сервером: create/update/delete разрешены по правилу слота
`access` (`owner`, `host`, `everyone`) и по умолчанию берут `default_access`
режима (для `mod_schema` по умолчанию `owner`; side-моды наследуют активный
режим).

Миграция хоста управляется состоянием: все долговечные значения (зона, счёт,
таймер, результат) живут в реплицируемых объектах. Новый хост читает
snapshot'ы, возобновляет таймеры по реплицированным значениям и вызывает
`on_host_start`; локальные переменные Lua не переживают смену хоста.

## 7. Side-моды

Side-мод не регистрирует режим; он использует `ctx.net.objects` и callbacks:

1. проверьте наличие `ctx.net` и `ctx.net.status().connected`;
2. используйте собственные namespaced-типы и имена слотов;
3. обрабатывайте события `created`/`updated`/`removed`/`rejected`;
4. ограничивайте количество реплик и очищайте их при смене мира/смерти;
5. не вызывайте `ctx.multiplayer_mode` (он доступен только в callbacks
   режима).

## 8. Лимиты, протокол и совместимость

- Wire-протокол: `VANGERS-OBJECTS/4` (типы объектов, visibility/team,
  properties, `content_hash`) и `VANGERS-GAMECONFIG/4` (слоты режима, access,
  settings schema/values, хеши модов).
- Сервер проверяет диапазоны/типы свойств, access, visibility, миграцию хоста,
  идемпотентные create и `OBJECT_REJECTED` (`0xE7`); клиент получает отказ
  через `ObjectCreation:on_rejected` / `ctx.net.objects.on`.
- Сохранения: type-aware live-сохранения хранят снимки объектов (`VSO2`,
  принимает `VSO1`), состояние движков (`VSE1` v2) и загруженные content-паки;
  неизвестные объекты отбрасываются с предупреждениями в recovery-режиме.
- Политика ошибок: сломанный callback отключает только его и увеличивает
  `callbacks_disabled`; ошибка `on_tick` режима завершает режим с
  `script_error`.

Текущее as-built описание — в [`network-mods.md`](../../network-mods.md), wire/hash
детали — в [`spec/mod-api/08-multiplayer.md`](../../../spec/mod-api/08-multiplayer.md).
