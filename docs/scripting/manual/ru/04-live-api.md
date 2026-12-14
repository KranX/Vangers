# 04. Live API: `vangers.world`

`vangers.world` — Lua-лицо live-моста. Он публикует снапшоты запущенного мира
`uvsVanger` и ограниченную очередь команд, применяющую проверенные изменения
после фазы скриптов.

Мост экспериментальный. Он предназначен для наблюдения, автоматизации
торговли предметами/мехами, управления стадией банча, приказов движения,
автоматизации устройств/оружия и lua-контента; это не полная замена
геймплею.

## 1. Включение и жизненный цикл

### 1.1 Режимы

Скриптинг включён по умолчанию. Флаги выбирают другой режим:

```sh
./vangers                     # по умолчанию: on
./vangers --scripting=shadow
./vangers --scripting=off
```

| Режим | Скрипты | Команды |
| --- | --- | --- |
| `off` | нет | нет; таблицы `vangers.world` нет |
| `shadow` | да | проверяются, отклоняются с ошибкой shadow-режима, не применяются |
| `on` | да | да |

Эквиваленты через окружение:

| Переменная | Значение | По умолчанию |
| --- | --- | --- |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | `on` |
| `VANGERS_SCRIPTING_DOMAINS` | домены команд/модулей через запятую | все |
| `VANGERS_LIVE_SCRIPTING` | legacy-переключатель; непустое значение = `on`, если `VANGERS_SCRIPTING_MODE` не задан | не задан |
| `VANGERS_LIVE_SCRIPT_ROOT` | каталог с `live/init.lua` | автоопределение (`scripts`, `../../scripts`, каталог exe) |
| `VANGERS_LIVE_DATA_ROOT` | каталог с `.prm` | автоопределение (рабочий каталог, `data`, `vangers/bin`, каталог exe) |
| `VANGERS_EXT_TYPES` | `on` публикует типы и загружает паки; `off` сохраняет legacy-форму save | `on` |
| `VANGERS_UI_RENDERER` | `on`/`off` layout-рендер | `on` |

Флаги командной строки перекрывают окружение.

Если заданный или обнаруженный data root непуст, но загрузка падает,
инициализация проваливается и мост отключается. Частичный набор данных не
используется.

### 1.2 Домены команд

`--script-domain` (или `VANGERS_SCRIPTING_DOMAINS`) гейтит категории команд и
геймплейные модули. Пустой список включает все домены.

| Домен | Команды |
| --- | --- |
| `items` | `add_item`, `remove_item`, `drop_item`, `attach_device`, `detach_device`, `use_item`, `fire_weapon`, `reload_weapon`, `set_weapon_mode` |
| `trade` | `buy`, `sell`, `buy_mech`, `sell_mech`, `restock_item`, `assort_item`, `restock_mech`, `set_stage` |
| `movement` | `move`, `enter_town`, `travel`, `teleport` |
| `universe` | `universe_enter_town`, `universe_travel` |
| `resources` | `set_energy`, `set_oxygen` |
| `objects` | `spawn_object`, `despawn_object`, `spawn_lua`, `despawn_lua` |
| `effects` | `spawn_effect`, `despawn_effect` |

Команда вне включённых доменов отклоняется при отправке с
`script domain is disabled: <name>`; в очередь она не попадает.

Тот же список гейтит `live/modules.toml`. Модуль загружается, если его
необязательный `domains` пуст или пересекается с включённым списком. Теги
модулей могут быть шире доменов команд (`ai`, `ui`, `dialogs`, `session`,
`player`, `network`).

### 1.3 Entry point и план модулей

Мост загружает:

```text
<root>/live/init.lua
<root>/live/modules.toml   (необязательно)
<root>/mods/*/mod.toml     (необязательные стартовые моды)
```

План проверяется до выполнения модулей. Отсутствующий план оставляет поведение
только с `live/init.lua`; кривой план отключает мост; упавший модуль
кэшируется и не останавливает остальные.

`vangers.world` регистрируется до выполнения `live/init.lua`, но первые
снапшоты актёров/магазина появляются только на первом live-тике. Код
инициализации должен регистрировать события и таймеры; он не должен считать,
что актёры уже есть.

`vangers.world.reload()` запрашивает перезагрузку на границе следующего тика;
см. главу 01.

### 1.4 Источник тиков и политика ошибок

`uvsLiveScriptingTick(frame)` вызывается из `GameQuantRTO::Quant`, пока игра
работает и либо нет глубокой паузы, либо идёт сетевая сессия. `frame` — счётчик
кадров, не миллисекунды. Глубокая пауза вне сети приостанавливает вызов; после
возобновления тик прыгает вперёд. Сетевая игра продолжает тикать, чтобы
read-only скрипты работали, но мутирующие команды отклоняются.

- Ошибка инициализации: лог один раз, скриптинг отключается на процесс.
- Ошибка события/таймера в `Tick`: лог, уничтожение сессии, отключение.
- Отклонённая команда: результат записывается, лог не более 20 отказов на
  процесс, сессия продолжается.
- Дубли actor id или другая ошибка снапшота: ошибка тика, отключение сессии.

Перезапуска и retry нет.

## 2. Тики и события

Для каждого live-тика:

```text
собрать снапшоты из ETail + Gamer
  -> сопоставить uvsVanger* стабильным uint32 id
  -> построить core::ActorState
  -> собрать снапшот магазина
  -> LiveScriptSession::SetActors / SetShop
  -> UpdateTimers(tick)
  -> pre_tick
  -> entity.tick для каждого actor id по возрастанию
  -> world.tick
  -> post_tick
  -> применить очередь через live sink
  -> продвинуть multi-world маршруты
  -> опубликовать результаты команд и типизированные события
```

