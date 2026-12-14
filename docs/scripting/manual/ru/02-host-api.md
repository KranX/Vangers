# 02. Справочник host API

Каждый инициализированный `ScriptEngine` устанавливает глобальную таблицу
`vangers` до выполнения любого скриптового чанка.

## 1. Таблица `vangers`

| Поле | Тип | Значение |
| --- | --- | --- |
| `vangers.api.version` | always | integer API generation, currently `2` |
| `vangers.api.engine_version` | string | `"0.2.0"` |
| `vangers.log` | function | host-логгер |
| `vangers.diagnostics` | table | статистика VM, профайлер и консоль |
| `vangers.api.require` | function | детерминированный загрузчик модулей (ставит `ScriptHost`) |
| `vangers.events` | table | подписки на события |
| `vangers.timer` | table | тиковые таймеры |
| `vangers.rng` | table | детерминированные потоки случайных чисел |
| `vangers.save` | table | сохраняемое состояние скриптов |
| `vangers.fx` | table | транзиентные интенты эффектов |
| `vangers.audio` | table | транзиентные интенты звука/музыки |

Позже хосты добавляют:

- `vangers.content.data`, `vangers.content.types`, `vangers.content.packs`, `vangers.content.text`, `vangers.content.toml` — `GameData::RegisterLua`;
- `vangers.world` — `HeadlessWorld::RegisterLua` или `LiveScriptSession::RegisterLua`;
- `vangers.worlds`, `vangers.tabutask`, `vangers.net`, `vangers.input`, `vangers.multiplayer_mode` — `LiveScriptSession`;
- `vangers.mods` — `ScriptHost` после загрузки schema 2 модов.

Скрипты могут добавлять свои таблицы под `vangers` (например,
`vangers.mods.example`). Нельзя заменять host-поля вроде `vangers.events` или
`vangers.save`.

### 1.1 Приведение строк

API с именами используют строковые проверки Lua. Числа приводятся к строкам,
поэтому `vangers.events.on(5, fn)` ведёт себя как `on("5", fn)`. Не
полагайтесь на числовое приведение для имён и ключей сохранения; передавайте
настоящие строки.

## 2. `vangers.log`

```lua
vangers.log(value1, value2, ...)
```

- Принимает любое число аргументов.
- Приводит каждый аргумент по семантике `tostring`, включая `__tostring`.
- Соединяет аргументы одним табом и добавляет перевод строки.
- Пишет строку в stderr с префиксом `[lua] `.
- Ничего не возвращает.
- Ошибки `__tostring` пробрасываются вызывающему.

`print` недоступен. Логгер синхронный; не используйте его для спама на каждом
кадре.

## 3. `vangers.diagnostics`

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `stats()` | table | `memory_used`, `memory_peak`, `instructions`, `calls`, `errors`, `memory_limit`, `instruction_budget` |
| `eval(chunk)` | value | скомпилировать и выполнить чанк, вернуть первый результат |

`eval` работает в той же песочнице и под тем же хуком инструкций. Ошибки
компиляции и выполнения пробрасываются. Это примитив консоли разработчика, а
не геймплейный API.

Lua-хелперы из `core/diagnostics` описаны в главе 01.

## 4. `vangers.events`

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `on(name, callback[, id])` | ничего | подписаться с необязательным стабильным id |
| `clear([name])` | ничего | удалить одно событие или все |

Правила и payload — в главе 01. Именованные подписки сохраняются как
метаданные в `VTS1`; callback-и никогда не сериализуются.

Live-мост также шлёт `input.key` для переходов клавиш платформы. Событие
буферизуется и доставляется в начале следующего live-тика, перед `pre_tick`:

```lua
vangers.events.on("input.key", function(ev)
	if ev.down and not ev.is_repeat and ev.name == "X" then
		-- ev.scancode, ev.name, ev.down, ev.is_repeat
	end
end)
```

Кнопки геймпада, отображённые в клавиши, дают то же событие. Буфер хранит не
более 64 событий за тик; при переполнении старые события отбрасываются.

## 5. `vangers.timer`

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `after(delay, callback[, name])` | integer id | выполнить один раз через `delay` тиков |
| `every(delay, callback[, name])` | integer id | выполнять каждые `delay` тиков |
| `cancel(id)` | ничего | отменить таймер |

Правила — в главе 01. Именованные таймеры сохраняют расписание между
загрузками.

## 6. `vangers.rng`

