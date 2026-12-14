# 03. Игровые данные, типы и Lua-контент

Эта глава описывает read-only мост к `.prm` (`vangers.content.data`), закрытый каталог
типов (`vangers.content.types`) и Lua-реестр контента, используемый модами.

## 1. `vangers.content.data`

`vangers.content.data` — read-only представление legacy `.prm` данных с доступом по
именам. Хост регистрирует его после загрузки `GameData`:

- live-мост — если `VANGERS_LIVE_DATA_ROOT` указывает на непустой каталог или
  если каталог данных обнаружен автоматически;
- headless-инструменты — после `GameData::LoadDirectory()`;
- «голый» `ScriptEngine` не имеет `vangers.content.data`, пока хост его не добавит.

C++ `GameData` остаётся источником истины. Lua получает копии значений и
read-only прокси, но не указатели `uvs*` и не изменяемые C++ контейнеры.

### 1.1 Источники

`GameData::LoadDirectory(directory)` читает:

| Файл | Обязателен | Содержимое |
| --- | --- | --- |
| `item.prm` | да | имена/классы предметов, steler, size/count, параметры |
| `car.prm` | да | имена/типы мехов, цены, box, характеристики |
| `worlds.prm` | да | имена миров и степени размера |
| `price.prm` | да | базовые цены покупки/продажи по городам |
| `escaves.prm` | нет | эскейвы, миры, позиции, торговые товары |
| `spots.prm` | нет | споты, миры, позиции, торговые товары |
| `bunches.prm` | нет | биосы эскейвов, число циклов и их имена |
| `passages.prm` | нет | направленные связи миров и точки входа |

Порядок: предметы, мехи, миры, эскейвы, споты, связывание торговли, банчи,
проходы, цены. Отсутствующие необязательные файлы дают пустые таблицы
городов/циклов/проходов. Неверная запись проваливает всю загрузку.

`price.prm` может упоминать город, которого нет в `escaves.prm`/`spots.prm`.
Такое имя появляется в `vangers.content.data.prices`, но не в `vangers.content.data.towns`.
Headless-вселенная создаёт заглушки для таких городов; мост данных не
выдумывает записи.

Данные копируются при загрузке. Изменение файлов на диске не обновляет уже
созданную таблицу `vangers.content.data`; перезагрузите данные и создайте свежую VM
или перерегистрируйте модуль под контролем хоста.

### 1.2 Семантика read-only

Есть два вида таблиц Lua:

**Прокси.** Верхний `vangers.content.data`, коллекции (`items`, `mechs`, `worlds`,
`towns`, `passages`, `prices`) и именованные записи внутри них — Lua-прокси с:

- `__index`, указывающим на реальные значения;
- `__newindex`, вызывающим `vangers.content.data is read-only`;
- `__len`, сохраняющим `#records` и `ipairs`.

```lua
local ok, err = pcall(function()
	vangers.content.data.items.RUBBOX.size = 99
end)
-- ok == false, err содержит "vangers.content.data is read-only"
```

**Обычные копии.** Функции поиска (`item`, `mech`, `world`, `town`,
`passage`, `price`) создают свежую обычную таблицу на каждый вызов. Это не
прокси:

```lua
local item = vangers.content.data.item("RUBBOX")
item.size = 99          -- разрешено; меняется только локальная копия
assert(vangers.content.data.item("RUBBOX").size ~= 99)
```

Вложенные массивы внутри записей коллекций (`mech.box`, `town.cycle_names`,
`town.trades`, `town.demands`) — тоже обычные таблицы Lua. Их изменение
затрагивает только локальную копию.

### 1.3 Прокси не перебираются через `pairs`

Прокси хранит значения в скрытой цели `__index`, а не в собственной таблице.
Поэтому:

- `pairs(proxy)` и `next(proxy)` видят пустую таблицу;
- `#proxy` для верхнего прокси равен `0`, но `__len` работает для коллекций;
- прямой доступ (`proxy.name`, `proxy[1]`) работает через `__index`;
- `ipairs(proxy)` идёт по `__index` для числовых ключей и поэтому работает для
  1-based коллекций `worlds`, `towns`, `passages`, но не для `items`/`mechs`,
  у которых нет числовых ключей.

