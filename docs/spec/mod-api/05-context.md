# 5. Контекст мода и core-пространства

## 5.1. Два контекста

В API есть два разных `ctx`:

| Контекст | Кто получает | Что содержит |
| --- | --- | --- |
| **mod context** | `mod:start`, `mod:on_stop`, callbacks объектов | зависимости мода: core + разрешённые host-пространства |
| **контекст режима** | `on_start` / `on_tick` / `on_finish` режима | состояние активного режима + `ctx.multiplayer_mode` |

Они не взаимозаменяемы. Mod context отвечает на вопрос «что мне
разрешено», контекст режима — «что сейчас происходит в режиме».

В callbacks объекта всегда приходит **mod context**. Если объекту нужно
состояние режима, он вызывает `ctx.multiplayer_mode.context()`.

## 5.2. Mod context

```lua
ctx = {
	name = "turret",
	version = "1.0.0",
	api = 2,

	log = ...,
	diagnostics = ...,
	events = ...,
	timer = ...,
	rng = ...,
	save = ...,
	mods = { shared = ... },

	content = ...,   -- requires content
	world = ...,     -- requires world.read / world.command
	net = ...,       -- requires net.*
	multiplayer_mode = ...,      -- requires multiplayer_mode
	input = ...,     -- requires input
	ui = ...,        -- requires ui
	audio = ...,     -- requires audio
	fx = ...,        -- requires fx
}
```

Правила:

- `ctx` read-only; запись — ошибка `ctx_read_only`;
- `ctx.name`, `ctx.version`, `ctx.api` — копии манифеста;
- core-поля есть всегда;
- host-поля есть только при соответствующем `requires`;
- обращение к известному, но не разрешённому полю поднимает
  `mod '<name>' requires '<cap>'`;
- `ctx.mods` содержит только declared dependencies;
- `ctx` не содержит глобальный `vangers` и не заменяет его.

## 5.3. `ctx.log`

```lua
ctx.log("turret deployed at", x, y)
```

| Параметр | Правило |
| --- | --- |
| аргументы | любые; приводятся через `tostring` |
| разделитель | пробел |
| строка | максимум 1024 байта; лишнее обрезается |
| префикс | `[mod:<name>]` добавляет хост |

`ctx.log` — не `print`. Он пишет в общий лог с именем мода и не
участвует в save/replay.

## 5.4. `ctx.diagnostics`

```lua
ctx.diagnostics.counter("shots", 1)
ctx.diagnostics.metric("hold_ms", held_ms)
ctx.diagnostics.report()
```

| Функция | Возвращает | Назначение |
| --- | --- | --- |
| `counter(name, delta)` | ничего | счётчик; `delta` по умолчанию `1` |
| `metric(name, value)` | ничего | последнее значение |
| `report()` | table | снимок счётчиков и метрик |
| `snapshot()` | table | алиас `report()` |
| `reset()` | ничего | очистить диагностику мода |

Имена — `[a-z][a-z0-9_.]*`, до 64 байт. Диагностика не входит в хеши
и не реплицируется.

## 5.5. `ctx.events`

```lua
local sub = ctx.events.on("world.tick", function(ctx, event)
	ctx.log("tick", event.tick)
end)

sub:off()
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `on(name, fn)` | `Subscription` | подписка |
| `once(name, fn)` | `Subscription` | один вызов |
| `off(subscription)` | ничего | отменить подписку |
| `clear(name?)` | ничего | отменить все или по имени |
| `catalog()` | array<string> | известные события |
| `is_known(name)` | boolean | есть ли событие |
| `describe(name)` | table или nil | описание payload |

Правила:

- callback получает `(ctx, event)`;
- `ctx` — тот же mod context;
- подписки mod-scoped: отменяются при выгрузке мода;
- одно и то же имя можно слушать несколько раз;
- ошибка в callback логируется и отключает только эту подписку;
- события доставляются в детерминированном порядке.

### Каталог событий

| Событие | Payload |
| --- | --- |
| `world.tick` | `{ tick, time_ms }` |
| `world.actor_created` | `{ actor_id, station_id, world_id, actor_kind }` |
| `world.actor_removed` | `{ actor_id, reason }` |
| `world.player_joined` | `{ station_id, actor_id, world_id }` |
| `world.player_left` | `{ station_id, actor_id, world_id }` |
| `world.changed` | `{ world_id, world_name }` |
| `net.connected` | `{ station_id, world_id }` |
| `net.disconnected` | `{ reason }` |
| `net.object_created` | `{ object }` |
| `net.object_updated` | `{ object }` |
| `net.object_removed` | `{ object, reason }` |
| `net.object_rejected` | `{ creation, error }` |
| `multiplayer_mode.started` | `{ multiplayer_mode_name, world_id }` |
| `multiplayer_mode.finished` | `{ multiplayer_mode_name, reason }` |
| `multiplayer_mode.host_changed` | `{ host_station_id }` |
| `input.action` | `{ action, payload }` |
| `ui.transition` | `{ from, to, reason }` |

События `net.object_*` приходят до `world.tick` и до `multiplayer_mode:on_tick`.
Очередь — не более 256 событий на тик; при переполнении самое старое
событие отбрасывается и увеличивается диагностический счётчик.

## 5.6. `ctx.timer`

```lua
local timer = ctx.timer.after(1000, function(ctx, timer)
	ctx.log("one second")
end)