Детерминированные независимые именованные потоки. Современная реализация —
32-битный xorshift, не криптографический генератор. Legacy-потоки повторяют
исходное обновление состояния 31-битного `RND()`.

### 6.1 Современные потоки

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `int(name, limit)` | integer `0 .. limit-1` | следующее значение потока |
| `float(name)` | number `[0, 1)` | значение, делённое на `2^32` |
| `seed(name, seed)` | ничего | задать 32-битное состояние |
| `get_state(name)` | integer `0 .. 2^32-1` | прочитать состояние |
| `set_state(name, value)` | ничего | записать состояние |
| `stream(name)` | table | связанный объект потока |

Правила:

- `name` — строка. Потоки с разными именами независимы.
- `limit` — положительное целое. Ноль или отрицательное значение вызывают
  ошибку.
- Поток создаётся при первом обращении и сеется FNV-1a хешем имени.
- `seed`/`set_state` принимают 32-битное значение. Ноль нормализуется в
  `0x9E3779B9`, чтобы генератор не попал в нулевое состояние.
- `int` использует взятие по модулю; есть небольшое смещение. Не используйте
  для криптографии или статистики.
- `ResetRandomStreams()` очищает все потоки; следующее обращение снова сеет по
  имени.

### 6.2 Совместимость с legacy `RND()`

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `legacy_int(name, limit)` | integer `0 .. limit-1`, или `0` при `limit == 0` | продвинуть и взять остаток legacy-потока |
| `legacy_float(name)` | number `[0, 1)` | состояние, делённое на `2^31` |
| `legacy_get_state(name)` | integer `0 .. 2^32-1` | прочитать сырое состояние |
| `legacy_set_state(name, value)` | ничего | записать сырое состояние |
| `legacy(name)` | table | связанный объект legacy-потока |

Правила:

- Legacy-алгоритм продвигает состояние даже для `RND(0)`, затем возвращает
  ноль. `legacy_int(name, 0)` сохраняет это поведение.
- Ноль — валидное поглощающее состояние. `legacy_set_state(name, 0)` не
  нормализуется, в отличие от современного `set_state`.
- Портированный домен сеется исходным `RNDVAL` через `legacy_set_state`. Не
  смешивайте современные и legacy-выборки на одном имени; это разные карты
  потоков.
- Legacy-поток создаётся при первом обращении и сеется 31-битным FNV-1a хешем
  имени. Называйте потоки по доменам (`shop.price`, `shop.stock`, `ai.start`),
  чтобы изменения порядка вызовов оставались локальными.

Соответствие порядка вызовов, используемое поставляемыми правилами:

| Домен | Legacy-порядок | Именованный поток | Lua |
| --- | --- | --- | --- |
| Слово цены магазина | `RND(3)`, `RND(2)` | `shop.price` | `vangers.rules.trade.price_word(rnd:int(3), rnd:int(2))` |
| Запас магазина | `RND(5)` | `shop.stock` | `vangers.rules.trade.stock_quantity(rnd:int(5))` |
| Смещение стартового меха | `RND(MAX_MECHOS_CONSTRACTOR)` | `start.mech` | `vangers.rules.legacy.start_mech_offset(rnd, count)` |
| Сброс ожидания пассажира | `RND(5)`, затем `RND(3)` только если ещё ждёт | `town.passengers` | `vangers.rules.legacy.passenger_reset(rnd, wait)` |
| Кукуруза fly-farmer | `RND(5) + 1` | `loot.corn` | `vangers.rules.legacy.fly_farmer_param(rnd)` |
| Смещение предмета в крипте | `RND(icount)` | `loot.crypt` | `vangers.rules.legacy.crypt_item_index(rnd, count)` |

### 6.3 Связанные объекты потоков

```lua
local stream = vangers.rng.stream("shop")
stream:seed(12345)
local a = stream:int(100)
local b = stream:float()
local state = stream:get_state()
stream:set_state(state)
```

Методы захватывают имя потока и должны вызываться через двоеточие. Две
таблицы из `vangers.rng.stream(name)` делят одно состояние потока.

| Метод | Эквивалент |
| --- | --- |
| `stream:int(limit)` | `vangers.rng.int(name, limit)` |
| `stream:float()` | `vangers.rng.float(name)` |
| `stream:seed(seed)` | `vangers.rng.seed(name, seed)` |
| `stream:get_state()` | `vangers.rng.get_state(name)` |
| `stream:set_state(value)` | `vangers.rng.set_state(name, value)` |

