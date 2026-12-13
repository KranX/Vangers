# Руководство по Lua и моддингу Vangers

Статус: описание текущей реализации. Руководство соответствует слою
скриптинга в репозитории (API версии `1`, Lua 5.4.8). Слой пока
экспериментальный, до версии 1.0: новые возможности могут появляться без
смены версии API, а удаления и изменения смысла функций повышают
`vangers.api_version`.

Это практическое руководство, ориентированное на задачи. Нормативная
спецификация уровня кода находится в
[`../../spec/README.md`](../../spec/README.md); при расхождениях побеждают
исходный код и спецификация.

## 1. Что покрывает руководство

- встроенный Lua-рантайм, песочницу, лимиты и правила загрузки;
- глобальный host-API `vangers` (`events`, `timer`, `rng`, `save`, `fx`,
  `audio`, `diagnostics`, `require`);
- read-only API игровых данных (`vangers.data`);
- закрытый реестр типов (`vangers.types`);
- live-мост к запущенной игре (`vangers.game`) и очередь проверенных команд;
- headless-симуляцию (`vangers.sim`) для тестов и инструментов;
- упаковку модов (`mod.toml`), стартовые content-паки (`[[items]]`,
  `[[mechs]]`, `[[worlds]]`, …), Lua-модули поведения и драйверы
  scripted-сущностей;
- мост layout-UI (`vangers.ui`) и каталоги текста;
- Lua-модули из `scripts/` и C++-мост принятия решений;
- форматы сохранений, лимиты, совместимость и диагностику проблем.

Руководство **не** описывает устаревшие диалекты `iscreen`/`actint`. Они
заморожены на время миграции. Оно также не описывает внутренности рендера,
физики, ландшафта, воспроизведения звука, ввода и сетевого транспорта — всё
это остаётся в C++.

## 2. Что умеет Lua

Lua — это слой геймплея и контента, а не замена движку. Практическая матрица
возможностей:

| Возможность | Доступна | Где |
| --- | --- | --- |
| Чтение игровых данных (предметы, мехи, миры, города, проходы, цены) | да, только чтение | `vangers.data` |
| Запрос закрытого каталога типов и хешей контента | да, по умолчанию при наличии data root (`--ext-types=off` отключает) | `vangers.types` |
| Наблюдение за тиками, сущностями и результатами команд | да | `vangers.events` |
| Реакция на клавиши клавиатуры/геймпада | да, буферизуется перед `pre_tick` | событие `input.key` |
| Телепорт игрока в загруженный город/спот, включая другой мир | да, только игрок | `vangers.game.command.teleport` |
| Отложенная и повторяющаяся логика | да | `vangers.timer` |
| Детерминированный случайный выбор | да | `vangers.rng` |
| Сохранение небольших значений между загрузками | да | `vangers.save` |
| Проверенные live-команды (предметы, торговля, движение, устройства, оружие, ресурсы) | да | `vangers.game.command` |
| Спавн/удаление scripted-объектов, эффектов, сенсоров, движков, пуль, устройств | да, по умолчанию при наличии data root и загруженных паков (`--ext-types=off` отключает) | `vangers.game.command.spawn_*` |
| Репликация состояния модов и сетевые режимы/side-моды | да, при совместимом сервере и одинаковых модах на всех клиентах | `vangers.net`, `vangers.mode` |
| Добавление предметов/мехов/миров/городов/проходов/сообщений/звуков/музыки/табутасков | да, стартовые паки | `mods/<name>/content/*.toml` |
| Добавление поведения для новых типов объектов | да | модуль `behavior` |
| Двери, циклические движки и лифты | да | `[[engines]]` + behavior |
| Свои товары и цены в магазине для data-only предметов | да | `[[items]] shop/price/sell_price` |
| Замена текстов, layout-ов и действий экранов | да, для портированных экранов | `scripts/ui/*` |
| Новые UI-экраны | частично; рендер и действия должны быть подключены в C++/Lua | `vangers.ui` |
| Детерминированные headless-сценарии | да, инструменты/тесты | `vangers.sim` |
| Запрос эффектов и звука | да, транзиентные интенты | `vangers.fx`, `vangers.audio` |
| Уведомления и условия табутасков | да, по умолчанию при наличии data root (`--ext-types=off` отключает) | `vangers.tabutask` |
| Рендер, физика, коллизии, поиск пути, воспроизведение звука, файлы, сокеты | нет | только C++ |