Следствия:

- все callback-и видят один снапшот тика;
- команды из любого события применяются только после `post_tick`;
- команда не может изменить состояние посреди рассылки;
- `vangers.world.tick()` возвращает текущий тик во время событий;
- `vangers.world.command.results()` во время тика возвращает результаты
  предыдущего тика;
- команда `travel` применяется один раз, но маршрут может продолжаться
  несколько тиков;
- актёры перебираются по возрастанию id (`std::map<uint32_t, ActorState>`), а
  не в порядке `ETail`.

Live `entity.tick` всегда имеет `generation = 1` и `entity.index == actor id`.
Используйте `vangers.world.get(id)`.

## 3. Снапшоты актёров

### 3.1 Коллекция

Мост собирает каждый `uvsVanger` из `ETail` плюс `Gamer`, если его там нет.
Дубли указателей удаляются. Каждый указатель получает монотонный `uint32` id из
локального для процесса счётчика:

- id начинаются с `1`;
- id не переиспользуется после исчезновения объекта (до переполнения);
- карты pointer-to-id и id-to-pointer только в C++;
- id локальны для процесса и не сохраняются.

Функции:

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `vangers.world.get(id)` | table или `nil` | свежий снапшот актёра |
| `vangers.world.actors()` | array | все актёры по возрастанию id |
| `vangers.world.find(filter)` | array | отфильтрованные актёры по возрастанию id |
| `vangers.world.player()` | table или `nil` | первый актёр с `kind == "player"` |
| `vangers.world.neighbors(id, radius)` | array или `nil` | актёры того же мира в радиусе |
| `vangers.world.tick()` | integer | текущий тик |
| `vangers.world.state_hash()` | 16-символьный hex | диагностический хеш replay |
| `vangers.world.reload()` | `true` | запросить reload на границе тика |

Поля фильтра `find`:

- `kind`, `world`, `town` — точное совпадение строк;
- `x`, `y`, `radius` — все три вместе, евклидово расстояние;
- `limit` — неотрицательное целое.

Неизвестные ключи, неполный радиус и отрицательный limit — ошибки. Результаты
идут по возрастанию id.

`neighbors(id, radius)` исключает источник, сортирует по расстоянию, затем по
id, и добавляет поле `distance` (`floor(sqrt(dx*dx + dy*dy))`). Неизвестный
источник — `nil`; отрицательный радиус — ошибка.

`state_hash()` покрывает тик, актёров, магазин, результаты последних команд,
данные `vangers.save` и состояния потоков RNG. Это диагностика replay, не
геймплейный ввод. Вызывайте в контрольных точках.

### 3.2 Поля актёра

```lua
local actor = vangers.world.actors()[1] -- или vangers.world.get(id)
-- {
--   id, name, kind, world, town, x, y, angle,
--   armor, max_armor, has_unit,
--   energy, max_energy, oxygen, max_oxygen, volume, max_volume,
--   mech_type, credits, inventory, items
-- }
```

| Поле | Тип | Источник |
| --- | --- | --- |
| `id` | integer | стабильный live actor id |
| `name` | string | имя типа меха или `"vanger"`, если мех неизвестен |
| `kind` | string | `"player"` для `Gamer`, иначе `"vanger"` |
| `world` | string | текущий `uvsWorld`, пусто если нет |
| `town` | string | текущий эскейв/спот, пусто если нет |
| `x` | integer | `uvsVanger::pos_x` |
| `y` | integer | `uvsVanger::pos_y` |
| `angle` | integer | направление юнита, `0..4095` (1/4096 оборота); `0` без юнита |
| `armor` | integer | текущая броня активного юнита |
| `max_armor` | integer | максимум брони |
| `has_unit` | boolean | есть ли живой `VangerUnit` |
| `energy` | integer | текущая энергия |
| `max_energy` | integer | максимум энергии |
| `oxygen` | integer | текущий кислород |
| `max_oxygen` | integer | максимум кислорода |
| `volume` | integer | текущий объём груза |
| `max_volume` | integer | максимум объёма |
| `mech_type` | integer | текущий тип меха, `-1` если неизвестен |
| `credits` | integer | кредиты игрока; `0` для не-игроков |
| `inventory` | table | имя предмета -> число экземпляров |
| `items` | array | `{ name, param1, param2 }` на экземпляр |

Детали:

- броня, энергия, кислород и объём берутся из `ActionDispatcher`/`VangerUnit`,
  владеющего венгером. Мост сканирует `ActD` раз в тик.
- `has_unit = false`, если активного юнита нет (например, в городе). Текущие
  значения — `0`; максимумы могут приходить из таблицы мехов.
- `angle` — `VangerUnit::Angle` в legacy-единицах 1/4096 оборота; `0`, если
  `has_unit = false`.
- значения — сырые legacy-целые; броня и энергия используют fixed-point шкалу
  игры, а не отображаемые единицы.
- если юнит сообщает нулевой максимум, а тип меха известен, `max_armor`,
  `max_energy`, `max_oxygen` берутся из `uvsMechosTable[mech_type]`.
- `mech_type` обычно из `Pmechos`. При открытом магазине мех игрока берётся из
  `GGamerMechos` с декодированием конструктора, fallback — `lastMechos`.
- `credits` имеет смысл только для игрока.
- инвентарь считает **экземпляры**, не патроны, единицы товара или размер
  стека. Боезапас и подобные стеки несут размер партии в `param2`.