### 6.4 Правила детерминизма

- Используйте именованные потоки для разных систем (`shop`, `ai`, `worldgen`,
  `loot`).
- Не делите один поток между несвязанными системами, если порядок replay
  может измениться.
- Сейте явно, если replay или сохранение должны воспроизвести
  последовательность.
- Потоки RNG не входят в `VSS1`; live-сохранение хранит их в `VRS1`, а
  headless-наборы включают `VRS1`.
- Для кастомных хостов сохраняйте состояния потоков через `vangers.save`:

```lua
local state = vangers.rng.get_state("shop")
vangers.save.set("rng.shop", state)

local restored = vangers.save.get("rng.shop")
if restored then
	vangers.rng.set_state("shop", restored)
end
```

- `math.random` и `math.randomseed` удалены.

## 7. `vangers.save`

`vangers.save` — реестр ключ/значение на VM для небольших сохраняемых
геймплейных флагов. По умолчанию это единственное состояние Lua, которое
переживает сохранение/загрузку.

### 7.1 Функции

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `set(key, value)` | ничего | сохранить значение по строковому ключу |
| `get(key)` | value или `nil` | прочитать значение |
| `clear()` | ничего | удалить все значения |

Правила:

- `key` — строка. `value` может быть любым значением при `set`, но
  `SaveState()` запишет только сериализуемые значения.
- `set(key, nil)` удаляет ключ.
- Значения хранятся по ссылке. Изменение таблицы после `set` влияет на то, что
  запишет следующий `SaveState()`.
- `get` отсутствующего ключа возвращает `nil`.
- `clear` заменяет реестр новой пустой таблицей.

### 7.2 Поддерживаемые значения

| Значение Lua | Сериализуется |
| --- | --- |
| `nil` | да, как значение; установка ключа в nil удаляет его |
| boolean | да |
| integer | да, знаковый 64-бит |
| нецелое number | да, IEEE-754 double, бит-в-бит |
| string | да, до 16 МиБ |
| table | да, со строковыми или целыми ключами |

Ограничения:

- ключи таблиц — только строки или числа целого подтипа; другие типы
  отклоняются;
- ключи с плавающей точкой, включая `1.0`, отклоняются, даже если значение
  целое;
- глубина вложенности — до 32 уровней;
- таблица — до 100 000 записей;
- строки — до 16 МиБ;
- циклы отклоняются;
- функции, userdata, потоки и другие не-данные отклоняются;
- таблица, на которую ссылаются из двух мест, сериализуется дважды;
  идентичность таблиц не сохраняется;
- записи таблицы сортируются по байтам ключа, поэтому одинаковые данные дают
  одинаковые байты на всех платформах.

Проверка происходит во время `SaveState()`, а не при `set()`. Скрипт может
сохранить функцию и узнать о проблеме только при сохранении игры. Не храните
функции, userdata и живые игровые объекты.

### 7.3 Формат `VSS1`

```text
"VSS1"                 4-байтная сигнатура
uint32 version         little-endian, сейчас 1
<serialized value>     корень должен быть таблицей
```

Теги значений:

| Тег | Значение |
| --- | --- |
| `N` | nil |
| `B` | boolean, один байт |
| `I` | 64-битное знаковое целое, little-endian |
| `D` | IEEE-754 double, битовый шаблон little-endian |
| `S` | строка: uint32 длина + байты |
| `T` | таблица: пары ключ/значение, завершается `E` |

Ключи таблиц используют только `S` или `I`. Записи сортируются по
кодированным байтам ключа; формат детерминирован для одинаковых данных.

### 7.4 Runtime-состояние `VTS1`

`ScriptEngine::SaveRuntimeState` пишет именованные таймеры и подписки:

```text
"VTS1"                 4-байтная сигнатура
uint32 version         сейчас 1
uint64 base_tick       тик движка на момент сохранения
uint32 timer_count
  uint32 name_len, bytes
  uint8  repeating
  uint64 interval
  uint64 remaining     тиков от base_tick до следующего запуска
uint32 subscription_count
  uint32 event_len, bytes
  uint32 name_len, bytes
```

- `base_tick` восстанавливает базу тиков, чтобы сохранённый в тике `T` таймер
  не сработал слишком рано после загрузки.
- Именованные таймеры сортируются по имени. При загрузке совпавший
  зарегистрированный таймер принимает `base_tick + remaining`, `interval` и
  `repeating`. Если скрипт ещё не зарегистрировал таймер, запись ждёт и
  применяется при создании таймера с этим именем.
