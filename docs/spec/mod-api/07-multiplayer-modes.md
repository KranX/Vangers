# 7. Multiplayer-режимы

## 7.1. Модель

```text
MultiplayerMode
├─ schema
│  ├─ name, version
│  ├─ objects: slot -> object
│  ├─ default_access
│  ├─ access: slot -> { create, update, delete }
│  └─ settings
└─ behavior
   ├─ title
   ├─ setting defaults
   ├─ on_start / on_tick / on_finish / on_host_start
   └─ driver (checkpoint_race / timed_race) | nil
```

Схема режима описывает то, что должен знать сервер. Поведение
описывает то, что происходит на клиенте.

## 7.2. Объявление и регистрация

```lua
-- mod:init
local mode = mod_schema:add_multiplayer_mode("example:control_point", {
	default_access = "owner",
	object_types = {
		-- control_point_type и result_type объявлены выше
		control_point = control_point_type,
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
```

```lua
-- mod:start
local mode = mod:register_multiplayer_mode("example:control_point")
mode:set_title("Control Point")
mode:set_setting_default("hold_ms", 30000)
```

Правила:

- режим, объявленный в `mod:init`, должен быть зарегистрирован в
  `mod:start`;
- режим не может быть зарегистрирован, если он не объявлен;
- `mod:start` не может добавить тип объекта, слот, доступ или настройку;
- один мод может объявить несколько режимов;
- режим без типов объектов допустим, если он не объявляет `access`.

## 7.3. Lifecycle

```text
inactive
  -> starting
  -> active
  -> finishing
  -> finished
```

| Переход | Что происходит |
| --- | --- |
| `inactive -> starting` | контекст режима создан, настройки разрешены |
| `starting -> active` | вызван `on_start`; драйвер инициализирован |
| `active` | каждый тик вызывается `on_tick` или драйвер |
| `active -> finishing` | вызван `finish(reason)` |
| `finishing -> finished` | вызван `on_finish`, режим больше не тикает |

Правила:

- `on_start` вызывается один раз на клиенте;
- `on_tick` вызывается только в `active`;
- `on_finish` вызывается один раз;
- `on_host_start` вызывается в `active` после миграции хоста;
- `finish` идемпотентен;
- после `finished` `ctx.multiplayer_mode.finish` возвращает `false`.

### Порядок старта

1. Создаётся контекст режима.
2. Разрешаются настройки: defaults из поведения + значения хоста.
3. Вызывается `multiplayer_mode:on_start`.
4. Если есть драйвер, он инициализирует объекты.
5. Режим становится `active`.

### Порядок тика

1. Доставляются `net.object_*` события.
2. Вызывается `world.tick`.
3. Вызывается `multiplayer_mode:on_tick` или драйвер.
4. Применяются очереди команд и объектов.
5. Вызываются `post_tick`-hooks хоста.

### Порядок завершения

1. `finish(reason)` помечает режим `finishing`.
2. Вызывается `race:on_finish` (если есть драйвер).
3. Вызывается `multiplayer_mode:on_finish`.
4. Режим становится `finished`.

## 7.4. Где режим активен

`multiplayer_mode` — это mod-режим, а не обычная single-player
кампания. Кампания — это base game; она не создаёт контекст режима.

| Сценарий | `multiplayer_mode` активен | Что видит мод |
| --- | --- | --- |
| Обычная single-player кампания | нет | `ctx.multiplayer_mode.context() == nil` |
| Multiplayer, game config выбрал режим | да | полный контекст режима |
| Headless с явно выбранным режимом | да, если харнесс активировал режим | контекст режима |
| Тест, который активировал контекст вручную | да | контекст режима |

Правила:

- `requires = ["multiplayer_mode"]` даёт namespace
  `ctx.multiplayer_mode`, но не активирует режим;
- в обычной кампании `ctx.multiplayer_mode` может присутствовать, но
  `context()` возвращает `nil`;
- `multiplayer_mode:on_start` не вызывается, пока режим не активирован;
- если мод хочет работать и в кампании, и в режиме, он проверяет
  `ctx.multiplayer_mode.context() ~= nil`;
- side-мод не должен предполагать, что режим вообще есть.