- неизвестные/битые типы предметов пропускаются, а не роняют мост.
- `items` сохраняет `param1`/`param2` каждого экземпляра; `inventory` сводит
  экземпляры к количествам.
- при открытом магазине инвентарь/предметы игрока берутся из подготовленного
  списка `GGamer` ActInt; вне магазина — из `Pitem`.
- снапшоты — копии. Изменение `actor.inventory` или `actor.items` не меняет
  игру.

## 4. Граф миров: `vangers.worlds`

`vangers.worlds` — read-only представление проверенного каталога базовых и
паковых миров.

| Функция | Возвращает | Описание |
| --- | --- | --- |
| `list()` | array | `{ name, x_power, y_power, main_town? }` в порядке каталога |
| `main_town(world)` | string или `nil` | первый эскейв мира |
| `passages(from?)` | array | `{ name, from, to, x, y }`, сортировка по имени; опциональный фильтр источника |
| `route(from, to)` | array или `nil` | путь по мирам BFS или `nil`, если неизвестно/нет связи |

Граф строится из `worlds.prm`, `passages.prm` и проверенных замен/добавлений
паков. Он не меняет `WorldTable`, legacy-компас и формат сохранений.

## 5. Снапшот магазина

```lua
local shop = vangers.world.shop()
-- {
--   open = true,
--   town = "Podish",
--   stage = 2,
--   revision = 3141592653,
--   items = {
--     { name = "RUBBOX", price = 120, sell_price = 45, param1 = 0, param2 = 1,
--       stock = 3 },
--   },
--   mechs = {
--     { name = "Sandoll", type = 19, price = 82251, sell_price = 9139,
--       variant = 0, param1 = 0, param2 = 0, current = false,
--       slot = 0, stock = 2 },
--   },
--   owned_mechs = {
--     { name = "OxidizeMonk", type = 0, price = 1, sell_price = 1,
--       variant = 0, param1 = 0, param2 = 0, current = true,
--       slot = 0, stock = 1 },
--   },
-- }
```

Магазин открыт, когда выполнены все условия:

- `Gamer` существует;
- `Gamer->Pitem` равен null;
- `GGamerMechos` не null;
- у текущего эскейва/спота есть `Pshop` с `locked != 0`.

Когда закрыт: `open = false`, `town` пуст, все три списка пусты.

Когда открыт:

- `town` — имя текущего эскейва/спота;
- `stage` — текущая стадия циклов банча (0, если недоступна);
- `items` отражает подготовленный список `GItem` ActInt;
- `mechs` отражает подготовленный `GMechos`;
- `owned_mechs` отражает подготовленный `GGamerMechos`; первая запись —
  текущая и имеет `current = true`;
- `price`/`sell_price` — финальные значения, уже вычисленные legacy-магазином,
  а не базовые `.prm`;
- `param1`/`param2` — подготовленные параметры;
- `stock` — число подготовленных записей с этим именем; список остаётся
  поэкземплярным, поэтому значение повторяется на каждой совпадающей записи;
- `slot` — 0-based позиция в `items`, `mechs` или `owned_mechs`;
- `revision` — стабильный 32-битный хеш стадии, списков предметов и мехов.
  Меняется при script-сделке или ручном перетаскивании;
- `type` — сырой подготовленный ActInt-тип меха. Варианты конструктора
  упакованы как `first_constr + (base << 2) + variant`; `variant` — младшие два
  бита, имя — базовое имя из `car.prm`.

Подготовленный список — источник транзакций для `buy`, `sell`, `restock_item`,
`assort_item`, `buy_mech`, `sell_mech`, `restock_mech`. Каждая команда заново
проверяет текущие списки при применении и никогда не использует цены из
снапшота. Перечитайте снапшот или сравните `revision` перед постановкой;
отклонённая команда авторитетна.

## 6. API команд

### 6.1 Функции

```lua
local ok, err = vangers.world.command.add_item(actor_id, item, count)
local ok, err = vangers.world.command.remove_item(actor_id, item, count)
local ok, err = vangers.world.command.drop_item(actor_id, item, count)
local ok, err = vangers.world.command.attach_device(actor_id, item, slot)
local ok, err = vangers.world.command.detach_device(actor_id, item)
local ok, err = vangers.world.command.use_item(actor_id, item)
local ok, err = vangers.world.command.fire_weapon(actor_id, slot)
local ok, err = vangers.world.command.reload_weapon(actor_id, slot)
local ok, err = vangers.world.command.set_weapon_mode(actor_id, slot, mode)
local ok, err = vangers.world.command.buy(actor_id, item, count)
local ok, err = vangers.world.command.sell(actor_id, item, count)
local ok, err = vangers.world.command.restock_item(actor_id, item, count)
local ok, err = vangers.world.command.assort_item(actor_id, item, count)
local ok, err = vangers.world.command.buy_mech(actor_id, mech)
local ok, err = vangers.world.command.sell_mech(actor_id, mech)
local ok, err = vangers.world.command.restock_mech(actor_id, mech, count)
local ok, err = vangers.world.command.set_stage(actor_id, stage)
local ok, err = vangers.world.command.set_energy(actor_id, value)
local ok, err = vangers.world.command.set_oxygen(actor_id, value)
local ok, err = vangers.world.command.move(actor_id, x, y)
local ok, err = vangers.world.command.enter_town(actor_id, town)
local ok, err = vangers.world.command.travel(actor_id, world)
local ok, err = vangers.world.command.universe_enter_town(actor_id, town)
local ok, err = vangers.world.command.universe_travel(actor_id, world)
local ok, err = vangers.world.command.spawn_object(type, x, y, z)
local ok, err = vangers.world.command.despawn_object(id)
local ok, err = vangers.world.command.spawn_effect(type, x, y, z)
local ok, err = vangers.world.command.despawn_effect(id)
local ok, err = vangers.world.command.spawn_lua(category, type, x, y, z)
local ok, err = vangers.world.command.despawn_lua(category, id)
```