Главный принцип: C++ — источник истины. Lua получает копии, read-only
прокси и стабильные числовые id. Возврат `true` у команды означает
«поставлена в очередь», а не «применена»; результат появится на следующем
тике.

## 3. Что Lua не может

- Нет сырых указателей `uvs*`, `VangerUnit`, `uvsBunch`, `uvsWorld`,
  `uvsShop`, `StuffObject` и других C++-объектов.
- Нет доступа к файлам, процессам, переменным окружения, системным часам,
  локали и сети.
- Нет библиотек `io`, `os`, `package`, `debug`.
- Нет `dofile`, `loadfile`, `load`, `print`, `warn`, `collectgarbage`.
- Нет загрузки байткода: только текстовые чанки.
- Нет прямого изменения C++-таблиц, инвентарей, списков магазина, сенсоров,
  моделей и файлов сохранений.
- Нет вызовов рендера, ландшафта, физики, коллизий, воспроизведения звука и
  ввода.
- Нет произвольных waypoint-ов для off-screen NPC (legacy-модель приказов
  хранит цели «город/спот/мир», а не свободные точки).
- Нет мутирующих команд в сетевой игре; read-only скрипты продолжают
  работать. Сетевой геймплей использует отдельный канал реплицируемых
  сущностей (`vangers.net`), а не локальную очередь команд.
- Нет неограниченной работы: у каждого protected-вызова есть бюджет памяти и
  инструкций.

## 4. Архитектура

```text
Lua-скрипт / мод
  |
  |  читает снапшоты и read-only данные
  |  регистрирует обработчики событий и таймеры
  |  ставит в очередь проверенные команды / запросы
  v
vangers.events / timer / rng / save / fx / audio / diagnostics / require
vangers.data / vangers.types
vangers.game (live)  или  vangers.sim (headless)
  |
  v
ScriptEngine (Lua 5.4.8, песочница, бюджеты)
  |
  v
GameplayHooks / LiveScriptSession / HeadlessWorld
  |
  v
очередь проверенных команд -> C++ применяет или отклоняет после фазы скриптов
```

Для live-моста порядок внутри тика такой:

```text
собрать снапшоты актёров и магазина
  -> SetActors / SetShop
  -> UpdateTimers
  -> pre_tick
  -> entity.tick для каждого actor id по возрастанию
  -> world.tick
  -> post_tick
  -> применить очередь команд
  -> продвинуть multi-world маршруты
  -> emit command.result / command.rejected / typed trade events
```

Следствия:

- все обработчики одного тика видят один и тот же снапшот;
- команды из любого события применяются только после `post_tick`;
- команда не может изменить состояние посреди рассылки событий;
- `vangers.game.command.results()` во время тика возвращает результаты
  предыдущего тика;
- команда `travel` сообщает «принята», а не «прибыл»; смотрите следующий
  снапшот.

## 5. Режимы работы

| Режим | Как запускается | Чтение | Запись | Сохранение |
| --- | --- | --- | --- | --- |
| Live-игра | `vangers` (live-скриптинг включён по умолчанию; `--scripting=off` отключает его) | `vangers.game`, опционально `vangers.data`/`vangers.types` | `vangers.game.command`, `vangers.fx`, `vangers.audio` | блок `VLS1` и футер `VSP1` в сохранении игры |
| Shadow | `vangers --scripting=shadow` | как в live | команды проверяются, но отклоняются и не применяются | та же форма сохранения |
| Headless | инструмент/тест создаёт `ScriptEngine`, `GameData`, `HeadlessWorld` | `vangers.data`, `vangers.sim` | очередь команд `vangers.sim` | `HeadlessWorld::Save` + набор `VSS1`/`VRS1`/`VTS1`/`VRM1` |
| Встраивание | хост сам создаёт `ScriptEngine` и регистрирует нужные модули | определяется хостом | определяется хостом | отвечает вызывающий код |

