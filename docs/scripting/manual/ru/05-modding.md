# 05. Моддинг: паки, behavior и scripted-типы

Эта глава — полное руководство по упаковке мода и добавлению контента. Она
описывает текущую реализованную поверхность, включая стартовые TOML-паки,
Lua-модули поведения и C++ scripted-драйверы.

## 1. Что может добавить мод

Мод — каталог `<script-root>/mods/<name>/`. Он может:

- добавлять Lua-модули правил под `vangers.rules.*` или своё пространство имён;
- подписываться на события и регистрировать таймеры;
- сохранять небольшие значения через `vangers.save`;
- добавлять data-only предметы и мехи через TOML `[[items]]`/`[[mechs]]`;
- добавлять миры, города, проходы, табутаски, сообщения, музыку и звуки;
- добавлять новые scripted-типы объектов/эффектов/сенсоров/движков/пуль/
  устройств с Lua-поведением;
- добавлять товары и цены магазина для data-only предметов;
- добавлять текст/layout-ы UI для портированных экранов;
- добавлять headless-сценарии/тесты.

Он не может писать файлы, запускать процессы, читать настенные часы,
обращаться к сырым C++-указателям или рисовать/играть напрямую. Рендер, ввод,
воспроизведение звука, IO ресурсов и сетевой транспорт остаются в C++.

## 2. Структура каталога

```text
scripts/mods/example/
  mod.toml          # манифест
  init.lua          # entry point (поле `entry`)
  rules/*.lua       # чистые хелперы решений
  data/*.lua        # read-only таблицы контента
  content/*.toml    # стартовые паки типов
  behaviors/*.lua   # модули поведения, возвращающие таблицу
  tests/*.lua       # опциональные сценарии
```

Имя каталога должно совпадать с `name` в `mod.toml`.

## 3. `mod.toml`

```toml
name = "example"                 # должно совпадать с каталогом
entry = "mods/example/init.lua" # путь относительно trusted script root
api = 1                          # необязательно, по умолчанию 1
enabled = true                   # необязательно, по умолчанию true
trusted = true                   # необязательно, по умолчанию false
depends = ["shared"]             # необязательный детерминированный порядок
capabilities = ["content", "object.spawn", "effect.spawn"]
content = ["content/types.toml"] # необязательные стартовые паки
```

### 3.1 Поля

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | должно совпадать с именем каталога |
| `entry` | string | да для Lua-модов | путь модуля относительно script root |
| `api` | integer | нет | минимальная версия host API; по умолчанию 1 |
| `enabled` | boolean | нет | `false` пропускает мод; по умолчанию true |
| `trusted` | boolean | нет | флаг доверия; проверяется только если хост требует trusted |
| `depends` | array of strings | нет | имена модов, которые должны загрузиться раньше |
| `capabilities` | array of strings | нет | заявленные возможности |
| `content` | array of strings | нет | TOML-файлы контента относительно каталога мода |

Важно: Lua-загрузчик модов требует `entry`. Content-only паку всё равно нужен
минимальный `entry`, иначе `ScriptHost::LoadMods` отклонит каталог модов до
запуска content-загрузчика. Сам content-загрузчик требует только `name`,
`content`, `capabilities` и необязательные `depends`/`enabled`/`api`.

### 3.2 Capabilities

Известные и поддерживаемые:

| Capability | Значение |
| --- | --- |
| `content` | может загружать TOML content-паки |
| `rules` | может добавлять геймплейные модули правил |
| `events` | может подписываться на события |
| `timers` | может регистрировать таймеры |
| `audio` | может запрашивать звук |
| `object.spawn` | может спавнить объекты/scripted-типы модов |
| `effect.spawn` | может спавнить эффекты модов |

`content` обязателен, если `content` непустой. `object.spawn`/`effect.spawn`
проверяются, когда live-команда спавнит тип, у которого `source_mod` не
`base`. `rules`/`events`/`timers`/`audio` — декларативная политика; песочница
и так разрешает соответствующие API.

Неизвестные capabilities делают content-пак невалидным. Неподдерживаемые
capabilities текущий хост тоже отклоняет.

### 3.3 Trust

`trusted` — флаг политики манифеста, а не криптографическая подпись. Он
проверяется только когда хост вызывает
`ScriptHost::SetRequireTrustedMods(true)`. Live-игра по умолчанию не требует
trusted-моды. Подпись — отдельное усиление безопасности.

### 3.4 Порядок загрузки

`ScriptHost::LoadMods`:

1. сканирует каталоги `<root>/mods/*`, сортируя по имени;
2. разбирает все `mod.toml` до выполнения чего-либо;
3. проверяет имена, entry, версии API, enabled и зависимости;
4. загружает включённые моды в детерминированном порядке зависимостей через
   `vangers.require`;
5. кэширует упавший модуль и продолжает с несвязанными модами.