Все возвращают:

- `true` — поставлено в очередь;
- `false, error` — отклонено сразу и не поставлено.

Поставленная команда ещё не применена. Результат появится в
`vangers.world.command.results()` на следующем тике.

### 6.2 Проверки при постановке

Не более **64 ожидающих команд на тик**.

| Проверка | Правило |
| --- | --- |
| actor id | целое `0..2^32-1`, присутствует в снапшоте |
| имя предмета | непустое, до 64 байт |
| количество | целое `1..100` |
| имя меха | непустое, до 64 байт |
| стадия | целое `0..15` |
| x/y движения | целые `-1 000 000..1 000 000` |
| цель | непустое имя города/мира, до 64 байт |
| размер очереди | меньше 64 |
| домен | категория команды включена |
| Lua-тип | непустой, до 96 байт |
| lua-координаты | `-1 000 000..1 000 000` |

Проверка при постановке не знает, существует ли предмет/мех/город/мир, есть
ли у актёра юнит, хватает ли запаса/кредитов и открыт ли магазин. Это
проверяется при применении.

### 6.3 Порядок применения

Команды применяются в порядке отправки после `post_tick`. Каждая проверяется и
применяется атомарно live-приёмником. Отклонённая команда не откатывает
предыдущие и не останавливает следующие.

### 6.4 Результаты

`vangers.world.command.results()` возвращает свежий 1-based массив результатов
предыдущего тика:

```lua
{
	{
		type = "buy",
		actor_id = 1,
		item = "RUBBOX",
		mech = "",
		count = 1,
		x = 0,
		y = 0,
		slot = 0,
		category = "",
		target = "",
		applied = true,
		error = "",
	},
}
```

| Поле | Тип | Значение |
| --- | --- | --- |
| `type` | string | имя команды |
| `actor_id` | integer | целевой актёр |
| `item` | string | предмет; пусто для не-предметных |
| `mech` | string | мех; пусто для не-меховых |
| `count` | integer | количество, стадия или ресурс |
| `x`, `y` | integer | координаты move/spawn |
| `slot` | integer | слот устройства/оружия |
| `category` | string | lua-категория |
| `target` | string | цель/тип |
| `applied` | boolean | приняла ли команда |
| `error` | string | пусто при успехе, диагностика при ошибке |

`results()` **не** содержит `z` и `id` созданного объекта. Событие
`command.result` несёт полный payload, включая `z` и `id` для успешного
lua-спавна. Если нужен id, подпишитесь на `command.result`.

Массив заменяется в начале каждой фазы применения. До первого тика он пуст.

## 7. Справочник команд

### 7.1 `add_item`

```lua
vangers.world.command.add_item(actor_id, item, count)
```

Проверки применения:

- мутации разрешены (не сетевая игра);
- актёр существует;
- если актёр — игрок и магазин открыт, отказ (инвентарь живёт в
  подготовленном `GGamer`);
- `uvsItemTable` загружена и имя предмета соответствует валидному типу;
- у актёра есть валидный мех;
- размер слота `0..3`;
- коробка меха принимает ещё `count` экземпляров. Ёмкость проверяется по всем
  четырём классам, свободное место меньших слотов перетекает в большие.

При успехе создаются `count` новых `uvsItem` с параметрами по умолчанию.

### 7.2 `remove_item`

```lua
vangers.world.command.remove_item(actor_id, item, count)
```

Те же проверки при постановке. При применении: мутации разрешены, актёр есть,
магазин игрока закрыт, предмет известен, актёр владеет минимум `count`
экземплярами. Удаляются первые `count` совпадающих экземпляров в порядке
списка. Параметры конкретного экземпляра выбрать нельзя.

### 7.3 `drop_item`

```lua
vangers.world.command.drop_item(actor_id, item, count)
```

При применении: мутации разрешены, магазин игрока закрыт, предмет известен,
актёр владеет `count`, есть живой `VangerUnit` (не в городе/не off-screen). При
успехе создаются `count` мировых устройств в позиции юнита с `param1`/`param2`
предмета, экземпляры удаляются.

### 7.4 `attach_device`

```lua
vangers.world.command.attach_device(actor_id, item, slot)
```

Проверки при постановке: актёр есть, имя предмета `1..64`, слот `0..15`.

При применении: мутации разрешены, магазин игрока закрыт, предмет известен,
живой юнит есть, актёр владеет предметом, `addDevice` принимает его как
устройство. При успехе предмет прикрепляется к юниту и удаляется из инвентаря.
Физическое lua-устройство очищает id в store; предмет инвентаря становится
источником сохранения.

### 7.5 `detach_device`

```lua
vangers.world.command.detach_device(actor_id, item)
```

При применении: мутации разрешены, магазин игрока закрыт, живой юнит есть, у
юнита есть это устройство. При успехе выполняются `CheckOutDevice`/`DeviceOut`,
устройство возвращается в мир в позиции юнита.

### 7.6 `use_item`

```lua
vangers.world.command.use_item(actor_id, item)
```

Сейчас из инвентаря используется только `GLUEK`. При применении: мутации
разрешены, магазин игрока закрыт, предмет известен, живой юнит есть, актёр
владеет им. При успехе выполняется `RestoreGluekArmor()`, один экземпляр
расходуется.

