# 4. Behavior API

## 4.1. `mod:start(ctx)`

Поведение описывается одной функцией:

```lua
function mod:start(ctx)
	-- регистрация объектов и режимов
	-- сеттеры view
	-- callbacks
end
```

Правила:

- вызывается один раз после `seal_mod_schema`;
- получает mod context (раздел 5);
- может быть пропущен, если мод не объявляет режимов и ему не нужно
  поведение;
- не может добавлять свойства, объекты, режимы, слоты, доступ или
  settings schema;
- регистрация ссылается только на объявленное в `mod:init`;
- ошибка в `mod:start` выгружает мод.

`mod:start` — не конструктор мира. Он регистрирует поведение; мир и
объекты создаются в callbacks режима или в публичных функциях мода.

## 4.2. Регистрация

```lua
local turret_type = mod:register_object_type("turret:turret")
local multiplayer_mode = mod:register_multiplayer_mode("example:control_point")
```

| Метод | Возвращает | Когда доступен |
| --- | --- | --- |
| `mod:register_object_type(name)` | `ObjectType` | только внутри `mod:start` |
| `mod:register_multiplayer_mode(name)` | `MultiplayerMode` | только внутри `mod:start` |

Правила:

- `name` ДОЛЖЕН быть объявлен в `mod_schema` этого мода;
- неизвестное имя — `behavior_unknown_object_type` / `behavior_unknown_multiplayer_mode`;
- повторная регистрация — `behavior_duplicate_registration`;
- тип объекта МОЖЕТ быть объявлен и не зарегистрирован: тогда у него view по
  умолчанию и нет поведения;
- режим, объявленный в `mod:init`, ДОЛЖЕН быть зарегистрирован в
  `mod:start`; иначе `behavior_unregistered_multiplayer_mode`;
- `mod:register_object_type` / `mod:register_multiplayer_mode` вне `mod:start` —
  `behavior_outside_start`.

Регистрация не создаёт объекты. Она только привязывает поведение к
типу объекта или режиму.

## 4.3. `ObjectType`: view

`ObjectType` настраивает вид по умолчанию для всех экземпляров этого
типа.

```lua
local turret_type = mod:register_object_type("turret:turret")
turret_type:set_model("BtrEng")
turret_type:set_height(0)
turret_type:set_scale(2.2)
turret_type:set_label("Turret")
```

| Метод | Значение | Диапазон |
| --- | --- | --- |
| `:set_model(name)` | имя модели | 0..64 байта; пустая строка допустима |
| `:set_height(value)` | смещение по высоте | `-32768..32767` |
| `:set_scale(value)` | масштаб | `0.01..100.0`, конечное число |
| `:set_label(text)` | подпись | 0..64 байта UTF-8 |

Правила:

- все сеттеры возвращают `self`, можно чейнить;
- значения — это **default view**; экземпляр может переопределить их в
  `create` через `view = {...}`;
- `set_model("")` очищает модель;
- `set_label("")` очищает подпись;
- значения попадают в `view_hash` как диагностика;
- `view` не входит в `mod_schema_hash` и не влияет на join.

View по умолчанию, если тип не зарегистрирован:

```text
model = ""
height = 0
scale = 1.0
label = ""
```

Renderer может рисовать debug-маркер для пустой модели; это поведение
хоста, а не части `mod_schema`.

## 4.4. `ObjectType`: callbacks

```lua
turret_type:on_create(function(ctx, object) end)
turret_type:on_tick(function(ctx, object, dt_ms) end)
turret_type:on_damage(function(ctx, object, amount, source_actor_id) end)
turret_type:on_destroy(function(ctx, object, reason) end)
```

| Callback | Когда | Аргументы |
| --- | --- | --- |
| `on_create` | объект появился в локальном view, включая snapshot | `ctx, object` |
| `on_tick` | каждый тик для объекта в локальном view | `ctx, object, dt_ms` |
| `on_damage` | локальный клиент применил урон | `ctx, object, amount, source_actor_id` |
| `on_destroy` | объект удалён из локального view | `ctx, object, reason` |