`GameData::LoadContentPacks` независимо сканирует те же каталоги, проверяет
манифесты контента и загружает паки в порядке зависимостей. Пак с
отсутствующей/выключенной/упавшей зависимостью пропускается с предупреждением;
несвязанные паки продолжают загружаться. Упавший пак не оставляет частичных
типов.

## 4. Content-паки: полный справочник TOML

Файлы контента — полный TOML, разбираемый C++ `toml++`. Секции — массивы
таблиц. В корне может быть `api_version`.

```toml
api_version = 1

[[objects]]
# ...
```

Каждая запись требует непустой `name`. `version` необязателен, по умолчанию 1
и должен быть `1..0xffffffff`. `legacy_id` для типов модов запрещён.

Имя может быть коротким (`example:beacon`) или каноническим
(`example:object/beacon`). Категория берётся из секции. Если в имени есть `:`,
но нет `/`, загрузчик разворачивает его в `<namespace>:<category>/<leaf>`.

### 4.1 `[[objects]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | `1..0xffffffff`, по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля 1..96 байт |
| `model` | string | нет | безопасное имя модели `game.lst` 1..64 байта |

Отрисовываемому объекту нужен `model`. Без `model` остаётся headless-запись
store. Для спавна в любом случае нужен behavior-модуль.

#### Схема сетевого состояния

Тип объекта может объявить схему состояния, которое реплицируется через
`VANGERS-ENTITIES/3`:

```toml
[[objects.state]]
name = "index"
type = "int"
min = 0
max = 63
required = true

[[objects.state]]
name = "label"
type = "text"
max_length = 32
opaque = true
```

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя поля 1..96 байт |
| `type` | string | нет | `int`, `bool`, `text`; по умолчанию `int` |
| `min` | integer | нет | нижняя граница `int`, включая значение |
| `max` | integer | нет | верхняя граница `int`, включая значение |
| `max_length` | integer | нет | `1..256` для `text`, по умолчанию 256 |
| `required` | boolean | нет | поле обязательно в create и update |
| `opaque` | boolean | нет | тип проверяется, значение сервером не ограничивается |

Сервер проверяет состояние по этой схеме до записи и ретрансляции: отсутствие
обязательного поля, неверный тип, выход за диапазон, слишком длинный текст и
необъявленное поле отклоняются. Пустая схема сохраняет прежние общие лимиты.
Схема входит в `content_hash` типа, поэтому клиенты должны загрузить
одинаковый контент.

Схема описывает только форму состояния. Репликация, authority, видимость и
смена хоста описаны в [главе 10](10-multiplayer.md) и
[справочнике по сетевым модам](../../network-mods.md).

### 4.2 `[[effects]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля |
| `effect_id` | integer | нет | существующий `EFF_*` id `0..255` |

`effect_id` связывает тип с существующим эффектом частиц. `spawn_effect`
требует behavior-модуль; тип только с `effect_id` можно использовать через
`vangers.fx.request("effect", name, { effect_id = ... })`.

### 4.3 `[[bullets]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля |
| `template` | string | нет | имя существующей базовой пули |

`template` выбирает реальное legacy-семейство снарядов (например, `rocket`).
Неизвестная базовая пуля отклоняет пак. `spawn_scripted("bullet", ...)`
создаёт снаряд, нацеленный на активного игрока.

### 4.4 `[[sensors]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля |
| `radius` | integer | нет | `1..512`, по умолчанию 32 |
| `height` | integer | нет | `1..2048`, по умолчанию 128 |

Сенсор создаёт legacy-объём касания. Вход/выход вызывает хук `touch` с
контекстом другого объекта.

### 4.5 `[[engines]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля |
| `model` | string | нет | имя mobile-location `.vot` (data.vot), 1..64 |
| `radius` | integer | нет | `1..512`, по умолчанию 32 |
| `height` | integer | нет | `1..2048`, по умолчанию 128 |
| `mode` | string | нет | `door`, `cyclic` или `elevator`; по умолчанию `door` |
| `town` | string | для elevator | существующее имя эскейва/спота, 1..96 |
| `open_time` | integer | нет | секунды `0..60`, по умолчанию 1 |
| `close_time` | integer | нет | секунды `0..60`, по умолчанию 1 |
| `active_phase` | integer | нет | `0..3`, по умолчанию 0 |
| `deactive_phase` | integer | нет | `0..3`, по умолчанию 0 |
| `sound` | integer | нет | `0..7`, по умолчанию 0 |
| `lock` | integer | нет | `0..3`, по умолчанию 0 |

Без `model` движок — обычный объём касания: срабатывает `touch`, но нет
анимации модели и state machine двери. С `model` создаётся полноценный
`ScriptedEngine: LocationEngine`, анимируемый между `active_phase` и
`deactive_phase`.

`mode = "elevator"` требует `town` и привязывается к существующему
`EnterCenter` города в текущем мире. Создаётся триггерный сенсор `ESCAVE` или
`SPOT`, используется legacy-путь `ExternalSensor`/`ExternalMode`.
`close_time` — задержка телепорта/повторного включения. Город должен быть в
текущем мире и иметь загруженный enter center; иначе спавн падает.