### 7.7 `fire_weapon` / `reload_weapon` / `set_weapon_mode`

```lua
vangers.world.command.fire_weapon(actor_id, slot)
vangers.world.command.reload_weapon(actor_id, slot)
vangers.world.command.set_weapon_mode(actor_id, slot, mode)
```

Проверки при постановке: актёр есть, слот `0..15`, режим `0` или `1`.

При применении: мутации разрешены, магазин игрока закрыт, живой юнит есть,
слот оружия занят. `fire_weapon` вызывает `GunSlot::Fire()`. `reload_weapon`
принимается только при пустом магазине (`data1 == 0`) и вызывает `Fire()` для
запуска перезарядки. `set_weapon_mode` ставит `ControlFlag` в `0`/`1`.

### 7.8 `buy`

```lua
vangers.world.command.buy(actor_id, item, count)
```

При применении: мутации разрешены; актёр — игрок; магазин открыт; предмет
известен; у игрока валидный мех; в подготовленном `GItem` минимум `count`
совпадающих записей; в подготовленном `GGamer` есть место в коробке меха; у
каждой записи `price > 0`; сумма не более 2 000 000 000; кредитов хватает.

При успехе записи переходят из `GItem` в `GGamer`, кредиты списываются,
финальные цена/параметры сохраняются.

### 7.9 `sell`

```lua
vangers.world.command.sell(actor_id, item, count)
```

При применении: мутации разрешены; игрок; магазин открыт; предмет известен; в
`GGamer` минимум `count` совпадающих записей; у каждой `sell_price >= 0`;
сумма не более 2 000 000 000; итоговые кредиты в `0..2 000 000 000`.

При успехе записи переходят из `GGamer` в `GItem`, кредиты растут. Проверки
ёмкости при продаже нет.

### 7.10 `restock_item`

```lua
vangers.world.command.restock_item(actor_id, item, count)
```

При применении: мутации разрешены; игрок; магазин открыт; предмет известен; в
подготовленном `GItem` уже есть минимум одна совпадающая запись (команда не
создаёт новый ассортимент); суммарный запас после команды не более 1000.

При успехе добавляются `count` подготовленных записей с типом, ценой, ценой
продажи и `param1`/`param2` исходной записи.

### 7.11 `assort_item`

```lua
vangers.world.command.assort_item(actor_id, item, count)
```

При применении: мутации разрешены; игрок; магазин открыт; предмет известен и в
таблице цен магазина есть положительные buy и sell; суммарный запас после
команды не более 1000.

При успехе добавляются `count` записей, даже если ассортимент их не предлагал.
Цены используют ту же формулу по статусу, что и legacy prepare, включая `cq`/`mq`
текущей стадии банча, коэффициент товаров и single-player dominance. Параметры
берутся из `item.prm`.

GOODS-записи живут только в сессии: legacy close-path перегенерирует их через
`add_goods_to_shop` и не сохраняет. Остальные статусы записываются в постоянный
`Pitem` магазина при закрытии, поэтому следующий визит предложит предмет через
обычный prepare.

### 7.12 `restock_mech`

```lua
vangers.world.command.restock_mech(actor_id, mech, count)
```

При применении: мутации разрешены; игрок; магазин открыт; в `GMechos` есть
запись с нужным декодированным базовым именем; суммарный запас после команды не
более 1000.

При успехе добавляются `count` записей с тем же ActInt-типом, ценой, ценой
продажи и параметрами.

### 7.13 `buy_mech`

```lua
vangers.world.command.buy_mech(actor_id, mech)
```

При применении: мутации разрешены; игрок; магазин открыт; в `GMechos` есть
запись с совпадающим декодированным именем; в `GGamerMechos` не более одной
записи; цена записи `> 0`; кредитов хватает.

При успехе запись переходит из `GMechos` в `GGamerMechos` и становится текущей.
Существующий текущий мех возвращается в `GMechos` без возврата кредитов, как в
legacy `aciBuyItem`. Реальная замена `Pmechos` происходит при закрытии
магазина.

### 7.14 `sell_mech`

```lua
vangers.world.command.sell_mech(actor_id, mech)
```

При применении: мутации разрешены; игрок; магазин открыт; в `GGamerMechos`
ровно одна запись с совпадающим декодированным именем; `sell_price >= 0`;
итоговые кредиты в `0..2 000 000 000`; существует бесплатная raffa-замена.

При успехе текущий мех переходит в `GMechos`, игрок получает кредиты, а
бесплатная raffa (`price = sell_price = 1`) становится текущей, сохраняя
`param1`/`param2` проданной записи.

### 7.15 `set_stage`

```lua
vangers.world.command.set_stage(actor_id, stage)
```

При постановке: актёр есть, стадия `0..15`.

При применении: мутации разрешены; магазин закрыт глобально; актёр в
эскейве/споте с валидным банчем; у банча `cycleN > 0`; `0 <= stage < cycleN`.

При успехе меняется `uvsBunch::currentStage`. Если банч — первый эскейв-банч
текущего мира игрока, обновляется и `uvsCurrentCycle`.

`set_stage` отклоняется при открытом магазине, потому что подготовленные списки
устареют.

### 7.16 `set_energy` / `set_oxygen`

```lua
vangers.world.command.set_energy(actor_id, value)
vangers.world.command.set_oxygen(actor_id, value)
```

При постановке: актёр есть, значение `0..1 000 000`.

При применении: мутации разрешены; у актёра есть живой подключённый
`VangerUnit`.