Правила:

- callback получает **mod context**, а не контекст режима; если нужен
  режим, используйте `ctx.multiplayer_mode.context()`;
- `object` — `Object`, валидный на время callback;
- `on_create` вызывается и для объектов, пришедших в snapshot при
  входе в мир;
- `on_tick` вызывается только для объектов текущего мира;
- `dt_ms` — целое число миллисекунд, обычно `16` или `33`;
- `on_damage` — уведомление, а не способ нанести урон; урон наносится
  через `ctx.world.command.combat.damage`;
- `on_destroy` получает reason: `deleted`, `world_left`, `rejected`,
  `despawned`;
- один callback на событие; повторная регистрация —
  `behavior_duplicate_callback`;
- ошибка в callback отключает его до конца сессии (раздел 2.8).

### `on_destroy` и handle

После `on_destroy` handle становится invalid:

```lua
turret_type:on_destroy(function(ctx, object, reason)
	ctx.log("turret " .. object:id() .. " removed: " .. reason)
	-- object:set(...) здесь уже нельзя
end)
```

Для `on_destroy` handle валиден только на время callback. Чтение
`id()` и `object_type()` допустимо; мутации — нет.

## 4.5. `MultiplayerMode`: настройка

```lua
local multiplayer_mode = mod:register_multiplayer_mode("example:control_point")
multiplayer_mode:set_title("Control Point")
multiplayer_mode:set_setting_default("hold_ms", 30000)
```

| Метод | Значение | Правило |
| --- | --- | --- |
| `:set_title(text)` | название режима | 1..64 байта |
| `:set_setting_default(name, value)` | default setting | поле объявлено в `settings` |
| `:on_start(fn)` | старт режима | один callback |
| `:on_tick(fn)` | тик режима | один callback |
| `:on_finish(fn)` | завершение | один callback |
| `:on_host_start(fn)` | клиент стал хостом | один callback |
| `:finish(reason)` | локально завершить режим | 1..64 байта |
| `:use_checkpoint_race()` | встроенный драйвер | возвращает helper |
| `:use_timed_race()` | встроенный драйвер | возвращает helper |

Правила:

- `set_setting_default` проверяет тип и диапазон; значение вне диапазона —
  `behavior_bad_setting_default`;
- `set_setting_default` для необъявленного поля — `behavior_unknown_setting`;
- каждое поле settings ДОЛЖНО иметь default; иначе
  `behavior_missing_setting_default`;
- `set_title` не входит в `mod_schema`; это view/UI;
- `finish` — локальный запрос, а не команда серверу;
- в мультиплеере сначала реплицируйте результат, потом вызывайте
  `finish` на каждом клиенте;
- `on_host_start` вызывается после миграции хоста; на первом хосте он
  не вызывается (там уже был `on_start`).

## 4.6. `MultiplayerMode`: callbacks

```lua
multiplayer_mode:on_start(function(ctx) end)
multiplayer_mode:on_tick(function(ctx, dt_ms) end)
multiplayer_mode:on_finish(function(ctx, reason) end)
multiplayer_mode:on_host_start(function(ctx) end)
```

| Callback | Когда | Аргументы |
| --- | --- | --- |
| `on_start` | режим стал активен | `ctx` |
| `on_tick` | каждый тик режима | `ctx, dt_ms` |
| `on_finish` | режим завершается | `ctx, reason` |
| `on_host_start` | локальный клиент стал хостом | `ctx` |

Правила:

- callbacks режима получают **контекст режима** (раздел 7.5);
- `on_start` вызывается один раз на клиенте;
- `on_tick` вызывается только на активном режиме;
- `on_finish` вызывается один раз; reason — строка;
- `on_host_start` не заменяет `on_start`: это уведомление о миграции;
- ошибка в `on_tick` завершает режим с reason `script_error`;
- ошибка в `on_start` выгружает мод;
- ошибка в `on_finish` / `on_host_start` логируется, но не меняет
  состояние.

### Порядок finish