### 4.6 `[[devices]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `version` | integer | нет | по умолчанию 1 |
| `behavior` | string | нет | безопасное имя модуля |
| `template` | string | нет | имя существующего базового устройства |
| `model` | string | нет | необязательная модель `game.lst` для прокси в мире |
| `item` | string | нет | имя data-only `[[items]]` |
| `energy` | integer | нет | `0..1000` за активный тик, по умолчанию 0 |
| `cooldown` | integer | нет | секунды `0..60`, по умолчанию 0 |
| `ammo` | integer | нет | `0..1 000 000` активных тиков, по умолчанию 0 |

`template` выбирает базовый объект устройства (`device.lst`). Без `template`
тип headless. `model` необязательно переопределяет прокси в мире моделью
`game.lst`, при этом базовый шаблон по-прежнему задаёт класс предмета, размер и
правила. `item` связывает устройство с data-only прототипом предмета, чтобы
сохранение инвентаря сохраняло scripted-идентичность. Без `item` устройство
физическое, но может потерять идентичность после перезагрузки инвентаря.

`energy` тратится за активный тик (`energy << 16` legacy-единиц). `cooldown` —
минимальная задержка между хуками `device_quant`. `ammo` — число активных
тиков до `device_empty`. C++ проверяет все три до вызова хука.

### 4.7 `[[items]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя предмета, 1..64 байта |
| `type` | integer | да | script/data ключ `0..1 000 000` |
| `status` | integer | да для live | `1..8` (см. ниже) |
| `size` | integer | нет | `0..3`, по умолчанию 0 |
| `count` | integer | нет | `0..1 000 000`, по умолчанию 0 |
| `steeler_full` | integer | нет | `0..1 000 000`; 0 = выделить свободный |
| `steeler_empty` | integer | нет | `0..1 000 000`; 0 = выделить свободный |
| `param1` | integer | нет | `-1 000 000..1 000 000` |
| `param2` | integer | нет | `-1 000 000..1 000 000` |
| `shop` | string | нет | `"all"`, имя города или отсутствует |
| `price` | integer | нет | цена покупки в кредитах, `0..1 000 000` |
| `sell_price` | integer | нет | цена продажи в кредитах, `0..1 000 000` |

Статусы предмета:

| Значение | Значение |
| --- | --- |
| 1 | артефакт |
| 2 | оружие |
| 3 | устройство |
| 4 | боеприпасы |
| 5 | товар |
| 6 | вещь |
| 7 | сокровище |
| 8 | часть меха |

`type` — стабильный script/data ключ; `status` — live-класс `uvs`. TOML-
предмет без `status` отклоняется C++ загрузчиком. Lua
`vangers.data.define_item` без `status` остаётся headless-only.

`steeler_full`/`steeler_empty` переиспользуют существующие типы иконок ActInt.
Ноль означает, что live-адаптер выделит свободное steler-значение, чтобы не
было алиасинга с базовой иконкой.

`shop = "all"` вставляет предмет во все магазины; имя города — в магазин этого
города; отсутствие — предмет не продаётся. `price`/`sell_price` пишутся в
legacy-массивы `Price`/`ItemHere`, а предмет попадает в legacy-список `Pitem`,
поэтому существующий UI магазина его отображает.

GOODS-записи в live-магазине живут только в сессии и перегенерируются при
закрытии. Остальные статусы сохраняются в `Pitem` магазина.

### 4.8 `[[mechs]]`

| Поле | Тип | Обязательно | Диапазон/значение |
| --- | --- | --- | --- |
| `name` | string | да | имя меха, 1..64 |
| `model` | string | да | существующая модель `game.lst`, 1..64 |
| `type` | integer | да | `0..5` (legacy car type) |
| `category` | integer | нет | `0` основной, `1` raffa, `2` конструктор; по умолчанию 0 |
| `price` | integer | нет | `0..1 000 000` |
| `sell_price` | integer | нет | `0..1 000 000` |
| `box` | array of 4 integers | нет | каждое `0..1 000 000` |
| `max_speed` | integer | нет | `-1 000 000..1 000 000` |
| `max_armor` | integer | нет | `-1 000 000..1 000 000` |
| `max_energy` | integer | нет | `-1 000 000..1 000 000` |
| `delta_energy` | integer | нет | `-1 000 000..1 000 000` |
| `drop_energy` | integer | нет | `-1 000 000..1 000 000` |
| `drop_time` | integer | нет | `-1 000 000..1 000 000` |
| `max_fire` | integer | нет | `-1 000 000..1 000 000` |
| `max_water` | integer | нет | `-1 000 000..1 000 000` |
| `max_oxigen` | integer | нет | `-1 000 000..1 000 000` |
| `max_fly` | integer | нет | `-1 000 000..1 000 000` |
| `max_damage` | integer | нет | `-1 000 000..1 000 000` |
| `max_teleport` | integer | нет | `-1 000 000..1 000 000` |