Это относится к `vangers.content.data`, каждой коллекции и каждой именованной записи.
Скрипты должны использовать документированные функции поиска, счётчики и
числовые индексы вместо общего перебора `pairs`.

```lua
for i = 1, vangers.content.data.town_count() do
	local town = vangers.content.data.towns[i]
	vangers.log(town.name, town.world)
end
```

`items` и `mechs` не дают числового индекса, поэтому поддерживаемого способа
перебрать все имена предметов/мехов из Lua нет. Передавайте известные имена из
своей конфигурации или используйте явные списки.

### 1.4 Счётчики

```lua
vangers.content.data.item_count()
vangers.content.data.mech_count()
vangers.content.data.world_count()
vangers.content.data.town_count()
vangers.content.data.passage_count()
```

Каждая возвращает целое число загруженных записей.

### 1.5 Функции поиска

#### `vangers.content.data.item(key)`

- строка: точное имя предмета;
- целое: первый предмет, у которого legacy `type` равен значению;
- нет записи: `nil`;
- другие типы вызывают ошибку.

Числовой поиск — best-effort. `type` предмета — legacy-класс, общий для
нескольких имён, поэтому числовой поиск может вернуть произвольное первое
совпадение. Используйте имена для геймплея и сохранений.

#### `vangers.content.data.mech(key)`

- строка: точное имя меха;
- целое: первый мех с legacy `type`, равным значению;
- нет записи: `nil`.

`type` меха тоже legacy-класс и не уникален между категориями. Используйте
имена.

#### `vangers.content.data.world(name)`

- точное имя мира; нет записи — `nil`;
- числовой ввод не является поиском класса; используйте
  `vangers.content.data.worlds[index]` для 1-based таблицы.

#### `vangers.content.data.town(name)`

- точное имя эскейва или спота; нет записи — `nil`;
- используйте `vangers.content.data.towns[index]` для 1-based таблицы.

#### `vangers.content.data.passage(from_world, to_world)`

- оба аргумента — имена миров;
- возвращает первый направленный проход из `from_world` в `to_world`;
- нет записи — `nil`;
- обратный проход не подразумевается.

#### `vangers.content.data.price(town, item)`

- возвращает `{ buy = ..., sell = ... }` или `nil`;
- это базовые цены из `price.prm`, а не финальные цены live-магазина;
- финальные live-цены могут включать торговые коэффициенты, удвоение спроса и
  эффекты стадии банча.

### 1.6 Коллекции

| Коллекция | Ключи | Примечание |
| --- | --- | --- |
| `items` | имена предметов | нет числового индекса; прокси |
| `mechs` | имена мехов | нет числового индекса; прокси |
| `worlds` | имена и 1-based индексы | для порядка используйте `world_count()` |
| `towns` | имена и 1-based индексы | сначала эскейвы, затем споты |
| `passages` | имена и 1-based индексы | если имя неизвестно, используйте `passage(from, to)` |
| `prices` | имя города -> имя предмета | вложенные прокси |

### 1.7 Схемы записей

Все числовые поля — целые Lua. Все строковые поля — строки Lua; отсутствующая
необязательная строка представлена пустой строкой, а не `nil`, если запись
существует.

#### Запись предмета

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | стабильное имя предмета |
| `type` | integer | legacy-класс предмета, не уникальный id |
| `status` | integer | live-статус `uvs` `1..8` или `-1` для legacy-записей без него |
| `steeler_full` | integer | legacy steler полного стека |
| `steeler_empty` | integer | legacy steler пустого стека |
| `size` | integer | legacy-класс размера слота (обычно `0..3`) |
| `count` | integer | legacy-значение запаса/количества; не текущий запас магазина |
| `param1` | integer | параметр первого экземпляра по умолчанию |
| `param2` | integer | второй параметр экземпляра по умолчанию |