При успехе `VangerUnit::Energy` или `VangerUnit::OxigenResource` ставится и
ограничивается максимумом юнита. Значение выше максимума — не ошибка; юнит
получает максимум. Следующий снапшот и обычное HUD-обновление публикуют
ограниченное значение. Актёры в городе/off-screen отклоняются.

### 7.17 `move`

```lua
vangers.world.command.move(actor_id, x, y)
```

При постановке: актёр есть, координаты `-1 000 000..1 000 000`.

При применении: мутации разрешены; актёр есть; магазин игрока закрыт; у актёра
есть живой `VangerUnit` в текущем мире (обычный `ExternalMode`); юнит не
отключается.

При успехе команда отменяет ожидающий travel/cross-world enter и заменяет
AI find resolves целью `UNIT_ORDER_VECTOR`. Юнит летит туда; `pos_x`/`pos_y` не
пишутся слоем скриптов. Для игрока pilot-флаг включается на время приказа и
восстанавливается при завершении vector resolve.

### 7.18 `enter_town`

```lua
vangers.world.command.enter_town(actor_id, town)
```

При применении: мутации разрешены; актёр есть; магазин игрока закрыт; город
известен; если уже пристыкован — успех no-op; город в текущем мире требует
живой юнит; город в другом мире требует живой юнит и живой маршрут проходов,
запускает travel-запрос и входит в город после прибытия.

Вход в том же мире добавляет цель `UNIT_ORDER_ENTER` к живому entry center
города. Фактическую стыковку выполняет обычный сенсорный переход. Cross-world
запрос продвигается раз в live-тик. Для игрока pilot-флаг включён до стыковки,
затем восстанавливается.

### 7.19 `travel`

```lua
vangers.world.command.travel(actor_id, world)
```

При применении: мутации разрешены; актёр есть; магазин игрока закрыт; мир
известен; актёр не пристыкован в городе; есть живой `VangerUnit`; есть живой
маршрут проходов из текущего мира.

При успехе добавляется цель `UNIT_ORDER_PASSAGE` для следующего плеча. Если
целевой мир текущий — no-op. Multi-world маршруты продвигает
`LiveOrderController::Advance()` после каждой смены мира. `applied` означает,
что принято первое плечо, а не что актёр прибыл.

### 7.20 `universe_enter_town`

```lua
vangers.world.command.universe_enter_town(actor_id, town)
```

Fallback для off-screen NPC. При применении: мутации разрешены; актёр не игрок;
нет живого юнита; есть мир, мех и список приказов; актёр спит или пристыкован;
город известен; есть направленный маршрут проходов.

При успехе legacy-список приказов `uvsVanger` получает те же приказы движения,
что `goNewEscave`/`go_from_spot`. Обычный universe-код ведёт маршрут по одному
миру и стыкуется в конкретном эскейве/споте. Если город уже текущий — no-op.

### 7.21 `universe_travel`

```lua
vangers.world.command.universe_travel(actor_id, world)
```

При применении: мутации разрешены; актёр не игрок; нет живого юнита; есть мир,
мех и список приказов; актёр спит или пристыкован; целевой мир известен и имеет
живой эскейв; есть направленный маршрут.

При успехе список приказов получает приказы проходов и финальный `GO_ESCAVE`.
Обычный universe-код ведёт маршрут и стыкуется в первом эскейве целевого мира.
Скрипт не пишет `Pworld`, `pos_x`/`pos_y` и `status`.

### 7.22 `spawn_object` / `despawn_object`

```lua
vangers.world.command.spawn_object(type, x, y, z)
vangers.world.command.despawn_object(id)
```

- Требуется закрытый реестр типов и lua-runtime объектов.
- Тип должен существовать в категории `object` и иметь
  зарегистрированный behavior.
- `x`/`y`/`z` — целые Lua-числа в `-1 000 000..1 000 000`; `z` по умолчанию 0.
  Для вычисляемых позиций используйте `math.floor`.
- Тип с `model` (имя из `game.lst`) создаёт отрисовываемый legacy-объект в
  текущем мире. Без `model` остаётся headless-записью store.
- Событие `command.result` несёт `id` при успехе; `results()` его не содержит.
- Despawn принимает неизвестный физический id, чтобы загрузка сохранения могла
  очистить устаревшее состояние.

### 7.23 `spawn_effect` / `despawn_effect`

```lua
vangers.world.command.spawn_effect(type, x, y, z)
vangers.world.command.despawn_effect(id)
```

- Требуется lua-runtime эффектов и зарегистрированный behavior.
- Тип должен существовать в категории `effect`.
- Если у записи `[[effects]]` есть `effect_id`, live effect sink проигрывает
  частицы в позиции спавна.
- Lua-эффекты транзиентны и не сохраняются в live-состоянии.
- Despawn удаляет запись store; частицы задним числом не останавливаются.

### 7.24 `spawn_lua` / `despawn_lua`

```lua
vangers.world.command.spawn_lua(category, type, x, y, z)
vangers.world.command.despawn_lua(category, id)
```

- `category` — `sensor`, `engine`, `bullet` или `device`.
- Требуется соответствующий lua-runtime и capability `object.spawn` для
  типов модов.
- Координаты — целые Lua-числа в `-1 000 000..1 000 000`; для вычисляемых
  позиций используйте `math.floor`.
- Событие `command.result` несёт `id` при успехе; `results()` его не содержит.
- Физическое поведение категорий — в главе 05.

### 7.25 `teleport`

```lua
vangers.world.command.teleport(actor_id, town)
```