Основные/raffa-мехи вставляются на границе группы до распределения магазинов;
конструкторы добавляются в группу конструкторов. Базовые индексы ниже точки
вставки не меняются. `model` переиспользуется legacy-рендером; это не новый
3D-ассет.

### 4.9 `[[worlds]]`

Две формы: замена существующего мира или добавление нового.

**Замена:**

```toml
[[worlds]]
name = "example:bigger"
replace = "Necross"
x_power = 11
y_power = 14
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `replace` | string | да | имя существующего мира |
| `x_power` | integer | да | `1..16` |
| `y_power` | integer | да | `1..16` |

Замена патчит существующий слот `worlds.prm`. Замена, из-за которой
существующий город выйдет за новые границы, отклоняется.

**Добавление:**

```toml
[[worlds]]
name = "example:newworld"
add = true
template = "Necross"
x_power = 9
y_power = 12
light = [205, 256, 160]
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа; пространство имён мода |
| `add` | boolean | да | `true` |
| `template` | string | нет | существующий мир для копирования размера/света |
| `x_power` | integer | без template | `1..16` |
| `y_power` | integer | без template | `1..16` |
| `light` | array of 3 integers | нет | каждое `0..256` |

Новые миры добавляются до связывания городов/проходов. Они копируют
цвет/таблицы света шаблона и начинают с пустых данных крипта/локаций.
Extra-world сохранения используют широкие массивы версии 15. `add` и
`replace` взаимоисключающие.

### 4.10 `[[towns]]`

**Замена позиции:**

```toml
[[towns]]
name = "example:capital"
replace = "Podish"
x = 1500
y = 15879
```

**Добавление клонированием шаблона:**

```toml
[[towns]]
name = "example:newtown"
template = "Podish"
x = 500
y = 600
world = "Necross" # необязательное переопределение
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя типа |
| `replace` | string | одно из | имя существующего города |
| `template` | string | одно из | существующий город для клонирования |
| `world` | string | нет | существующий мир; по умолчанию мир шаблона |
| `x` | integer | да | `0..1 000 000` |
| `y` | integer | да | `0..1 000 000` |

`replace` только перемещает существующий эскейв/спот; мир, вид и торговые
списки остаются базовыми. `template` добавляет новый эскейв/спот, клонируя
магазин, торговлю и списки предметов шаблона; эскейвы клонируют банч шаблона.
У новых городов пока нет собственных офферов задач. Сохранение, уже
содержащее паковый город, не дублирует его при загрузке.

`replace` и `template` взаимоисключающие. Позиции должны быть внутри границ
мира.

### 4.11 `[[passages]]`

```toml
[[passages]]
name = "example:shortcut"
from = "Necross"
to = "Glorx"
x = 1024
y = 1024
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя прохода |
| `from` | string | да | исходный мир |
| `to` | string | да | целевой мир |
| `x` | integer | да | `0..1 000 000`, внутри мира `from` |
| `y` | integer | да | `0..1 000 000`, внутри мира `from` |

Проходы направленные. `replace` запрещён. Маршрут не должен уже существовать,
имя должно быть уникальным. Загрузчик проверяет позицию источника по размеру
мира `from`.

### 4.12 `[[tabutasks]]`

```toml
[[tabutasks]]
name = "example:visit"
town = "Podish"
target = "escave"
target_town = "Podish"
work = "go_out"
cash = 300
luck = 5
cycle = 60
priority = 1

[[tabutasks]]
name = "example:scan"
town = "Podish"
target = "item"
work = "example:scan" # -> example:tabutask_work/scan
cash = 50
items = ["TEST_GUN"]
counts = [1]
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя оффера |
| `town` | string | да | существующий город с базовой группой задач |
| `target` | string | да | имя цели |
| `target_town` | string | для `escave`/`spot` | существующий город |
| `work` | string | да | базовое имя работы или `mod:tabutask_work/<name>` |
| `world` | string | нет | существующий мир; по умолчанию мир города |
| `race_mech` | string | нет | существующий мех |
| `cash` | integer | нет | `0..1 000 000` |
| `luck` | integer | нет | `-1000..1000` |
| `cycle` | integer | нет | `0..1 000 000` |
| `priority` | integer | нет | `0..100` |
| `param` | integer | нет | `-1..1 000 000` |
| `race_start` | integer | нет | `0..1 000 000` |
| `items` | array of strings | нет | до 16 существующих имён предметов |
| `counts` | array of integers | нет | до 16, `0..1 000 000` |
| `flags` | array of integers | нет | до 16, `0..0x7fffffff` |

Имена целей: `escave`, `spot`, `passage`, `dolly`, `vanger`, `item`,
`fly_farmer`, `beeb`, `grib`, `raffa`, `hive`, `crypt`, `vangers`, `race`,
`whirlpool`, `swamp`, `shield`, `none`.

Базовые имена работ: `kill`, `defense`, `go_out`, `deliver`, `deliver_one`,
`go_without_damage`, `go_without_grib`, `go_fly`, `change_cycle`, `shot_any`,
`end_race_raffa`, `end_race`, `end_race_weapon`, `kill_beeb`,
`kill_gold_beeb`, `deliver_or`, `deliver_bad_cirt`, `ark_noy`,
`end_cycle_in_water`, `none`.

Для цели `vangers` используйте `flags`/`counts` вместо `items`/`counts`. Для
остальных целей `items`/`counts` должны совпадать по длине. Офферы вставляются
после соответствующей базовой группы `tabutask.prm` до построения `TabuTable`,
поэтому базовые id задач не двигаются. Офферы для городов без базовой группы
пропускаются с предупреждением. Предметы задач должны существовать на момент
загрузки пака.

### 4.13 `[[music]]`

```toml
[[music]]
name = "example:theme"
file = "resource/music/example.ogg"
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя музыки |
| `file` | string | нет | относительный путь `.ogg` |