- Записи подписок — только метаданные; скрипты должны заново зарегистрировать
  ту же пару event/id. Несовпавшие записи игнорируются.
- Безымянные таймеры и подписки не пишутся.

### 7.5 Версионированные записи и миграции

`vangers.api.require("core/save_schema")` добавляет:

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `schema(name, version)` | текущая версия | зарегистрировать/повысить версию; понижение запрещено |
| `migrate(name, from_version, fn)` | следующая версия | зарегистрировать одношаговую миграцию |
| `set_versioned(key, version, value)` | version | сохранить `{ version, data }` |
| `version(key)` | version или `nil` | сохранённая версия (сырые значения считаются 1) |
| `get_versioned(key, target, fallback)` | data, version | применить миграции до `target` |

Рекомендуемый шаблон:

```lua
vangers.save.schema("quest", 2)
vangers.save.migrate("quest", 1, function(old)
	return { step = old.step or 1, visited = old.visited or {} }
end)

local quest = vangers.save.get_versioned("quest", 2, { step = 1 })
vangers.save.set_versioned("quest", 2, quest)
```

Миграции выполняются при чтении, по одной версии за callback. Отсутствующие
шаги или сохранение новее целевой версии вызывают ошибку. Хост не применяет
миграции автоматически; инициализация игры решает, когда читать
версионированные ключи. Значения — обычные вложенные таблицы, поэтому формат
`VSS1` менять не нужно.

Храните мало данных: флаги, счётчики, шаги квестов, короткие списки. Не
храните копии `vangers.content.data`, большие кэши, снапшоты каждого кадра и ссылки на
живых актёров.

### 7.6 Порядок загрузки

Хост должен загружать состояние после инициализации VM и до геймплейных
чанков, чтобы скрипты могли прочитать восстановленные значения при
инициализации:

```cpp
engine.Initialize();
engine.LoadState(saved_script_state);
data.RegisterLua(engine);
world.RegisterLua(engine);
host.Load("live/init.lua");
```

Live-мост вместо этого создаёт свежую сессию после загрузки сохранения и
применяет сохранённый реестр до следующего тика; модули заново регистрируют
свои callback-и.

## 8. `vangers.fx`

Транзиентные интенты эффектов. Хост вычитывает очередь после Lua-фазы и
очищает её; запросы не попадают в сохранения и replay-хеши.

```lua
local id, err = vangers.fx.request("effect", "explosion", {
	effect_id = 3,
	power = 65536,
	placement = "center",
	x = 100,
	y = 200,
})
local pending = vangers.fx.pending()
vangers.fx.clear()
```

- `kind` — `effect`, `deform` или `crater`; `name` — 1..64 байта.
- `x`/`y` — целые в `[-1000000, 1000000]`; `power` — `0..2^31-1`;
  `effect_id` — `0..255`; `placement` — пусто, `none`, `center`, `up` или
  `down`.
- В очередь помещается не более 64 запросов. Неверный ввод возвращает
  `nil, error`; очередь не меняется.
- `pending()` возвращает свежие копии.
- Live-мост применяет не более 16 эффектов за тик; остальные считаются
  отброшенными.
- Запросы `effect` отображаются в `EffD.CreateExplosion`; запросы
  deform/crater сейчас отбрасываются live-приёмником.

## 9. `vangers.audio`

Транзиентные аудио-интенты с legacy-параметром затухания по расстоянию.

```lua
local id, err = vangers.audio.request("explosion_cruster", 128)
local music_id, music_err = vangers.audio.play_music("ST_INTRO")
local pending = vangers.audio.pending()
vangers.audio.clear()
```

- `request(name, distance)` ставит интент эффекта; `name` — 1..64 байта,
  `distance` — необязательное целое `[0, 1000000]` (по умолчанию 0).
- `play_music(name)` ставит интент музыки. Live-приёмник разрешает имя через
  закрытый каталог музыки: legacy-имена `ST_*`, числовые id треков,
  канонические `base:music/...` и треки модов вроде `example:theme`.
- В очередь помещается не более 32 запросов. Неверный ввод возвращает
  `nil, error`.
- `pending()` возвращает свежие копии и включает `kind` (`effect` или
  `music`).
- Live-мост применяет не более 8 аудио-запросов за тик; остальные считаются
  отброшенными.