local repeat_timer = ctx.timer.every(250, function(ctx, timer)
	-- ...
end)

ctx.timer.cancel(repeat_timer)
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `after(ms, fn)` | `Timer` | один вызов |
| `every(ms, fn)` | `Timer` | повтор |
| `cancel(timer)` | boolean | отменить |
| `pending()` | array<Timer> | активные таймеры мода |

Правила:

- `ms` — целое `0..86400000`;
- таймеры тикают по игровому времени, а не по wall-clock;
- callback получает `(ctx, timer)`;
- таймеры автоматически отменяются при выгрузке мода;
- `after(0, fn)` срабатывает на следующем тике, не синхронно;
- ошибка в callback логируется и отменяет таймер.

## 5.7. `ctx.rng`

```lua
local roll = ctx.rng.int("loot", 100)      -- 0..99
local chance = ctx.rng.float("loot")       -- [0, 1)
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `int(stream, limit)` | integer `0..limit-1` | `limit > 0` |
| `float(stream)` | number `[0, 1)` | — |
| `seed(stream, value)` | ничего | 32-bit |
| `get_state(stream)` | integer | 32-bit |
| `set_state(stream, value)` | ничего | 32-bit |
| `stream(name)` | bound object | `int/float/seed/get_state/set_state` |

Правила:

- `stream` — `[a-z][a-z0-9_.]*`, 1..64 байта;
- потоки мода автоматически namespaced: `turret/loot`;
- разные имена — независимые потоки;
- поток создаётся при первом обращении и сеется FNV-1a от имени;
- `math.random` запрещён (раздел 2.5);
- `ctx.rng` не сохраняется автоматически; для replay сохраняйте
  `get_state` через `ctx.save`.

## 5.8. `ctx.save`

```lua
ctx.save.set("deployed", true)
local deployed = ctx.save.get("deployed")
ctx.save.clear()
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `set(key, value)` | ничего | `value = nil` удаляет ключ |
| `get(key)` | value или nil | — |
| `clear()` | ничего | очистить namespace мода |

Правила:

- ключи мода namespaced: `turret/deployed`;
- ключ — строка 1..128 байт;
- значения — только сериализуемые данные (boolean, integer, number,
  string, table);
- функции, userdata, threads и циклы запрещены;
- `ctx.save` не является базой данных: это небольшие флаги и
  состояния;
- versioned save API (`schema`, `migrate`) остаётся host-level и в
  mod API v1 не входит.

## 5.9. `ctx.mods`

```lua
local shared = ctx.mods.shared
shared.deploy(player)
```

Правила:

- доступны только моды из `dependencies`;
- значение — публичная таблица `mod` зависимости;
- если зависимость не загрузилась, зависимый мод тоже не стартует;
- обращение к недекларированному моду — ошибка
  `mod '<name>' is not a declared dependency`;
- `ctx.mods` read-only; нельзя подменить таблицу зависимости.

## 5.10. Host-пространства

| Пространство | Capability | Где доступно |
| --- | --- | --- |
| `ctx.content` | `content` | live, headless |
| `ctx.world` | `world.read` / `world.command` | live, headless |
| `ctx.net` | `net.status` / `net.objects` / `net.actions` | live с network sink |
| `ctx.multiplayer_mode` | `multiplayer_mode` | live, headless с режимом |
| `ctx.input` | `input` | live |
| `ctx.ui` | `ui` | live |
| `ctx.audio` | `audio` | live |
| `ctx.fx` | `fx` | live |

Если пространство недоступно на хосте (например, `net` в
single-player), оно всё равно присутствует при объявленной
capability, но его функции возвращают `nil, "not connected"` или
`false, "not connected"`. Это лучше, чем `nil`-таблица: код мода
может проверить `ctx.net.status().connected`.