`count` — значение из `item.prm`. Оно может быть отрицательным или нулевым
для специальных предметов. Headless-магазин использует `max(1, count)` как
начальный конечный запас, но API данных не трактует его как запас.

#### Запись меха

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | стабильное имя меха |
| `type` | integer | legacy-класс меха, не уникальный id |
| `price` | integer | базовая цена покупки |
| `sell_price` | integer | базовая цена продажи |
| `box` | массив из 4 целых | 1-based ёмкости слотов |
| `max_speed` | integer | максимальная скорость |
| `max_armor` | integer | максимальная броня |
| `max_energy` | integer | максимальная энергия |
| `delta_energy` | integer | дельта энергии |
| `drop_energy` | integer | сбрасываемая энергия |
| `drop_time` | integer | время сброса |
| `max_fire` | integer | характеристика огня |
| `max_water` | integer | характеристика воды |
| `max_oxigen` | integer | характеристика кислорода |
| `max_fly` | integer | характеристика полёта |
| `max_damage` | integer | характеристика урона |
| `max_teleport` | integer | характеристика телепорта |
| `category` | integer | `0` основной, `1` raffa, `2` конструктор |

`box[1]..box[4]` соответствуют классам размера предметов. Live-правило
ёмкости позволяет свободному месту в меньших слотах перетекать в большие.

#### Запись мира

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | имя мира |
| `x_power` | integer | степень размера по X |
| `y_power` | integer | степень размера по Y |
| `x_size` | integer | `1 << x_power` |
| `y_size` | integer | `1 << y_power` |

#### Запись города

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | имя эскейва или спота |
| `world` | string | имя мира |
| `kind` | integer | `0` эскейв, `1` спот |
| `kind_name` | string | `"escave"` или `"spot"` |
| `x` | integer | позиция X |
| `y` | integer | позиция Y |
| `treasure` | string | имя сокровища или пустая строка |
| `bios` | string | текст биоса эскейва или пустая строка |
| `cycle_count` | integer | число циклов банча, `0` если неизвестно |
| `cycle_names` | массив строк | 1-based имена циклов |
| `trades` | массив таблиц | `{ item = ..., target_town = ... }` |
| `demands` | массив строк | предметы, которые другой город поставляет сюда |

`trades` соответствует legacy-списку `Ptrade`: товары, которые город продаёт
в другой город. `demands` соответствует связанному `Pgood`: товары,
поставляемые в этот город. Эти списки управляют торговыми коэффициентами и
ценами спроса.

Длина `cycle_names` обычно равна `cycle_count`; для перебора используйте
`#cycle_names`, а `cycle_count` считайте метаданными.

#### Запись прохода

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | legacy-имя записи прохода |
| `from_world` | string | исходный мир |
| `to_world` | string | целевой мир |
| `x` | integer | X входа в целевом мире |
| `y` | integer | Y входа в целевом мире |

Проходы направленные. `passage("Fostral", "Glorx")` не означает, что
`("Glorx", "Fostral")` существует.

#### Запись цены

| Поле | Тип | Значение |
| --- | --- | --- |
| `buy` | integer | базовая цена покупки |
| `sell` | integer | базовая цена продажи |

Записи цен не содержат запас, стадию или финальную цену магазина. Для live-
финальных цен используйте `vangers.world.shop()`; для headless-сделок —
`vangers.world.buy/sell`.

### 1.8 Поведение ошибок

- Отсутствующие записи возвращают `nil`.
- Не строка/не число в `item` или `mech`, либо не приводимый аргумент другого
  поиска вызывает ошибку Lua.
- Обращение к `vangers.content.data`, если модуль не зарегистрирован, даёт
  `attempt to index a nil value`; проверяйте `if vangers.content.data then`.
- Запись через прокси вызывает `vangers.content.data is read-only`.
- Ошибка загрузки данных — ошибка инициализации хоста, а не `nil` в Lua.

### 1.9 Что не доступно