1. режим помечается `finishing`;
2. вызывается `race:on_finish` (если есть драйвер);
3. вызывается `multiplayer_mode:on_finish`;
4. режим помечается `finished`;
5. `ctx.multiplayer_mode.finish` больше не действует.

Повторный `finish` идемпотентен: второй вызов возвращает `false` и не
меняет reason.

## 4.7. Встроенные драйверы

Драйвер — это host-реализация правил, которая владеет тиком режима.
Мод только настраивает его сеттерами.

### `checkpoint_race`

```lua
local race = multiplayer_mode:use_checkpoint_race()
race:set_pass_radius(48)
race:set_spawn_radius(400)
race:set_spawn_ring_slots(8)
race:set_progress_field("expected")
race:set_checkpoint_model("Teleport")
race:set_checkpoint_scale(2.5)
race:set_start_message("Grab the checkpoints")
```

| Метод | Диапазон | Обязателен |
| --- | --- | --- |
| `set_pass_radius(value)` | `1..10000` | нет, default `48` |
| `set_spawn_radius(value)` | `0..10000` | нет, default `400` |
| `set_spawn_ring_slots(value)` | `1..64` | нет, default `8` |
| `set_progress_field(name)` | свойство progress-объекта | да |
| `set_checkpoint_model(name)` | 1..64 байта | нет |
| `set_checkpoint_scale(value)` | `0.01..100.0` | нет |
| `set_start_message(text)` | 0..256 байт | нет |
| `on_checkpoint(fn)` | callback | нет |
| `on_finish(fn)` | callback | нет |

Требования:

- слоты `checkpoint` и `progress` объявлены в `mod_schema`;
- настройка `checkpoints_number` объявлена и имеет default;
- `set_progress_field` вызван;
- `multiplayer_mode:on_tick` не зарегистрирован: драйвер сам владеет тиком.

`on_checkpoint`:

```lua
race:on_checkpoint(function(ctx, checkpoint, index)
	ctx.multiplayer_mode.show_message("Checkpoint " .. index)
end)
```

`on_finish`:

```lua
race:on_finish(function(ctx, reason)
	-- reason: chain_complete, time_out, script_error
end)
```

### `timed_race`

```lua
local race = multiplayer_mode:use_timed_race()
race:set_pass_radius(48)
race:set_timer_field("remaining_ms")
race:set_checkpoint_model("Teleport")
race:set_checkpoint_scale(2.5)
race:set_start_message("Collect checkpoints before the timer runs out")
```

| Метод | Диапазон | Обязателен |
| --- | --- | --- |
| `set_pass_radius(value)` | `1..10000` | нет, default `48` |
| `set_timer_field(name)` | свойство timer-объекта | да |
| `set_checkpoint_model(name)` | 1..64 байта | нет |
| `set_checkpoint_scale(value)` | `0.01..100.0` | нет |
| `set_start_message(text)` | 0..256 байт | нет |
| `on_checkpoint(fn)` | callback | нет |
| `on_finish(fn)` | callback | нет |

Требования:

- слоты `checkpoint` и `timer` объявлены;
- настройка `time_limit_seconds` объявлена и имеет default;
- `set_timer_field` вызван;
- `multiplayer_mode:on_tick` не зарегистрирован.

### Конфликты

- два `use_*` на одном режиме — `behavior_driver_conflict`;
- `use_*` и `multiplayer_mode:on_tick` — `behavior_driver_conflict`;
- отсутствующий слот — `behavior_missing_slot`;
- отсутствующая настройка — `behavior_missing_setting`;
- отсутствующий обязательный сеттер — `behavior_missing_setter`.

Драйвер можно использовать с `multiplayer_mode:on_start`, `multiplayer_mode:on_finish` и
`multiplayer_mode:on_host_start`. Это удобно для сообщений, UI и логики результата.

## 4.8. Setting defaults

Каждое поле, объявленное в `settings`, ДОЛЖНО получить default:

```lua
multiplayer_mode:set_setting_default("hold_ms", 30000)
multiplayer_mode:set_setting_default("allow_draw", true)
multiplayer_mode:set_setting_default("banner", "Hold the center")
```