`ctx.multiplayer_mode` — отдельный случай: в обычной single-player кампании
namespace может присутствовать, но режим не активен;
`ctx.multiplayer_mode.context()` возвращает `nil`. Подробнее — в
[07-multiplayer-modes.md, 7.4](07-multiplayer-modes.md#74-где-режим-активен).

## 5.11. `ctx.content`

```lua
local type_info = ctx.content.types.get("turret:turret")
local text = ctx.content.text.get("turret.label")
local item = ctx.content.data.get("items/repair")
```

| Функция | Возвращает | Назначение |
| --- | --- | --- |
| `data.get(path)` | value или nil | read-only базовые данные |
| `data.list(prefix?)` | array<string> | список путей |
| `types.get(name)` | table или nil | sealed-тип |
| `types.list()` | array<table> | все типы |
| `types.find(filter)` | array<table> | фильтр по name/kind |
| `text.get(key)` | string или nil | текст |
| `toml.parse(text)` | table | TOML-парсер |

`content.types` — sealed-каталог: после `seal_mod_schema` его нельзя
менять. `content.packs` (writable registry) в mod API v1 не
экспортируется: мод добавляет контент через `content/` на загрузке.

## 5.12. `ctx.world`

```lua
local player = ctx.world.local_player()
local near = ctx.world.find({
	actor_kind = "player",
	near = { x = 100, y = 200, radius = 500 },
	limit = 8,
})
```

| Функция | Возвращает | Capability |
| --- | --- | --- |
| `get(actor_id)` | `Actor` или nil | `world.read` |
| `list(filter?)` | array<Actor> | `world.read` |
| `find(filter)` | array<Actor> | `world.read` |
| `neighbors(actor_id, radius)` | array<Actor> | `world.read` |
| `local_player()` | `Actor` или nil | `world.read` |
| `list_players()` | array<Actor> | `world.read` |
| `list_actors()` | array<Actor> | `world.read` |
| `reload()` | boolean | `world.read` |

Контекстные геттеры:

| Поле | Тип | Значение |
| --- | --- | --- |
| `ctx.world.tick` | integer | текущий тик |
| `ctx.world.time_ms` | integer | игровое время |
| `ctx.world.state_hash` | string | хеш состояния |

Фильтр:

| Ключ | Значение |
| --- | --- |
| `actor_id` | точный id |
| `station_id` | точная станция |
| `world_id` | точный мир |
| `actor_kind` | `player`, `mech`, `npc`, `object` |
| `near` | `{ x, y, radius }` |
| `limit` | максимум записей |

`Actor`:

| Метод | Возвращает |
| --- | --- |
| `:id()` | actor id |
| `:station_id()` | station id |
| `:world_id()` | world id |
| `:x()`, `:y()` | координаты |
| `:radius()` | радиус |
| `:actor_kind()` | тип актора |
| `:is_player()` | boolean |
| `:is_alive()` | boolean |
| `:get(field)` | поле snapshot |

`Actor` — копия snapshot. Мутация handle не меняет мир; для мутаций
используйте `ctx.world.command.*`.

### Команды мира

```lua
local add_item_request = ctx.world.command.inventory.add({
	actor_id = player:id(),
	item = "repair",
	count = 1,
})
```

| Пространство | Примеры |
| --- | --- |
| `inventory` | `add`, `remove`, `drop`, `attach`, `detach`, `use` |
| `trade` | `buy`, `sell`, `restock_item`, `assort_item` |
| `combat` | `fire`, `reload`, `set_mode`, `damage` |
| `spawn` | `object`, `effect`, `generic`, `despawn_*` |
| `travel` | `enter_town`, `to_world`, `teleport`, `universe_*` |

Все команды возвращают `CommandRequest`:

| Метод | Возвращает |
| --- | --- |
| `:id()` | id запроса |
| `:state()` | `pending`, `applied`, `rejected` |
| `:on_result(fn)` | подписка на успех |
| `:on_rejected(fn)` | подписка на отказ |

Payload'ы команд не меняются этой спецификацией; меняются только
пути и то, что возвращается handle, а не «магический» `true`.
`ctx.world.command.get_results()` остаётся для polling-кода.

## 5.13. `ctx.net`

```lua
local status = ctx.net.status()
if status.connected then
	ctx.log("station", status.station_id)
end
```

| Функция | Возвращает |
| --- | --- |
| `ctx.net.status()` | `{ connected, is_host, station_id, world_id, host_station_id, map_size }` |
| `ctx.net.objects.*` | см. [06-objects.md](06-objects.md) |
| `ctx.net.actions.chat(text)` | request |
| `ctx.net.actions.respawn()` | request |
| `ctx.net.actions.team(team_id)` | request |
| `ctx.net.actions.request(action, payload)` | request |
| `ctx.net.actions.pending()` | array |
| `ctx.net.actions.clear()` | ничего |

`ctx.net.status()` доступен при `net.status`, `net.objects` или
`net.actions`. В single-player `connected = false`, `station_id = 0`.

## 5.14. `ctx.multiplayer_mode`

`ctx.multiplayer_mode` — runtime-фасад активного режима. В mod context он
привязан к текущему режиму; в контексте режима — к тому же режиму.

| Метод | Возвращает | Назначение |
| --- | --- | --- |
| `context()` | table или nil | контекст режима |
| `setting(name?)` | value или table | значение(я) настроек |
| `is_host()` | boolean | локальный клиент — хост |
| `object_type(slot)` | string или nil | canonical object type слота |
| `show_message(text)` | boolean | transient-сообщение |
| `set_compass(x, y, world_id?)` | boolean | компас |
| `set_spawn(x, y)` | boolean | точка спавна |
| `finish(reason)` | boolean | локально завершить режим |

`ctx.multiplayer_mode` доступен при `requires = ["multiplayer_mode"]`. Если режим не активен,
`context()` возвращает `nil` (target; current возвращает таблицу с
`active = false`), а `finish` — `false, "no active multiplayer mode"`.
`show_message` принимает 1..256 байт; более длинный текст обрезается.

## 5.15. `ctx.input`

```lua
local queue = ctx.input.new_queue("deploy")
queue:request("key", { key = "T" })
local pending = queue:pending()
```

| Функция | Возвращает |
| --- | --- |
| `new_queue(name)` | `InputQueue` |
| `actions()` | array<string> |

`InputQueue`:

| Метод | Возвращает |
| --- | --- |
| `:request(action, payload)` | boolean |
| `:pending()` | array |
| `:clear()` | ничего |

Очередь — до 32 интентов. Payload'ы действий не меняются этой
спецификацией. `input` доступен только в live.

## 5.16. `ctx.ui`

`ctx.ui` — live-only. Целевая поверхность:

```text
ctx.ui.new / push / pop / replace / current / can_transition / apply
ctx.ui.flow / layout / renderer / screen / snapshot / state / text
ctx.ui.panels.<name>
```

Панели и вёрстка описаны в UI-документации; эта спецификация
фиксирует только namespace и то, что UI не доступен в headless.
`ctx.ui` требует `requires = ["ui"]`.

## 5.17. `ctx.audio` и `ctx.fx`

```lua
ctx.audio.request("explosion_cruster", 128)
ctx.audio.play_music("turret:theme")

ctx.fx.request("effect", "explosion", {
	effect_id = 3,
	power = 65536,
	x = 100,
	y = 200,
})
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `audio.request(name, distance?)` | id или `nil, error` | до 32 интентов |
| `audio.play_music(name)` | id или `nil, error` | — |
| `audio.pending()` | array | копии |
| `audio.clear()` | ничего | — |
| `fx.request(kind, name, params)` | id или `nil, error` | до 64 интентов |
| `fx.pending()` | array | копии |
| `fx.clear()` | ничего | — |

`kind` для fx: `effect`, `deform`, `crater`. Аудио и fx — transient:
не входят в save, replay и хеши.

## 5.18. Callback-контексты

| Callback | Контекст | Аргументы |
| --- | --- | --- |
| `ctx.events.on` | mod | `ctx, event` |
| `ctx.timer.*` | mod | `ctx, timer` |
| `ObjectType:on_*` | mod | `ctx, object, ...` |
| `MultiplayerMode:on_*` | контекст режима | `ctx, ...` |
| `Object:on` | без ctx | `object` / `reason` |
| `net.objects.on` | без ctx | `object` / `reason` |
| `ObjectCreation:on_*` | без ctx | `object` / `error` |

Если нужен `ctx` в `Object:on` или `ObjectCreation:on_*`, замкните его из
`mod:start`:

```lua
function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")
	turret_type:on_create(function(_, object)
		object:on("removed", function(reason)
			ctx.log("removed", reason)
		end)
	end)
end
```

## 5.19. Ошибки контекста

| Код | Причина |
| --- | --- |
| `ctx_read_only` | запись в `ctx` |
| `ctx_unknown_namespace` | неизвестное поле `ctx` |
| `requires_missing` | известное, но не разрешённое поле |
| `not_connected` | сеть недоступна |
| `not_available` | пространство недоступно на хосте |
| `invalid_argument` | неверный тип аргумента |
| `limit_exceeded` | превышен лимит очереди/подписок |

Ошибки `ctx_read_only` и `requires_missing` — ошибки автора; они
бросаются как Lua error. `not_connected` и `not_available` —
ожидаемые runtime-ошибки; они возвращаются как `nil, error`.