- текущий запас магазина, финальные цены, стадия банча и live-списки магазина;
- инвентари актёров, кредиты, позиции, броня и экземпляры мехов;
- генерация мира, содержимое сокровищ, табутаски, сенсоры, диалоги и UI;
- изменяемые C++ записи и указатели;
- данные сохранений и состояние скриптов.

Для headless-мира используйте `vangers.world`, для live-мира —
`vangers.world`.

## 2. `vangers.content.types`

`vangers.content.types` — read-only закрытый каталог типов. Он существует при
включённых ext types (по умолчанию) и загруженном data root; `--ext-types=off`
(или `VANGERS_EXT_TYPES=off`) отключает его.

```lua
assert(vangers.content.types.sealed() == true)
assert(vangers.content.types.exists("item", "TEST_GUN"))

local record = vangers.content.types.get("item", "TEST_GUN")
print(record.name, record.legacy_id, record.runtime_id)

for _, item in ipairs(vangers.content.types.list("item")) do
	print(item.name, item.source)
end

print(vangers.content.types.sim_hash(), vangers.content.types.content_hash())
```

### 2.1 Категории

| Slug | Значение |
| --- | --- |
| `object` | отрисовываемый или headless объект мира |
| `effect` | алиас частиц/эффекта или lua-эффект |
| `bullet` | семейство снарядов |
| `sensor` | объём касания |
| `engine` | драйвер двери/циклического движка/лифта |
| `world` | слот/замена/добавление мира |
| `town` | замена/добавление эскейва/спота |
| `passage` | направленная связь миров |
| `bunch` | определение циклов/банча города |
| `mech` | тип транспорта |
| `item` | тип предмета инвентаря |
| `device` | тип прикрепляемого устройства |
| `tabutask` | работа/оффер табутаска |
| `music` | музыкальный трек |
| `sound` | звуковой эффект |
| `message` | сообщение мира/AI |
| `model` | метаданные базовой модели (read-only) |

`vangers.content.types.categories()` возвращает список имён. Поиск категории принимает
единственное и множественное число (`item` и `items`).

### 2.2 Функции

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `get(category, name)` | record или `nil` | поиск по каноническому или legacy-имени |
| `list(category)` | массив записей | сортированный порядок каталога |
| `exists(category, name)` | boolean | проверка наличия |
| `count(category)` | integer | число записей |
| `legacy_id(category, name)` | integer или `nil` | legacy id для базовых записей |
| `sim_hash()` | integer | хеш каталога, влияющий на симуляцию |
| `content_hash()` | integer | полный хеш контента |
| `sealed()` | boolean | закрыт ли реестр |
| `categories()` | массив строк | slug-и категорий |
| `register(table)` | `true` или ошибка | зарегистрировать тип до закрытия |

### 2.3 Поля записи

| Поле | Тип | Значение |
| --- | --- | --- |
| `name` | string | каноническое `namespace:category/name` |
| `category` | string | slug категории |
| `source` | string | `"base"` или пространство имён мода |
| `runtime_id` | integer | стабильный runtime id |
| `legacy_id` | integer | только для базовых записей |
| `version` | integer | версия типа, минимум 1 |
| `model` | string | необязательное имя модели/mobile-location |
| `template` | string | необязательный базовый шаблон пули/устройства |
| `radius` | integer | радиус касания сенсора/движка (только не-base) |
| `height` | integer | высота касания сенсора/движка (только не-base) |
| `sim_hash` | integer | хеш симуляции записи |
| `content_hash` | integer | хеш контента записи |

### 2.4 Именование

- Канонические имена — `namespace:category/name`.
- Базовые записи используют зарезервированное пространство `base`, например
  `base:item/RUBBOX`, `base:mech/Sandoll`, `base:world/Fostral`.
- Новые записи могут использовать короткую форму `mod:name`; категория
  разворачивается из секции пака или из категории `register`.
- Пространство имён и лист — до 64 байт каждый; полное имя — до 96 байт.
- Разрешённые символы: буквы/цифры, `_`, `-`, `.`; лист может содержать точки.
- Пространства `base`, `vangers`, `system` зарезервированы.
- Типы модов не могут заявлять `legacy_id`.
- Базовые runtime id совпадают с legacy id; новые начинаются с `0x10000` и
  назначаются детерминированно после сортировки по каноническому имени.