- Только игрок. У актёра должен быть живой `VangerUnit` в обычном external-
  режиме.
- Телепортирует напрямую в загруженный эскейв или спот. Цель в другом мире
  достигается через legacy-переход `GO_NEW_WORLD`: броня и энергия
  сохраняются, а UI прибытия открывается, когда новый мир готов.
- Цель должна быть загруженным эскейвом/спотом с загруженным магазином.
- Телепорт в том же мире сразу открывает обычный UI прибытия
  (`ESCAVE_ARRIVAL`/`SPOT_ARRIVAL`), поэтому игрок оказывается внутри города,
  а не на карте мира.
- Кросс-мировой телепорт асинхронный: `results()` сообщает `applied`, когда
  переход принят, а UI появляется после смены мира.
- Отклоняется в сетевой игре, при открытом магазине и если юнит уже входит в
  город/проход.

## 8. Приказы движения и путешествий

`move`, `enter_town` и `travel` используют те же AI find resolves и сенсоры,
что обычные взаимодействия с компасом/городом/проходом. `teleport` — явное
исключение: это прямой переход только для игрока, который может сменить
текущий мир через `GO_NEW_WORLD`. Остальные команды движения никогда не
телепортируют актёра и не назначают позицию.

| Команда | Resolve | Прибытие |
| --- | --- | --- |
| `move` | `UNIT_ORDER_VECTOR` | AI достигает точки; перехода нет |
| `enter_town` | `UNIT_ORDER_ENTER` | сенсор эскейва/спота выполняет стыковку |
| `travel` | `UNIT_ORDER_PASSAGE` | сенсор прохода выполняет прыжок; следующее плечо после смены мира |
| `teleport` | прямой переход игрока | обычный UI прибытия; кросс-мир через `GO_NEW_WORLD` |
| `universe_enter_town` | `uvsVanger::orderT` | обычное universe-движение/стыковка |
| `universe_travel` | `uvsVanger::orderT` | обычное universe-движение/проход |

Следствия:

- только актёры с живым `VangerUnit` получают `move`/`enter_town`/`travel`;
  `teleport` дополнительно требует игрока и загруженный магазин цели;
- `universe_enter_town`/`universe_travel` требуют противоположного состояния:
  нет живого юнита, сон/стыковка, не игрок;
- для игрока приказ временно включает pilot-флаг (`SOBJ_AUTOMAT`), чтобы
  `VangerUnit::TargetAnalysis` обработал AI resolve; прежний флаг
  восстанавливается при завершении, замене или отмене;
- ручное управление или pilot-устройство сбрасывает флаг, отменяя ожидающий
  приказ и возвращая управление игроку;
- `move` и `enter_town` в том же мире отменяют ожидающий travel; новый `travel`
  заменяет предыдущий;
- travel, cross-world `enter_town` и cross-world `teleport` держат небольшую
  транзиентную запись маршрута/прибытия по live actor id; она не сохраняется;
- пока script-приказ активен для игрока, мост ставит приватную compass vector
  target, чтобы `GamerOrderInit()` не возобновил устаревшую цель;
- запись маршрута удаляется при исчезновении актёра, рестарте сессии, начале
  сетевой игры или новой команде движения;
- universe-приказы NPC живут в legacy-списке `uvsVanger::orderT` и
  продвигаются самой игрой.

## 9. Сеть

Каждая мутирующая команда отклоняется, когда игра сообщает `NetworkON`. Это
предотвращает рассинхронизацию локального состояния. Read-only снапшоты,
события, таймеры, RNG и `vangers.save` остаются доступными.

Это правило относится к локальной очереди `vangers.world.command`. Моды для
мультиплеера используют отдельный канал реплицируемых сущностей
(`vangers.net`) и хуки режима, описанные в
[главе 10](10-multiplayer.md); это поддерживаемый способ менять сетевое
состояние игры.

Проверка выполняется при применении. Команда может быть поставлена в локальной
игре и отклонена, если до фазы применения началась сетевая сессия.

## 10. Сохранения

Сохранение игры добавляет необязательный блок `VLS1` версии 1/2 в конец потока.
В нём:

- сериализованный `vangers.save` (`VSS1`);
- состояния современных и legacy-потоков RNG (`VRS1`);
- именованные расписания/подписки (`VTS1`);
- метаданные replay (`VRM1`: версия API, хеш исходников, тик);
- снапшот магазина (внутренняя секция);
- store Lua-объектов (`VSO1`/`VSO2` плюс `VSM1` для всех категорий);
- необязательное физическое состояние драйверов (`VPH1` с `VSE1` для
  движков);
- необязательный type-aware заголовок (`VSH1`) с хешами каталога и списком
  content-паков.

После live-блока добавляется фиксированный футер `VSP1` с хешами каталога и
паков. Старые сохранения без необязательных секций загружаются нормально.

При загрузке мост удаляет текущую VM, карты указателей/id и ожидающие приказы;
на следующем live-тике создаётся свежая сессия, загружаются `live/init.lua` и
включённый план, затем применяются сохранённый реестр, RNG и именованные
runtime-состояния. Это избегает устаревших Lua-замыканий и восстанавливает
расписания именованных таймеров.

Ожидающие команды, результаты, actor id, списки магазина и записи маршрутов
транзиентны и не сохраняются. Подписки и таймеры пересоздаются модулями.
`vangers.content.data` регистрируется только при обнаруженном или заданном data root.
`vangers.world` в live-сессии не регистрируется.

## 11. Хуки табутасков