Путь должен быть относительным, без `..`, обратного слэша и префикса диска, и
заканчиваться `.ogg`. Live-приёмник разрешает имя через закрытый каталог и
проигрывает файл. `vangers.audio.play_music("example:theme")`.

### 4.14 `[[sounds]]`

```toml
[[sounds]]
name = "example:beep"
file = "resource/sound/example.wav"
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя звука (короткий ключ) |
| `file` | string | да | относительный путь `.wav` |

Путь должен быть относительным и заканчиваться `.wav`.
`vangers.audio.request(name)` разрешает его через каталог и проигрывает на
live effect sink. Legacy-имена эффектов сохраняют встроенное воспроизведение.

### 4.15 `[[messages]]`

```toml
[[messages]]
name = "example:warning"
type = 7
lines = [
  { time = 60, color = 175, en = "Example warning", ru = "Пример" },
]
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `name` | string | да | имя сообщения (короткий ключ) |
| `type` | integer | да | `0..1000` |
| `lines` | array of 1..8 tables | да | строки сообщения |
| `lines[].time` | integer | да | `0..100000` |
| `lines[].color` | integer | да | `0..255` |
| `lines[].en` | string | да | 1..512 байт |
| `lines[].ru` | string | нет | 1..512 байт |

Сообщения лениво добавляются в `ui/panels/world_messages` после закрытия
реестра, поэтому паковые сообщения используют тот же путь
type/time/color/en/ru, что и legacy-каталог `game.lst`.

### 4.16 `[[bunches]]`

Загрузчик принимает секцию `bunches` как категорию типов, но отдельного
парсера данных банча пока нет. Запись `[[bunches]]` регистрирует только
метаданные; для клонирования банча используйте `[[towns]] template`. Не
ожидайте собственных таблиц циклов из `[[bunches]]`.

## 5. Lua-регистрация контента

До закрытия реестра Lua-модуль может регистрировать типы и предметы:

```lua
vangers.require("data/content")

local ok, err = vangers.content.register({
	items = {
		{
			name = "example:corn",
			type = 500,
			status = 5,
			size = 1,
			count = 2,
			steeler_full = 4,
			steeler_empty = 2,
			param1 = 7,
			param2 = 9,
		},
	},
	objects = {
		{ name = "example:beacon", version = 1 },
	},
})
assert(ok, err)
```

Ограничения:

- секции типов требуют `vangers.types.register`, то есть ext types должны быть
  включены (по умолчанию; `--ext-types=off` отключает их);
- `items` дополнительно вызывают `vangers.data.define_item`;
- Lua-контент не поддерживает полный TOML-конвейер миров/городов/проходов/
  магазинов;
- неудачная Lua-регистрация не откатывает предыдущие записи автоматически.

Для всего, что должно участвовать в магазинах, мирах, городах, проходах или
сохранениях, используйте TOML-пак.

## 6. Behavior-модули

Behavior-модуль загружается через `vangers.require` и должен вернуть таблицу.
Он регистрируется для одного канонического типа.

```lua
local behavior = {}

function behavior.spawn(ctx)
	vangers.log("spawn", ctx.id, ctx.type, ctx.name)
end

function behavior.tick(ctx)
	-- раз в live-тик для каждого экземпляра типа
end

function behavior.touch(ctx, other)
	-- other.id, other.type, other.name, other.x, other.y, other.z
end

function behavior.destroy(ctx)
	-- до удаления экземпляра
end

return behavior
```

### 6.1 Хуки

| Хук | Аргументы | Когда |
| --- | --- | --- |
| `spawn` | `ctx` | после принятия спавна store, до возврата id |
| `tick` | `ctx` | раз в live-тик для каждого экземпляра |
| `touch` | `ctx, other` | вход/выход объёма сенсора/движка |
| `destroy` | `ctx` | до удаления; ошибки сообщаются, удаление продолжается |
| `device_in` | `ctx` | устройство прикреплено/создано |
| `device_out` | `ctx` | устройство откреплено/возвращено в мир |
| `device_active` | `ctx` | устройство активировано |
| `device_deactive` | `ctx` | устройство деактивировано |
| `device_quant` | `ctx` | активный тик после проверок энергии/cooldown/ammo |
| `device_empty` | `ctx` | устройство исчерпало ammo/энергию |