Текущая as-built реализация активирует schema 2 `multiplayer_mode` через
network game config (`StartMode`/`TickMode`/`FinishMode` в `LiveBehaviorHost`);
`VANGERS_GAME_MODE` — fallback выбора режима, а не включение режима в обычной
кампании. Live subset `ctx` описан в
[`scripting/spec/modding.md`](../../scripting/spec/modding.md).

## 7.5. Контекст режима

```lua
ctx = {
	multiplayer_mode_name = "example:control_point",
	multiplayer_mode_version = 1,
	world_id = 3,
	world_name = "Necross",
	map_size = { x = 4096, y = 4096 },
	station_id = 7,
	host_station_id = 7,
	tick = 12345,
	time_ms = 67890,
	settings = { hold_ms = 30000 },

	log = ...,
	diagnostics = ...,
	events = ...,
	timer = ...,
	rng = ...,
	save = ...,

	multiplayer_mode = {
		context = ...,
		setting = ...,
		is_host = ...,
		object_type = ...,
		show_message = ...,
		set_compass = ...,
		set_spawn = ...,
		finish = ...,
	},

	world = ...,   -- если requires world.read / world.command
	net = ...,     -- если requires net.*
}
```

Правила:

- контекст режима создаётся на время режима;
- `ctx.settings` — read-only копия разрешённых значений;
- `ctx.multiplayer_mode.context()` возвращает сам контекст;
- `ctx.multiplayer_mode.setting(name)` возвращает одно значение;
- `ctx.multiplayer_mode.object_type(slot)` возвращает `ObjectType` handle
  (или `nil, error`);
- `ctx.multiplayer_mode.is_host()` — локальный клиент является хостом;
- `ctx.multiplayer_mode.finish(reason)` — локальное завершение;
- `ctx.host_station_id` — текущий хост.

Контекст режима не содержит `mods`, `input`, `ui`, `audio`, `fx` по
умолчанию. Если режиму нужен UI, он объявляет `ui` и получает
`ctx.ui`.

## 7.6. Настройки

Схема — в `mod_schema`:

```lua
settings = {
	hold_ms = {
		type = "int",
		min = 1000,
		max = 600000,
	},
}
```

Значение по умолчанию — в поведении:

```lua
mode:set_setting_default("hold_ms", 30000)
```

Правила:

- каждое поле `settings` должно получить default;
- default проверяется по типу и диапазону;
- хост может переопределить default в game config;
- `ctx.settings` содержит итоговые значения;
- `ctx.multiplayer_mode.setting(name)` — одно значение;
- `ctx.multiplayer_mode.setting()` — копия таблицы;
- `settings` не содержит `multiplayer_mode`, `world`, `station`,
  `host`, `tick`, `time_ms`, `map_size`, `mod_schema_hash`,
  `behavior_hash`: это контекст, а не настройки.

## 7.7. Доступ

```lua
access = {
	control_point = {
		create = "host",
		update = "host",
		delete = "host",
	},
}
```

| Значение | Create | Update | Delete |
| --- | --- | --- | --- |
| `owner` | любой игрок; создатель — владелец | владелец | владелец |
| `host` | хост | хост | хост |
| `everyone` | любой игрок | любой игрок | любой игрок |

Правила:

- `default_access` применяется к слотам без явного правила;
- `access` ссылается на слот из `object_types`;
- сервер проверяет текущий и новый слот при update;
- side-мод использует `default_access` активного режима;
- `everyone` на update — осознанный выбор для result-объектов.

## 7.8. Хост и миграция

Хост — клиент, который настроил игру. Это не сервер симуляции: сервер
только хранит и пересылает состояние.

Правила:

- каждый клиент выполняет один и тот же Lua;
- durable state живёт в сетевых объектах, а не в Lua locals;
- при миграции хоста новый хост вызывает `on_host_start`;
- `on_host_start` должен восстановить host-owned объекты, а не
  пересоздавать историю;
- если хост пропал, сервер повышает следующего игрока и рассылает
  `multiplayer_mode.host_changed`;
- `ctx.multiplayer_mode.is_host()` обновляется до следующего тика.

```lua
mode:on_host_start(function(ctx)
	if not ctx.multiplayer_mode.is_host() then
		return
	end
	ensure_host_objects(ctx)
end)
```

`ensure_host_objects` должен быть идемпотентным: найти существующую
запись, создать только если её нет.

## 7.9. Finish reasons