Правила:

- default проверяется по типу и диапазону;
- default не может быть `nil`;
- default задаётся один раз; повтор — `behavior_duplicate_setting_default`;
- host может переопределить default в game config;
- в контексте режима `ctx.settings` содержит уже разрешённые значения;
- `ctx.multiplayer_mode.setting(name)` возвращает одно значение.

Если default не задан, `mod:start` завершается ошибкой
`behavior_missing_setting_default`. Это лучше, чем неявный `0`: автор видит
все параметры режима.

## 4.9. Публичные функции мода

`mod` — обычная таблица. Публичные функции — обычные поля:

```lua
function mod.deploy(player)
	-- ...
end
```

Правила:

- публичные функции не являются частью `mod_schema` загрузчика;
- они доступны через `vangers.mods.<name>` для core-скриптов и через
  `ctx.mods.<name>` для declared dependencies;
- публичная функция должна сама проверять `ctx` и состояние мира;
- ошибки публичной функции возвращаются как `nil, error`, а не
  бросаются, если это ожидаемая ситуация.

## 4.10. `mod:on_stop(ctx)`

Необязательная функция выгрузки:

```lua
function mod:on_stop(ctx)
	ctx.log("turret stopped")
end
```

Правила:

- вызывается один раз, в обратном порядке загрузки;
- получает mod context;
- вызывается после остановки новых callbacks и таймеров;
- не должен создавать объекты, отправлять команды или завершать режим;
- ошибка логируется как warning и не меняет статус мода;
- не вызывается, если `mod:start` отсутствует или упал.

`on_stop` — место для очистки внешних ресурсов и финального лога, а не
для gameplay-логики.

## 4.11. Ошибки поведения

| Код | Причина |
| --- | --- |
| `behavior_unknown_object_type` | `register_object_type` на необъявленный тип объекта |
| `behavior_unknown_multiplayer_mode` | `register_multiplayer_mode` на необъявленный режим |
| `behavior_duplicate_registration` | повторная регистрация |
| `behavior_unregistered_multiplayer_mode` | режим объявлен, но не зарегистрирован |
| `behavior_outside_start` | регистрация вне `mod:start` |
| `behavior_duplicate_callback` | два callback на одно событие |
| `behavior_bad_setting_default` | default вне диапазона или неверного типа |
| `behavior_unknown_setting` | default для необъявленной настройки |
| `behavior_missing_setting_default` | у настройки нет default |
| `behavior_duplicate_setting_default` | два default на одну настройку |
| `behavior_driver_conflict` | два драйвера или драйвер + `on_tick` |
| `behavior_missing_slot` | драйверу не хватает слота |
| `behavior_missing_setting` | драйверу не хватает настройки |
| `behavior_missing_setter` | не вызван обязательный сеттер |
| `behavior_bad_setter` | значение сеттера вне диапазона |

Ошибки регистрации и настроек — это ошибки автора, поэтому они
бросаются как Lua error и приводят к выгрузке мода. Ошибки runtime
возвращаются как `false, error` и не выгружают мод.

## 4.12. Пример

```lua
function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")
	turret_type:set_model("BtrEng")
	turret_type:set_height(0)
	turret_type:set_scale(2.2)
	turret_type:set_label("Turret")

	turret_type:on_create(function(ctx, object)
		ctx.log("turret created: " .. object:id())
	end)

	turret_type:on_tick(function(ctx, object, dt_ms)
		local angle = object:get("angle")
		object:set("angle", (angle + 8) % 4096)
	end)

	local multiplayer_mode = mod:register_multiplayer_mode("example:control_point")
	multiplayer_mode:set_title("Control Point")
	multiplayer_mode:set_setting_default("hold_ms", 30000)

	multiplayer_mode:on_start(function(ctx)
		ctx.multiplayer_mode.show_message("Hold the center")
	end)

	multiplayer_mode:on_finish(function(ctx, reason)
		if reason == "held" then
			ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end
```
