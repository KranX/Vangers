# 2. Загрузка, фазы и песочница

## 2.1. Один загрузчик

`mod.toml` парсится **один раз**. Один `ModPackage` содержит манифест,
Lua-chunk, `mod_schema`, поведение и состояние загрузки. `ScriptHost` и
`GameData` не читают один и тот же файл двумя разными парсерами.

```text
ModPackage
├─ root             path
├─ manifest         Manifest
├─ chunk            Lua function | nil
├─ mod              table | nil
├─ mod_schema         CompiledModSchema | nil
├─ behavior         BehaviorRegistry | nil
├─ status           discovered | manifest_ok | mod_schema_ok | loaded | failed
└─ errors           [Diagnostic]
```

## 2.2. Discovery

Загрузчик сканирует `mods/`:

1. Каждый непосредственный подкаталог с `mod.toml` — кандидат.
2. Подкаталог без `mod.toml` игнорируется; в `--strict-mods` — ошибка
   `manifest_missing`.
3. Порядок обхода не влияет на результат: моды сортируются по имени.
4. Пользовательский или серверный список disabled применяется после
   discovery; disabled мод не участвует в manifest и не может быть
   зависимостью.

Встроенные моды и content-паки загружаются тем же загрузчиком, если у
них есть `mod.toml`. Base-контент без манифеста — отдельный слой, он не
считается модом.

## 2.3. Порядок фаз

```text
discover
  -> parse_manifest
  -> resolve_dependencies
  -> load_chunk
  -> run_mod_schema
  -> validate_mod_schema
  -> compile_mod_schema
  -> merge_registries
  -> send_or_freeze
  -> seal_mod_schema
  -> run_start
  -> runtime
  -> stop
```

Точные правила:

| Фаза | Что происходит | Ошибка |
| --- | --- | --- |
| `parse_manifest` | TOML, ключи, типы, имена | structural |
| `resolve_dependencies` | topological sort, версии, циклы | structural |
| `load_chunk` | выполняется top-level `main.lua` | mod_schema |
| `run_mod_schema` | вызывается `mod:init(mod_schema)` | mod_schema |
| `validate_mod_schema` | имена, диапазоны, слоты, ссылки | mod_schema |
| `compile_mod_schema` | registry + game config + `mod_schema_hash` | mod_schema |
| `merge_registries` | объединение типов объектов и режимов всех модов | structural |
| `send_or_freeze` | отправка на сервер или локальная фиксация | network |
| `seal_mod_schema` | `mod_schema` становится read-only | — |
| `run_start` | вызывается `mod:start(ctx)` | behavior |
| `runtime` | callbacks, события, команды | runtime |
| `stop` | `mod:on_stop(ctx)`, отмена подписок | warning |

`run_mod_schema` идёт **до** `run_start`: `mod_schema` — это данные, которые
можно проверить, не запуская поведение. `run_start` идёт **после**
`seal_mod_schema`: поведение видит только зафиксированный `mod_schema`.

## 2.4. Top-level `main.lua`

Chunk загружается и выполняется один раз. Top-level код ДОЛЖЕН быть
чистым:

- нельзя обращаться к `vangers`, `io`, `os`, `require`, `debug`;
- нельзя читать файлы, сеть, время и таймеры;
- нельзя вызывать `mod:init` или `mod:start` вручную;
- можно объявлять локальные функции, константы и таблицы;
- можно заполнять `mod` публичными полями и функциями.

Загрузчик вызывает:

```lua
local mod = chunk(mod_table)  -- mod_table: таблица + методы загрузчика
mod:init(mod_schema)            -- если функция есть
mod:start(ctx)                -- если функция есть
mod:on_stop(ctx)              -- при выгрузке, если функция есть
```

`mod:init` / `mod:start` / `mod:on_stop` — методы таблицы `mod`.
Вызов идёт с `mod` как `self`.

Chunk ДОЛЖЕН вернуть таблицу `mod`; каноническая форма — `return mod`.
Если chunk вернул другую таблицу без методов загрузчика,
`mod:register_object_type` / `mod:register_multiplayer_mode` в ней не работают.

Если `main.lua` вернул не таблицу — ошибка `manifest_bad_module`.
Если `main.lua` вернул таблицу без `init` и без `start`, это
допустимо: мод может быть полностью content-only, но тогда он не
должен объявлять `mod_schema`.

## 2.5. Mod sandbox

Весь код мода выполняется в одной песочнице. Это не «песочница только
на время `mod:init`»: `mod:start` работает в том же окружении, но
получает `ctx`.

### Разрешено

- `assert`, `error`, `ipairs`, `pairs`, `next`, `select`;
- `tonumber`, `tostring`, `type`;
- `pcall`, `xpcall`;
- `string`, `table`, `math` (кроме `random` / `randomseed`);
- `utf8`, если он есть в сборке Lua;
- `setmetatable` для собственных таблиц;
- `getmetatable` для собственных таблиц; для host-объектов он
  возвращает `nil`.

### Запрещено

- `vangers` и любое глобальное host-API;
- `io`, `os`, `package`, `debug`;
- `require`, `dofile`, `loadfile`, `load`, `loadstring`;
- `rawget`, `rawset` — нельзя обходить `__index` у `ctx`;
- `collectgarbage` — не детерминирован и не нужен моду;
- `print` — используйте `ctx.log`;
- `coroutine` — моду не нужны собственные планировщики;
- `math.random`, `math.randomseed` — используйте `ctx.rng`;
- `os.time`, `os.clock`, `os.date` — используйте `ctx.world.time_ms`.