- Поддерживаемые имена эффектов отображаются в `StartEFFECT`:
  `explosion_cruster`, `explosion`, `collision`, `shot`, `pick`, `drop`,
  `crash`, `thunder`, `checkpoint`. Неизвестные имена отбрасываются и
  сообщаются.
- `[[sounds]]` паков разрешаются по имени и проигрываются из `.wav`.
  `[[music]]` паков разрешаются через `play_music`.

## 10. `vangers.api.require`

```lua
local pkg = vangers.api.require("rules.trade")
```

Полная семантика загрузчика — в главе 01. Модуль может вернуть любое
значение; `require` вернёт его. Модуль без возврата даёт `true`.

## 11. `vangers.commands` (пакетная очередь)

`scripts/core/commands.lua` добавляет общую проверяемую очередь поверх любой
таблицы команд хоста. Она не применяет команды сама: `flush()` передаёт
каждую команду бэкенду, а окончательные проверки состояния выполняет хост.

```lua
vangers.api.require("core/commands")

local queue = vangers.commands.new(vangers.world.command)
assert(queue:add_item(actor_id, "RUBBOX", 1))
assert(queue:move(actor_id, 1024, 1024))

local results = queue:flush()
for _, result in ipairs(results) do
	if not result.applied then
		vangers.log("rejected", result.type, result.error)
	end
end
```

### 11.1 API очереди

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `vangers.commands.new(backend[, options])` | queue | `backend` — таблица команд или `nil`; `options.limit` по умолчанию 64 |
| `queue:push(type, ...)` | `true` или `false, error` | проверить и добавить команду |
| `queue:add_item(...)` и т.п. | `true` или `false, error` | сгенерированные методы для каждого типа |
| `queue:size()` / `#queue` | integer | число ожидающих команд |
| `queue:flush()` | array или `nil, error` | отправить все команды по порядку |
| `queue:results()` | array | результаты последнего успешного `flush()` |
| `queue:clear_results()` | `true` | удалить последний набор результатов |
| `queue:clear()` | `true` | удалить ожидающие команды |
| `queue:set_backend(backend)` | `true` | заменить или очистить бэкенд |
| `vangers.commands.validate(type, ...)` | table или `nil, error` | выполнить дешёвые проверки без постановки |
| `vangers.commands.names()` | array | сортированные имена поддерживаемых типов |

### 11.2 Поддерживаемые типы

| Тип | Аргументы |
| --- | --- |
| `add_item`, `remove_item`, `buy`, `sell`, `restock_item`, `assort_item` | `actor_id, item, count` |
| `buy_mech`, `sell_mech` | `actor_id, mech` |
| `restock_mech` | `actor_id, mech, count` |
| `set_stage` | `actor_id, stage` |
| `set_energy`, `set_oxygen` | `actor_id, value` |
| `move` | `actor_id, x, y` |
| `enter_town`, `travel`, `universe_enter_town`, `universe_travel` | `actor_id, target` |

### 11.3 Проверки и результаты

- `actor_id` — положительное целое; `x`/`y` — целые в `-1000000..1000000`.
- Имена предметов, мехов и целей — 1..64 байта без NUL.
- Количество предметов — целое `1..100`; стадия — `0..15`; энергия/кислород —
  целые `0..1000000`.
- Целочисленные аргументы строгие: Lua-числа вроде `1.0` отклоняются.
- Полная очередь отклоняет следующую команду; лимит действует на объект
  очереди.
- `flush()` сохраняет порядок и очищает список. Каждый результат содержит
  проверенные поля плюс `type`, `applied` и `error`.
- Бэкенд, вернувший `false, message`, `nil`, таблицу
  `{ applied = bool, error = text }` или ошибку, превращается в результат;
  ошибка бэкенда не останавливает следующие команды.
- Без бэкенда `flush()` возвращает `nil, error` и сохраняет команды.
- Бэкенд должен иметь функции с каноническими именами типов. Live-скрипты
  могут передать `vangers.world.command` напрямую.

Очередь делает только дешёвые проверки формы/диапазонов. Live-мост
дополнительно проверяет существование актёра и состояние игры при отправке, а
приёмник команд проверяет слоты, запас, сетевой режим и другие правила при
применении. Такие отказы появляются в `vangers.world.command.results()`, а не в
результате `flush`.

## 12. `vangers.domains`

`vangers.api.require("core/domains")` устанавливает реестр доменов с весами,
используемый тестами покрытия миграции.