Все хуки необязательны. Не-функция в хуке отклоняет behavior-модуль при
регистрации.

### 6.2 Поля контекста

| Поле | Тип | Значение |
| --- | --- | --- |
| `id` | integer | id scripted-store |
| `type` | string | каноническое имя типа |
| `name` | string | имя экземпляра (сейчас имя типа) |
| `x`, `y`, `z` | integer | позиция в мире |
| `tick` | integer | текущий тик |
| `owner_id` | integer | id владельца устройства, иначе 0 |
| `slot` | integer | слот устройства, иначе -1 |
| `ammo` | integer | остаток ammo устройства |
| `cooldown` | integer | остаток cooldown в тиках |

`touch` получает второй контекст другого объекта. Контекст — свежая обычная
таблица на вызов; её изменение не меняет store.

### 6.3 Ошибки и бюджеты

- Behavior-модуль должен вернуть таблицу; иначе регистрация падает.
- Каждый вызов хука — protected call с обычным бюджетом инструкций.
- Ошибка хука сообщается вызывающему; `destroy` всё равно удаляет экземпляр.
- Отсутствующий хук — no-op.
- Один невалидный/отсутствующий behavior-модуль ломает инициализацию runtime
  всей категории, поэтому исправьте все модули категории, прежде чем ждать
  спавна любого scripted-типа этой категории.
- Реестр behavior ограничен 64 типами.

### 6.4 Пути behavior-модулей

Поле `behavior` — безопасное имя модуля 1..96 байт:

- без `..`, ведущего `/`, обратного слэша и двоеточия;
- разрешается через trusted script root;
- пример: `example/beacon` -> `<root>/example/beacon.lua` или
  `<root>/mods/example/behaviors/beacon.lua`, если путь модуля зарегистрирован
  таким образом.

На практике кладите behavior в `mods/<name>/behaviors/` и используйте имя
модуля, соответствующее разрешению `vangers.require`. Простейший вариант —
`behavior = "mods/example/behaviors/beacon"` или точечное имя,
зарегистрированное модом.

## 7. Scripted-драйверы подробно

### 7.1 Object

- Категория: `object`.
- Требует behavior-модуль.
- `model` (необязательно) — имя модели `game.lst`.
- С `model`: создаётся отрисовываемый legacy-объект в текущем мире, тем же
  путём сортировки/отрисовки, что выброшенные предметы. Он запоминается по
  мирам и появляется при возвращении игрока. Загрузка сохранения размещает
  сохранённые объекты в мире, текущем на момент загрузки.
- Без `model`: только headless-запись store.
- `spawn_object(type, x, y, z)` создаёт запись store и, если возможно,
  физический объект. Ошибка физического спавна откатывает запись store.
- `despawn_object(id)` удаляет и то, и другое.

### 7.2 Effect

- Категория: `effect`.
- Для `spawn_effect` требуется behavior-модуль.
- `effect_id` (необязательно) — существующий id эффекта частиц.
- `spawn_effect` создаёт транзиентную запись store и, если задан `effect_id`,
  проигрывает частицы в позиции спавна.
- Scripted-эффекты не сохраняются в live-состоянии.
- Для одноразовых частиц без behavior используйте
  `vangers.fx.request("effect", name, { effect_id = ... })`.

### 7.3 Sensor

- Категория: `sensor`.
- Требует behavior-модуль.
- Создаёт legacy-объём `SensorDataType` с `radius`/`height`.
- Вход/выход вызывает `touch(ctx, other)`.
- `spawn_scripted("sensor", type, x, y, z)`.
- Максимум 64 scripted-объёмов (сенсоры + движки) на мир/сессию.

### 7.4 Engine

- Категория: `engine`.
- Требует behavior-модуль.
- Без `model`: обычный объём касания; `touch` срабатывает, но анимации двери
  нет.
- С `model` (имя mobile-location `data.vot`): создаётся реальный
  `ScriptedEngine: LocationEngine` и добавляется в `LocationData`. Модель
  клонируется/загружается, ставится в точку спавна и анимируется между
  `active_phase` и `deactive_phase`.
- `mode = "door"`: открывается по касанию, закрывается когда свободно.
- `mode = "cyclic"`: цикл с `open_time`/`close_time` секунд.
- `mode = "elevator"`: привязывается к существующему `EnterCenter` города в
  текущем мире, создаёт триггерный сенсор `ESCAVE`/`SPOT` и использует legacy-
  телепорт `ExternalSensor`/`ExternalMode`. `close_time` — задержка
  телепорта/повторного включения. Город должен быть в текущем мире и иметь
  загруженный enter center.