`vangers.sim` и `vangers.game` в обычной работе взаимоисключающие. В live-
сессии `vangers.sim` отсутствует, в headless — отсутствует `vangers.game`.

## 6. Быстрый старт

### 6.1 Сборка со скриптингом

`VANGERS_SCRIPTING` по умолчанию `ON`, поэтому дополнительный флаг не нужен.
Используйте `-DVANGERS_SCRIPTING=OFF`, только чтобы собрать без Lua-рантайма.

```sh
cmake -S . -B build
cmake --build build
```

### 6.2 Запуск live-моста

```sh
./vangers
```

Live-скриптинг включён по умолчанию. Используйте `--scripting=shadow`, чтобы
проверять команды без применения, или `--scripting=off` для legacy-режима без
скриптов.

Полезные переменные окружения:

| Переменная | Значение | По умолчанию |
| --- | --- | --- |
| `VANGERS_LIVE_SCRIPT_ROOT` | каталог с `live/init.lua` и `mods/` | автоопределение (`scripts`, `../../scripts`, каталог exe) |
| `VANGERS_LIVE_DATA_ROOT` | каталог с `item.prm`, `car.prm`, `worlds.prm`, … | автоопределение (рабочий каталог, `data`, `vangers/bin`, каталог exe) |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | `on` |
| `VANGERS_SCRIPTING_DOMAINS` | домены команд/модулей через запятую | все |
| `VANGERS_EXT_TYPES` | `on` публикует `vangers.types` и загружает стартовые паки; `off` сохраняет legacy-форму save | `on` |
| `VANGERS_UI_RENDERER` | `on`/`off` layout-рендер | `on` |

`vangers.data`, `vangers.types`, content-паки и хуки табутасков требуют
обнаруженного или заданного data root. Без него live-мост всё равно публикует
снапшоты `vangers.game` и выполняет Lua-модули, но не может читать `.prm` и
регистрировать новые типы контента.

### 6.3 Минимальный live-наблюдатель

Создайте `scripts/live/init.lua`:

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.game.actors()) do
		if actor.kind == "player" then
			vangers.log("tick", ev.tick, actor.world, actor.town,
				actor.credits, actor.armor)
		end
	end
end)
```

Запустите `./vangers`. Live-скриптинг включён по умолчанию; лог пишется в
stderr с префиксом `[lua] `.

### 6.4 Минимальный мод

```text
scripts/mods/example/
  mod.toml
  init.lua
  content/types.toml
  behaviors/beacon.lua
```

`mod.toml`:

```toml
name = "example"                 # должно совпадать с именем каталога
entry = "mods/example/init.lua" # путь относительно script root
api = 1
enabled = true
trusted = true
capabilities = ["content", "object.spawn"]
content = ["content/types.toml"]
```

`init.lua`:

```lua
local mod = {}

function mod.install()
	vangers.events.on("world.tick", function(ev)
		-- держите обработчик дешёвым и детерминированным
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
model = "Bug"                 # необязательная модель из game.lst
behavior = "example/beacon"
```

`behaviors/beacon.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("spawn", ctx.id, ctx.type) end,
	tick = function(ctx) end,
	touch = function(ctx, other) end,
	destroy = function(ctx) vangers.log("destroy", ctx.id) end,
}
```

При включённых по умолчанию скриптинге и ext types (и обнаруженном или
заданном data root) тип регистрируется до закрытия реестра. Затем скрипт может
вызвать:

```lua
local ok, err = vangers.game.command.spawn_object("example:beacon", 100, 200, 0)
```

Результат спавна сообщается событием `command.result`, включая `id`;
`vangers.game.command.results()` сообщает итог команды без id.

### 6.5 Минимальный headless-тест

```lua
vangers.events.on("world.tick", function(ev)
	for _, entity in ipairs(vangers.sim.entities()) do
		vangers.log(entity.name, entity.world, entity.credits)
	end
end)
```

Headless-хост сам создаёт `ScriptEngine`, загружает `GameData`, создаёт
`HeadlessWorld`, регистрирует Lua, загружает сценарий и вызывает
`HeadlessWorld::Tick`. `HeadlessWorld::Tick` не двигает таймеры сам;
используйте `ScriptHost::Tick` или вызывайте `ScriptEngine::UpdateTimers`.

## 7. Версии API и проверка возможностей

```lua
if vangers.api_version < 1 then
	error("unsupported Vangers scripting API")