| Функция | Описание |
| --- | --- |
| `domains.new()` | создать `{ entries = {} }` |
| `domains.register(registry, name, module, weight)` | добавить запись; вес — положительное целое |
| `domains.coverage(registry)` | вызвать `vangers.api.require` для каждого модуля; вернуть `total`, `covered`, `percent`, `missing` |

`vangers.domains.default` покрывает 24 модуля правил, вселенной, диалогов и AI.

## 13. `vangers.net` (высокоуровневые интенты)

`vangers.api.require("net/actions")` устанавливает `vangers.net`. Он проверяет
высокоуровневые сетевые действия, но не открывает сокеты и не реализует
протокол.

```lua
local net = vangers.net
local queue = net.new()
assert(queue:chat("hello"))
assert(queue:respawn(0))
assert(queue:request_sync())
assert(queue:team(1))
local pending = queue:pending()
queue:clear()
```

Действия:

| Действие | Аргументы | Проверка |
| --- | --- | --- |
| `chat` | текст | 1..128 байт |
| `respawn` | checkpoint | целое `0..64` |
| `request_sync` | нет | всегда валидно |
| `team` | team | целое `0..32` |

Очередь вмещает 16 записей. Функциональные формы:
`net.request(queue, action, ...)`, `net.pending(queue)`, `net.clear(queue)`.
Транспорт, кадрирование и серверная авторитетность остаются в C++.

`vangers.api.require("net/validate")` добавляет `vangers.net.validate` с
хелперами `command`, `event` и `batch`, переиспользующими `core/commands` и
`core/events`; тот же модуль может работать в серверном валидаторе.

## 14. `vangers.input` (локальные интенты ввода)

`vangers.api.require("player/input")` устанавливает `vangers.input`.

```lua
local player = vangers.input
local queue = player.new_input()
assert(queue:move(100, 200))
assert(queue:turn(45))
assert(queue:fire(0))
assert(queue:use())
assert(queue:interact())
assert(queue:jump())
assert(queue:brake())
assert(queue:target(actor_id))
```

Интенты: `move(x, y)`, `turn(angle -360..360)`, `fire(slot 0..15)`, `use`,
`interact`, `jump`, `brake`, `target(actor_id)`. Очередь вмещает 16 записей.
Функциональные формы: `player.request`, `player.pending`, `player.clear`.
Бэкенд ввода и физика юнита остаются в C++.

## 15. `vangers.session`

`vangers.api.require("session/state")` устанавливает `vangers.session`.

Состояния: `boot`, `main_menu`, `new_game`, `load_menu`, `game`, `escave`,
`death`, `results`, `quit`.

Действия: `boot_done`, `new_game`, `continue_game`, `open_load`, `load`,
`cancel`, `start`, `enter_escave`, `leave_escave`, `die`, `finish`,
`return_to_menu`, `quit`.

| Функция | Описание |
| --- | --- |
| `session.plan(state, action, flags)` | `{ next, action, valid }` или `nil, error` |
| `session.apply(current, action, flags)` | копия состояния или `nil, error` |
| `session.run(initial, events)` | проиграть последовательность; вернуть финальное состояние/историю или ошибку |

`continue_game` и `load` требуют `flags.has_save == true`.

## 16. `vangers.ui` (headless-состояние экранов)

`vangers.api.require("ui/state")` устанавливает `vangers.ui`.

| Функция | Описание |
| --- | --- |
| `ui.new(screen)` | создать стек экранов |
| `ui.can_transition(from, to)` | проверить явную таблицу переходов |
| `ui.push/pop/replace/current` | обновить или прочитать копию стека |
| `ui.apply(state, action, payload)` | проверить именованные действия: `open`, `back`, `close`, `replace`, `focus`, `select`, `scroll`, `confirm`, `cancel` |

Неверные экраны, переходы, имена действий и типы payload возвращают
`nil, error`. C++-рендер layout-ов и ввод остаются авторитетными; см. главу 06.

## 17. Правила расширения

- Используйте пространства имён: `vangers.mods.example`.
- Используйте пространства имён для сохраняемых ключей:
  `mod.example.enabled`.
- Не заменяйте host-модули и не пишите в `vangers.content.data`.
- Считайте все записи `vangers.content.data` неизменяемыми копиями.
- Проверяйте `vangers.api.version` перед использованием новых хелперов.
- Держите callback-и маленькими и детерминированными.
- Никогда не считайте команду применённой, пока не увидели результат или
  следующий снапшот.