`vangers.tabutask` доступен при включённых ext types (по умолчанию). Он
предоставляет legacy-драйвер табутасков как ограниченный реестр Lua-хуков.

```lua
vangers.tabutask.on("resolve", "base:tabutask/kill", function(task)
	-- task.id, work, work_name, work_id, target, target_id,
	-- status, cycle, luck, param, world
	-- task.real[], task.required[]
	-- task.resolution ("good"/"bad"/nil), task.resolution_value (1/-1/0)
end)

vangers.tabutask.condition("base:tabutask/deliver", function(task)
	return task.real[1] >= task.required[1]
end)

for _, task in ipairs(vangers.tabutask.active()) do
	print(task.id, task.work, task.target)
end
```

События: `activate`, `resolve`, `erase`, `cycle`. Work может быть `*` или
каноническим `base:tabutask/<name>` / паковым
`mod:tabutask_work/<name>`. Условия выполняются для активных задач раз в
live-тик, не более 32 Lua-вызовов за тик и 64 зарегистрированных обработчиков.
Условие, вернувшее `true`, разрешает задачу через обычный GOOD-путь. Вызовы
хуков бюджетируются, очищаются при hot reload, никогда не применяются в shadow-
режиме, а регистрация требует включённых ext types (по умолчанию;
`--ext-types=off` отключает их).

## 12. Мост текста

`dgFile::load` спрашивает `core::CurrentTextBridge()` для `.text`-блобов.
Live-мост отдаёт их из каталогов `vangers.content.text`, зарегистрированных через
`vangers.live.text.add(catalog)`; отсутствующий ключ или сломанный каталог
приводит к fallback на исходный файл `data/*.text`. Это сохраняет legacy CP866
файлы валидными, а контент-паки могут поставлять UTF-8/room-level текст.

## 13. Лимиты и производительность

- 64 ожидающих команды на тик.
- Имена предметов/мехов до 64 байт.
- Количества `1..100` на предметную команду и `restock_mech`;
  restock/assort держит суммарный запас не выше 1000.
- Стадия `0..15` при постановке.
- Ресурсы `0..1 000 000` при постановке; приёмник ограничивает максимумом юнита.
- Координаты move `-1 000 000..1 000 000`.
- Маршруты travel продвигаются раз в live-тик; multi-world путешествие занимает
  несколько тиков плюс время прохода.
- Команды движения требуют живой `VangerUnit`; off-screen NPC используют
  universe-команды.
- Universe-приказы NPC не поддерживают `move`, произвольные waypoint-ы и
  AI-решения; legacy-очередь спящих NPC хранит цели «город/спот/мир».
- Перебор актёров/инвентаря идёт в игровом потоке и не оптимизирован под тысячи
  актёров.
- Каждая команда — одна запись очереди; `core/commands` передаёт одну
  host-команду на запись.
- Мост логирует не более 20 отклонённых команд за процесс.
- Снапшоты пересобираются каждый тик; не храните их как живое состояние.

## 14. Частые шаблоны

### Снапшот игрока каждый тик

```lua
vangers.events.on("world.tick", function(ev)
	local player = vangers.world.player()
	if player then
		vangers.log("tick", ev.tick, player.world, player.town,
			player.credits, player.armor, player.energy)
	end
end)
```

### Покупка только при открытом магазине

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.world.shop()
	if not shop.open then
		return
	end
	local player = vangers.world.player()
	if not player then
		return
	end
	local ok, err = vangers.world.command.buy(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("buy queue failed", err)
	end
end)
```

### Чтение результатов предыдущего тика

```lua
vangers.events.on("world.tick", function()
	for _, result in ipairs(vangers.world.command.results()) do
		if not result.applied then
			vangers.log("rejected", result.type, result.actor_id, result.error)
		end
	end
end)
```

### Спавн Lua-объекта

```lua
local player = vangers.world.player()
if player then
	local ok, err = vangers.world.command.spawn_object(
		"example:beacon", player.x + 100, player.y, 0)
	vangers.log("spawn", ok, err)
end
```

Id появится в следующем событии `command.result` (не в `results()`):

```lua
vangers.events.on("command.result", function(ev)
	if ev.type == "spawn_object" and ev.applied then
		vangers.log("object id", ev.id)
	end
end)
```

## 15. Ограничения

- скалярный мост решений покрывает перечисленные функции правил, а не каждую
  ветку C++ в этих доменах;
- игровой FX-приёмник поддерживает `effect` с `effect_id`; deform/crater и
  неизвестные аудио-имена отбрасываются;
- live-команды покрывают add/remove/drop предметов, торговлю предметами/мехами,
  стадию банча, движение/путешествия, устройства, оружие и ресурсы; движение
  работает только для актёров с живым `VangerUnit`;
- universe-приказы NPC поддерживают только путешествие и вход в город;
- `travel` сообщает `applied`, когда принято первое плечо прохода;
- торговые команды требуют открытого экрана магазина, потому что именно там
  legacy-код вычисляет финальные цены и готовит списки ActInt;
- `buy_mech` возвращает текущий мех без возврата кредитов; `sell_mech` продаёт
  текущий мех и ставит бесплатную raffa-замену;
- покупка/продажа меха меняет подготовленные списки; реальная замена `Pmechos`
  происходит при закрытии магазина;
- актёры без активного юнита сообщают `has_unit = false` и нулевые текущие
  значения;
- `state_hash` покрывает live-мост, а не физику, ландшафт, AI-юниты и сеть;
- ожидающие команды, маршруты и время следующего срабатывания таймеров не
  сохраняются;
- live-мост включается флагами/env, а не через меню настроек.