### 2.5 Ограничения регистрации

`vangers.content.types.register` принимает таблицу:

```lua
local ok, err = vangers.content.types.register({
	category = "item",
	name = "example:corn",
	version = 1,
})
```

Отклоняет:

- не-таблицу;
- неизвестные категории;
- отсутствующие/нестроковые имена;
- нецелую или выходящую за диапазон версию;
- `legacy_id` для типов модов;
- небезопасные имена model/template;
- неизвестный базовый шаблон пули;
- радиус сенсора/движка вне `1..512`;
- высоту сенсора/движка вне `1..2048`;
- дубли имён;
- регистрацию после закрытия.

`vangers.content.register` — обёртка выше уровнем; она проверяет целый пак и
регистрирует секции типов плюс data-only предметы.

## 3. `vangers.content` (Lua-реестр контента)

`vangers.api.require("data/content")` устанавливает `vangers.content`. Это
замена редактированию `.prm`/`.inc` на стороне миграции: паки — обычные
таблицы Lua, проверка детерминирована, а реестр read-only для геймплейных
скриптов.

### 3.1 Виды

```lua
vangers.content.kind = {
	item = "items",
	mech = "mechs",
	world = "worlds",
	town = "towns",
	quest = "quests",
	screen = "screens",
	object = "objects",
	effect = "effects",
	bullet = "bullets",
	sensor = "sensors",
	engine = "engines",
	passage = "passages",
	bunch = "bunches",
	device = "devices",
	tabutask = "tabutasks",
	music = "music",
	sound = "sounds",
	message = "messages",
}
```

### 3.2 Функции

| Функция | Описание |
| --- | --- |
| `from_toml(source)` | разобрать строку TOML-пака через `vangers.content.toml` |
| `validate(pack)` | вернуть `true` или `nil, error` |
| `register(pack)` | проверить, зарегистрировать секции типов и определить предметы |
| `find(kind, name)` | копия одной записи или `nil` |
| `list(kind)` | сортированные копии записей |
| `count(kind)` | число записей |
| `clear()` | очистить Lua-реестр |

### 3.3 Правила валидации

- Неизвестные верхние секции проваливают пак.
- Имена — 1..64 байта и уникальны в секции.
- `type` предмета — `0..65535`; `size` — `0..3`; `count` — `0..4096`;
  `steeler_*` — `-1..65535`; `param*` — целые.
- `type` меха — `0..4096`; `price`/`sell_price` неотрицательны; `box` — ровно
  четыре неотрицательных целых; `max_armor`, `max_energy`, `max_speed`
  неотрицательны; `category` — `0..2`.
- `x_power`/`y_power` мира — `4..20` (Lua-валидатор; C++ загрузчик паков
  принимает `1..16`).
- `world` города — непустая строка; `kind` — `escave` или `spot`; `x`/`y` —
  целые.
- `title` квеста — строка, `stages` — непустой массив строк,
  `reward_credits` неотрицателен.
- `layout` экрана — строка; `widgets` — массив, если присутствует.
- Секции типов отклоняют `legacy_id` и принимают необязательный `version >= 1`.
- Дубли числовых `type` предметов/мехов отклоняются, даже если имена разные.
- Кросс-ссылки проверяются только если присутствуют обе стороны.

### 3.4 Поведение регистрации

- Секции типов (`objects`, `effects`, `bullets`, `sensors`, `engines`,
  `passages`, `bunches`, `devices`, `tabutasks`, `music`, `sounds`, `messages`)
  вызывают `vangers.content.types.register`; требуются ext types (включены по
  умолчанию, `--ext-types=off` отключает их).
- `items` дополнительно вызывают `vangers.content.data.define_item`.
- `mechs`, `worlds`, `towns`, `quests`, `screens` хранятся в Lua-реестре;
  live C++ загрузчик отдельно обрабатывает TOML-секции
  `[[mechs]]`/`[[worlds]]`/…