- `active_phase`/`deactive_phase` — фазы mobile-location `0..3`.
- `sound` — legacy id `LOCATION_SOUND_*` `0..7`.
- `lock` — биты замка двери `0..3`.
- Состояние режима/таймера/касания движка сохраняется в `VSE1` версии 2 и
  восстанавливается после загрузки. Сохранения версии 1 только с движком
  продолжают загружаться.
- `open_time`/`close_time` переводятся в тики как
  `round(seconds * 30 * GAME_TIME_COEFF)`; 0 становится 1 тиком.
- Лифты отцепляются до освобождения `EnterCenterData`/`MLTable`.

### 7.5 Bullet

- Категория: `bullet`.
- Требует behavior-модуль.
- `template` выбирает базовое семейство пуль. Без него тип headless.
- `spawn_scripted("bullet", type, x, y, z)` создаёт реальный legacy-снаряд,
  нацеленный на активного игрока; headless-store владеет жизненным циклом.
- Физический снаряд удаляется при despawn/сбросе сохранения.

### 7.6 Device

- Категория: `device`.
- Требует behavior-модуль.
- `template` выбирает базовый объект устройства. Без него — только headless.
- `item` связывает data-only запись `[[items]]`. С ней устройство получает
  scripted-прототип предмета и сохраняет scripted-тип при сохранении/загрузке
  инвентаря. Без неё устройство физическое и может потерять идентичность при
  перезагрузке.
- `energy`, `cooldown`, `ammo` проверяются C++ до `device_quant`.
- Жизненный цикл:
  - `device_in`: прикреплено/создано; очищает id store; сбрасывает
    cooldown/empty;
  - `device_out`: откреплено/возвращено; сбрасывает cooldown;
  - `device_active`/`device_deactive`: переключения активности;
  - `device_quant`: активный тик после проверок cooldown/ammo/energy;
  - `device_empty`: кончились патроны или не хватило энергии.
- `drop_item` создаёт мировое устройство; `attach_device` прикрепляет;
  `detach_device` возвращает; `use_item` расходует поддерживаемые расходники.

## 8. Совместимость сохранений

### 8.1 Type-aware сохранения

- Базовые сохранения с `--ext-types=off` сохраняют legacy-форму байтов.
- Ext-сохранения добавляют `VSH1` с хешами каталога и списком content-паков.
- После live-блока добавляется фиксированный футер `VSP1`.
- Полноигровой загрузчик отклоняет другой каталог или набор паков до того, как
  `uniVangLoad` изменит таблицы.
- Моды, добавляющие предметы, требуют сохранения, созданного с теми же
  content-паками; legacy-сохранение без type-aware футера отклоняется, если
  загружены item-моды.
- Scripted-строки используют `VSO2` с версией типа; `VSO1` принимается.
- Полноигровая загрузка восстанавливает неизвестные сущности: неизвестные типы
  отбрасываются, изменения версии типа принимаются с предупреждениями, а не
  проваливают всё сохранение.
- Физическое состояние движка — `VPH1` с `VSE1` версии 2. Сохранения версии 1
  только с движком остаются загружаемыми.

### 8.2 Изменение набора паков

- Другой список паков меняет `VSH1`/`VSP1` и отклоняется preflight-проверкой.
- Изменённая версия типа принимается в recovery-режиме с предупреждением.
- Удалённый тип приводит к отбрасыванию сохранённых scripted-сущностей в
  recovery-режиме.
- Не добавляйте типы предметов в существующее сохранение и не ждите, что
  старые сохранения загрузятся; создайте новое сохранение с тем же набором
  паков.

### 8.3 Что не сохраняется

- ожидающие команды и результаты;
- actor id;
- списки магазина;
- записи маршрутов движения/путешествий;
- анонимные таймеры/подписки;
- локальные upvalue-ы модулей.

Сохраняйте только небольшие значения через `vangers.save`; именованные
таймеры/подписки сохраняют расписания/метаданные.

## 9. Лимиты и безопасность

| Лимит | Значение |
| --- | --- |
| Размер манифеста мода | 256 КиБ |
| Размер файла контента | 16 МиБ |
| Определений на пак | 4096 |
| Путей контента/зависимостей | 64 |
| Сканируемых каталогов модов | 256 |
| Строка манифеста | 64 байта |
| Реестр behavior | 64 типа |
| Scripted-store на категорию | 256 объектов |
| Scripted-объёмы | 64 |
| Имя типа | 96 байт |
| Версия типа | 32-бит, минимум 1 |
| `legacy_id` типа мода | запрещён |
| Имя model/template | 64 байта, безопасные символы |
| Модуль `behavior` | 96 байт, безопасный относительный путь |
| Имя предмета/меха | 64 байта |
| Строк сообщения | 8 на сообщение |
| Массивы табутаска | 16 записей |

Правила безопасности:

- нет `io`, `os`, `package`, `debug`, `dofile`, `loadfile`, `load`;
- нет произвольных C-модулей и байткода;
- нет доступа к файлам/сети из Lua;
- пути контента относительные, без `..`, абсолютных путей, обратного слэша и
  диска;