end

local has_data = vangers.data ~= nil
local has_types = vangers.types ~= nil
local has_game = vangers.game ~= nil
local has_sim = vangers.sim ~= nil
```

- `vangers.api_version` — контракт совместимости.
- `vangers.version` — информационная строка; не используйте её для выбора
  возможностей.
- Опциональные модули отсутствуют, а не заменяются заглушками.
- Новые поля могут появляться без смены версии; проверяйте `~= nil`.
- Тексты ошибок — диагностика, а не стабильный машинный контракт. Ориентируйтесь
  на булевы результаты и явные поля.

## 8. Карта документации

| Глава | Содержание |
| --- | --- |
| [`01-runtime.md`](01-runtime.md) | Lua VM, песочница, лимиты, загрузка, события, таймеры, детерминизм, reload |
| [`02-host-api.md`](02-host-api.md) | `vangers.log`, diagnostics, events, timer, RNG, save, fx, audio, require, commands |
| [`03-data-and-types.md`](03-data-and-types.md) | `vangers.data`, схемы записей, `vangers.types`, Lua-реестр контента |
| [`04-live-api.md`](04-live-api.md) | live-снапшоты, граф миров, магазин, все команды, табутаски, сохранения |
| [`05-modding.md`](05-modding.md) | структура мода, `mod.toml`, полный TOML контент-паков, behavior, scripted-драйверы, совместимость сохранений |
| [`06-ui.md`](06-ui.md) | layout TOML, схема виджетов, действия экранов, каталоги текста, мост рендера |
| [`07-libraries.md`](07-libraries.md) | поставляемые модули `scripts/` и C++-мост решений |
| [`08-cookbook.md`](08-cookbook.md) | готовые рецепты и диагностика проблем |
| [`09-reference.md`](09-reference.md) | лимиты, форматы, переменные окружения, таблицы событий/команд/типов |
| [`10-multiplayer.md`](10-multiplayer.md) | реплицируемые сущности, authority, видимость, scripted-режимы, side-моды, смена хоста |

Нормативные ссылки:

- [`../../spec/runtime.md`](../../spec/runtime.md)
- [`../../spec/host-api.md`](../../spec/host-api.md)
- [`../../spec/data-api.md`](../../spec/data-api.md)
- [`../../spec/sim-api.md`](../../spec/sim-api.md)
- [`../../spec/live-api.md`](../../spec/live-api.md)
- [`../../spec/modding.md`](../../spec/modding.md)
- [`../../spec/extensibility.md`](../../spec/extensibility.md)
- [`../../spec/authoring.md`](../../spec/authoring.md)
- [`../../network-mods.md`](../../network-mods.md)

## 9. Термины

| Термин | Значение |
| --- | --- |
| **live-мост** | адаптер, публикующий запущенный мир `uvsVanger` как `vangers.game` |
| **headless** | детерминированный harness без рендера, доступный как `vangers.sim` |
| **реестр типов** | закрытый каталог базовых и добавленных паками типов за `vangers.types` |
| **content-пак** | стартовые TOML-определения из `mods/<name>/content/*.toml` |
| **мод** | каталог `scripts/mods/<name>` с `mod.toml`, entry-модулем и опциональным контентом |
| **behavior-модуль** | Lua-модуль, возвращающий хуки `spawn`/`tick`/`touch`/`destroy`/`device_*` |
| **scripted-драйвер** | физический объект C++ (объём сенсора, движок, пуля, устройство), управляемый behavior-модулем |
| **команда** | проверенное изменение через `vangers.game.command`, применяемое после фазы скриптов |
| **снапшот** | обычная Lua-таблица, скопированная из текущего состояния игры |
| **ext types** | включённый по умолчанию режим реестра типов, публикующий `vangers.types` и загружающий паки; `--ext-types=off` отключает его |