- Ошибка записи возвращает `nil, error`; уже зарегистрированные записи
  Lua-обёртка не откатывает. Проверяйте пак до регистрации большого набора.

### 3.5 Пример

```lua
vangers.api.require("data/content")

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
local item = vangers.content.find("item", "example:corn")
```

Для стартовых модов предпочитайте TOML content-паки: они транзакционны,
поддерживают миры/города/проходы/магазины и загружаются C++ валидатором.

## 4. `vangers.content.text` (каталоги локализации)

`vangers.api.require("data/text")` устанавливает `vangers.content.text`. Каталоги —
обычные таблицы Lua с ключами по стабильным именам; каталог владеет языковым
fallback и проверкой подстановок. Пиксельный рендер остаётся в C++.

### 4.1 Форма каталога

```lua
local catalog = vangers.content.text.new("en", {
	greeting = "Hello, $(name)!",
	shop = { title = "Shop" },
}, {
	greeting = "Hello!",
})
```

Поля каталога:

| Поле | Значение |
| --- | --- |
| `language` | код языка, обычно `en` или `ru` |
| `strings` | основная таблица строк |
| `fallback` | необязательная таблица fallback |

### 4.2 Функции

| Функция | Описание |
| --- | --- |
| `validate(strings)` | проверить, что ключи — непустые строки, значения — строки |
| `new(language, strings, fallback)` | создать каталог |
| `from_toml(source, default_language)` | разобрать `language`, `[strings]`, `[fallback]` |
| `has(catalog, key)` | есть ли ключ в основном каталоге или fallback |
| `get(catalog, key, variables)` | значение или `nil`; заменяет подстановки |
| `format(catalog, key, variables)` | значение или `nil, error` |
| `require(catalog, key, variables)` | значение или ошибка |
| `merge(base, overlay)` | новый каталог с наложением строк |
| `select(catalog, language, catalogs)` | выбрать каталог по языку |
| `phrase(catalog, key, variables, allow_key)` | текст, ключ или `nil` |

Подстановки поддерживают `$(name)` и `{name}`. Отсутствующая подстановка
вызывает ошибку, поэтому опечатка видна в тестах, а не превращается в пустую
метку.

### 4.3 TOML-форма

```toml
language = "en"

[strings]
title = "Vangers"
greeting = "Hello, $(name)!"

[fallback]
greeting = "Hello!"
```

`from_toml` требует `vangers.content.toml` (сначала загрузите `data/toml`).

## 5. `vangers.content.toml` (Lua-подмножество TOML)

`vangers.api.require("data/toml")` устанавливает `vangers.content.toml`. Это небольшой
детерминированный парсер для статического контента и UI-layout-ов, **не**
полный C++ парсер TOML для стартовых content-паков.

Поддерживается:

- комментарии (`#`), bare keys, `[sections]`, `[[array-of-tables]]`;
- строки в кавычках с `\n`, `\r`, `\t`, `\"`, `\\`;
- целые, boolean, массивы (включая вложенные);
- обнаружение дублей ключей.

Не поддерживается:

- даты/время, float, многострочные строки, inline-таблицы;
- точечные ключи сверх шаблона bare-key;
- полное экранирование TOML.

`vangers.content.toml.parse(text)` возвращает таблицу или вызывает понятную ошибку.

## 6. Практические правила

- Используйте имена, а не числовые `type`, для постоянной идентичности.
- Считайте `vangers.content.data` неизменяемым, даже если таблица технически является
  копией.
- `ipairs` — только для числовых коллекций (`worlds`, `towns`, `passages`);
  для предметов/мехов/цен используйте функции поиска.
- Регистрируйте новые типы до закрытия реестра. В live-мосте это значит: из
  `live/init.lua`, модуля плана или entry-мода — не из `world.tick`.
- Предпочитайте TOML content-паки для всего, что должно переживать
  сохранение/загрузку и участвовать в магазинах/мирах/городах.
- При диагностике сохранения, созданного с другим набором паков, сверяйте
  `vangers.content.types.content_hash()`/`sim_hash()`.