### Почему `math.random` запрещён и в поведении

Если разрешить `math.random` в `mod:start`, два клиента с одинаковым
кодом получат разные последовательности, и multiplayer разойдётся.
Детерминированный источник — только `ctx.rng` с именованными
потоками. Запрет действует на весь мод, а не только на `mod_schema`.

### `ctx` и `mod_schema` — не глобальные

`mod_schema` передаётся аргументом в `mod:init`, `ctx` — аргументом в
`mod:start` и callbacks. Мод не может получить их из глобальной
таблицы. Это делает мод тестируемым: можно передать fake `ctx`.

## 2.6. Фаза `mod_schema`: что это значит на практике

`mod:init` — это код, но код с ограничениями:

- доступен только `mod_schema` и чистый stdlib;
- нет `vangers.*`, I/O, таймеров, событий, сети и файлов;
- `math.random` запрещён: схема должна быть детерминированной;
- `mod:init` не должен иметь побочных эффектов;
- если `mod:init` бросает ошибку, мод не попадает в manifest и registry.

Вычисляемые схемы разрешены:

```lua
function mod:init(mod_schema)
	for wave = 1, 5 do
		local name = string.format("example:wave_%d", wave)
		local wave_object = mod_schema:add_object_type(name, {
			visible_to = "everyone",
			properties = {
				index = {
					type = "int",
					min = 1,
					max = 5,
					required = true,
				},
			},
		})
	end
end
```

Результат детерминирован: порядок типов объектов нормализуется сортировкой,
поэтому `mod_schema_hash` не зависит от порядка вызовов.

## 2.7. Фаза поведения

`mod:start(ctx)` получает `ctx` — явный набор зависимостей. В нём
только core-пространства и то, что разрешено `requires`:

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
	mods = { shared = ... },   -- только declared dependencies
	content = ...,             -- если requires content
	world = ...,               -- если requires world.read / world.command
	net = ...,                 -- если requires net.*
	multiplayer_mode = ...,                -- если requires multiplayer_mode
	input = ...,               -- если requires input
	ui = ...,                  -- если requires ui
	audio = ...,               -- если requires audio
	fx = ...,                  -- если requires fx
}
```

Если мод обращается к известному, но не разрешённому пространству,
`ctx` поднимает ошибку:

```text
mod 'turret' requires 'net.objects'
```

Это лучше, чем `nil` и `attempt to index a nil value`: автор сразу
видит, какую capability нужно добавить.

`ctx` read-only: запись в него — ошибка. Публичное состояние мода
живёт в `mod`, а не в `ctx`.

## 2.8. Ошибки и политика

| Фаза | Ошибка | Single-player | Multiplayer |
| --- | --- | --- | --- |
| Manifest | bad `mod.toml` | набор не загружается | join отклоняется |
| ModSchema | `mod:init` или валидация | мод disabled; dependents disabled | join отклоняется |
| Behavior | `mod:start` | мод unload; dependents unload | клиент отключается |
| Runtime callback | ошибка в `on_tick` | callback disabled, лог | callback disabled, лог |
| Runtime multiplayer mode tick | ошибка в `multiplayer_mode:on_tick` | режим finish(`script_error`) | то же + лог |

`NetworkMods()` возвращает только пакеты со статусом `loaded`. Мод,
который упал, не участвует в сравнении manifest.

Если хост запущен с `--ext-types=off`, мод с непустым `mod_schema`
отклоняется с `mod_schema_ext_objects_disabled`. Content-only мод без
объектов и режимов загружается: ему не нужен registry.

### Ошибка в callback

Callback вызывается под `pcall`. При ошибке:

1. пишется `diagnostic` с mod name, callback name, object id;
2. callback отключается до конца сессии;
3. остальные callbacks и мод продолжают работать.

Для `multiplayer_mode:on_tick` поведение жёстче: режим не может продолжаться без
тика, поэтому он завершается с reason `script_error`.

### Ошибка в `on_stop`

Логируется как warning, но не меняет статус мода: выгрузка уже
началась.

## 2.9. Выгрузка

Порядок:

1. прекращаются новые callbacks и таймеры;
2. вызывается `mod:on_stop(ctx)` в обратном порядке загрузки;
3. отменяются все подписки и таймеры мода;
4. `mod` удаляется из `vangers.mods.<name>`;
5. если мод был хостом режима, запускается штатная миграция хоста.

`on_stop` не должен создавать объекты, отправлять команды или
завершать режим. Это место для очистки внешних ресурсов и логов.

## 2.10. Хеши на этапе загрузки

Загрузчик считает:

- `package_hash` — по файлам пакета;
- `mod_schema_hash` — по скомпилированному `mod_schema`;
- `behavior_hash` — по `main.lua`;
- `view_hash` — по зарегистрированным view-значениям (диагностика).

Точные правила — в [08-multiplayer.md](08-multiplayer.md).

## 2.11. Детерминизм загрузки

- моды загружаются в топологическом порядке, ties — по имени;
- объекты и режимы в registry сортируются по canonical name;
- поля сортируются по имени;
- `mod_schema_hash` не зависит от порядка вызовов в `mod:init`;
- `behavior_hash` не зависит от порядка файлов (в v1 файл один);
- `view_hash` сортирует значения по ключу.

Если два запуска дают разные хеши на одном пакете — это баг
загрузчика, а не мода.