Reason — строка `[a-z][a-z0-9_]*`, 1..64 байта. Она локальная: сервер
не завершает игру по reason.

Стандартные reasons:

| Reason | Значение |
| --- | --- |
| `chain_complete` | все checkpoint'ы собраны |
| `time_out` | время вышло |
| `score_target` | достигнут целевой счёт |
| `held` | точка удержана |
| `spawn_failed` | не удалось создать объект |
| `bad_settings` | настройки не прошли проверку |
| `script_error` | ошибка в Lua-режиме |
| `host_left` | хост покинул игру без замены |
| `manual` | завершено вручную |

Правила:

- reason не реплицируется автоматически;
- в мультиплеере сначала реплицируйте result-объект, потом вызывайте
  `finish` на каждом клиенте;
- каждый клиент завершает режим сам, из replicated state;
- `finish` не отправляет команду серверу.

## 7.10. Встроенные драйверы

Драйвер — это host-реализация правил, которая владеет тиком режима.
Мод настраивает его сеттерами.

```lua
local race = mode:use_checkpoint_race()
race:set_pass_radius(48)
race:set_progress_field("expected")
```

```lua
local race = mode:use_timed_race()
race:set_pass_radius(48)
race:set_timer_field("remaining_ms")
```

Полные сеттеры и требования — в
[04-behavior.md](04-behavior.md#47-встроенные-драйверы).

Кратко:

- `checkpoint_race` требует слоты `checkpoint`, `progress` и
  настройку `checkpoints_number`;
- `timed_race` требует слоты `checkpoint`, `timer` и настройку
  `time_limit_seconds`;
- драйвер владеет `on_tick`; `multiplayer_mode:on_tick` с драйвером
  запрещён;
- `on_start`, `on_finish`, `on_host_start` разрешены;
- драйвер сам создаёт и двигает объекты, сам переживает миграцию
  хоста.

## 7.11. Lua-режим

Режим без драйвера — это `on_start` / `on_tick` / `on_finish`:

```lua
function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)

	local held_ms = 0

	mode:on_start(function(ctx)
		held_ms = 0
		ctx.multiplayer_mode.show_message("Hold the center")
	end)

	mode:on_tick(function(ctx, dt_ms)
		local players = ctx.world.find({
			actor_kind = "player",
			near = { x = 1500, y = 900, radius = 500 },
		})

		if #players > 0 then
			held_ms = held_ms + dt_ms
		else
			held_ms = 0
		end

		if held_ms >= ctx.settings.hold_ms then
			ctx.multiplayer_mode.finish("held")
		end
	end)

	mode:on_finish(function(ctx, reason)
		if reason == "held" then
			ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end
```

## 7.12. Side-мод и режим

Side-мод не регистрирует режим:

- он объявляет свои типы объектов в своём `mod_schema`;
- использует `default_access` активного режима;
- проверяет `ctx.net.status().connected`;
- не вызывает `mod:register_multiplayer_mode`;
- не предполагает, что `ctx.multiplayer_mode.context()` не nil.

```lua
function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")

	turret_type:on_tick(function(ctx, object, dt_ms)
		local mode_ctx = ctx.multiplayer_mode.context()
		if mode_ctx == nil then
			return
		end
		local limit = mode_ctx.settings.some_limit
	end)
end
```

Side-мод под `host`-default будет отклонён, если режим не объявил
правило для его слота. Это ожидаемо: политика принадлежит режиму.

## 7.13. Ошибки

| Код | Причина |
| --- | --- |
| `behavior_unknown_multiplayer_mode` | регистрация необъявленного режима |
| `behavior_duplicate_registration` | повторная регистрация |
| `behavior_unregistered_multiplayer_mode` | режим объявлен, но не зарегистрирован |
| `multiplayer_mode_not_active` | `finish`/`setting` вне режима |
| `multiplayer_mode_already_finished` | повторный `finish` |
| `multiplayer_mode_bad_reason` | reason не по грамматике |
| `behavior_missing_setting_default` | нет default для настройки |
| `multiplayer_mode_bad_setting` | значение настройки вне диапазона |
| `behavior_driver_conflict` | драйвер + `on_tick` |
| `behavior_missing_slot` | драйверу не хватает слота |
| `multiplayer_mode_script_error` | ошибка в `on_tick` |