- плохой пак пропускается с предупреждениями и не оставляет частичных типов;
- плохой мод кэшируется и не останавливает другие;
- плохой behavior-модуль отключает runtime своей категории;
- проверяйте все имена и диапазоны до релиза;
- тестируйте на свежем сохранении и с точным набором паков.

## 10. Полный пример мода

```text
scripts/mods/example/
  mod.toml
  init.lua
  content/types.toml
  behaviors/beacon.lua
  behaviors/door.lua
  behaviors/lift.lua
  behaviors/tool.lua
```

`mod.toml`:

```toml
name = "example"
entry = "mods/example/init.lua"
api = 1
enabled = true
trusted = true
capabilities = ["content", "rules", "events", "timers", "object.spawn", "effect.spawn"]
content = ["content/types.toml"]
```

`init.lua`:

```lua
local mod = {}

function mod.install()
	vangers.events.on("world.tick", function(ev)
		-- только дешёвое наблюдение
	end)
	return true
end

return mod
```

`content/types.toml`:

```toml
[[objects]]
name = "example:beacon"
version = 1
model = "Bug"
behavior = "mods/example/behaviors/beacon"

[[sensors]]
name = "example:tripwire"
version = 1
radius = 48
height = 96
behavior = "mods/example/behaviors/beacon"

[[engines]]
name = "example:door"
version = 1
model = "vxod10"
mode = "door"
open_time = 2
close_time = 2
active_phase = 1
deactive_phase = 0
behavior = "mods/example/behaviors/door"

[[engines]]
name = "example:lift"
version = 1
mode = "elevator"
town = "Podish"
close_time = 2
behavior = "mods/example/behaviors/lift"

[[items]]
name = "example:tool_item"
type = 700
status = 3
size = 1
count = 1
steeler_full = 4
steeler_empty = 2
shop = "Podish"
price = 250
sell_price = 80

[[devices]]
name = "example:tool"
version = 1
template = "SomeBaseDevice"
item = "example:tool_item"
energy = 1
cooldown = 2
ammo = 20
behavior = "mods/example/behaviors/tool"
```

`behaviors/beacon.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("beacon spawn", ctx.id) end,
	tick = function(ctx) end,
	touch = function(ctx, other)
		vangers.log("beacon touch", ctx.id, other.id)
	end,
	destroy = function(ctx) vangers.log("beacon destroy", ctx.id) end,
}
```

`behaviors/door.lua`:

```lua
return {
	touch = function(ctx, other)
		vangers.log("door touched", ctx.id, other.id)
	end,
	tick = function(ctx) end,
}
```

`behaviors/lift.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("lift spawn", ctx.id) end,
	touch = function(ctx, other) vangers.log("lift trigger", other.id) end,
}
```

`behaviors/tool.lua`:

```lua
return {
	device_in = function(ctx) vangers.log("tool in", ctx.owner_id, ctx.slot) end,
	device_active = function(ctx) vangers.log("tool active") end,
	device_quant = function(ctx)
		vangers.log("tool tick", ctx.ammo, ctx.cooldown)
	end,
	device_empty = function(ctx) vangers.log("tool empty") end,
	device_deactive = function(ctx) vangers.log("tool off") end,
	device_out = function(ctx) vangers.log("tool out") end,
}
```

Спавн контента из live-скрипта:

```lua
local player = vangers.game.player()
assert(player)

vangers.game.command.spawn_object("example:beacon", player.x + 100, player.y, 0)
vangers.game.command.spawn_scripted("sensor", "example:tripwire",
	player.x + 200, player.y, 0)
vangers.game.command.spawn_scripted("engine", "example:door",
	player.x + 300, player.y, 0)
vangers.game.command.spawn_scripted("engine", "example:lift",
	player.x, player.y, 0)
vangers.game.command.add_item(player.id, "example:tool_item", 1)
```

Проверьте `vangers.game.command.results()` на следующем тике на `applied` и
`error`; id спавна — в событии `command.result`.

## 11. Чек-лист тестирования

1. Запустите игру. Скриптинг и ext types включены по умолчанию; убедитесь, что
   data root обнаружен или задан.
2. Проверьте лог на предупреждения паков и ошибки регистрации behavior.
3. Убедитесь, что `vangers.types.exists("item", "example:tool_item")`.
4. Спавните каждый тип и прочитайте `id` из события `command.result`.
5. Войдите в сенсор/движок и проверьте `touch`.
6. Откройте магазин и проверьте предмет и цену.
7. Прикрепите/открепите/используйте устройство и проверьте логи `device_*`.
8. Сохраните и загрузите; проверьте scripted-сущности, состояние движка и
   инвентарь.
9. Запустите с `--scripting=shadow` и убедитесь, что команды проверяются, но не
   применяются.
10. Уберите пак и убедитесь, что type-aware сохранение отклоняется чисто, а не
    загружает повреждённый мир.
