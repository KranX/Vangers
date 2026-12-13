# План: консистентное API и мод на Lua

Статус: **design plan, целевое состояние**. Документ описывает, каким
должно стать Lua API и формат модов, а не то, что уже реализовано.
Текущее поведение описано в
[`scripting/network-mods.md`](scripting/network-mods.md),
[`scripting/live.md`](scripting/live.md) и
[`scripting/spec/host-api.md`](scripting/spec/host-api.md).
Архитектурный контекст ретранслятора — в
[`network-mod-architecture-plan.md`](network-mod-architecture-plan.md).

> **Актуальность.** Это исходный продуктовый план (ревизия 4).
> Действующая target-спецификация — [`spec/mod-api`](spec/mod-api/README.md)
> (ревизия 6), где `contract` стал `mod_schema`, сетевой `type` —
> `object_type`, `state` — `properties`, `permission` — `access`,
> `config` — `settings`.
> Канонический feature-level статус — в
> [`scripting/spec/checklist.md`](scripting/spec/checklist.md).
> Пошаговая инженерная декомпозиция — в
> [`spec/mod-api/12-refactoring-checklist.md`](spec/mod-api/12-refactoring-checklist.md).
> При расхождении терминов и деталей приоритет у ревизии 6.

**Ревизия 4.** Контракт типа и режима переезжает из TOML в Lua.
Манифест остаётся минимальным TOML-файлом: имя, версии, `requires`,
`dependencies`. Всё остальное — Lua:

- `mod:init(contract)` — **инициализирующая функция контракта**. Она
  задаёт типы, режимы, права и config schema. Загрузчик компилирует
  результат в registry и отправляет на сервер.
- `mod:start(ctx)` — **функция поведения**. Она регистрирует view,
  callbacks и правила режима. Вызывается после того, как контракт
  скомпилирован и зафиксирован.

`content/types.toml` и `content/modes.toml` больше не нужны. Сервер
по-прежнему получает не TOML и не Lua, а скомпилированный бинарный
registry.

Главная идея: **один язык для контракта и поведения, но две явные
фазы.** Сначала `mod:init` описывает, что можно проверить без игры.
Потом `mod:start` описывает, что происходит во время игры.

---

## Содержание

1. [Цель](#1-цель)
2. [Три фазы](#2-три-фазы)
3. [Словарь](#3-словарь)
4. [Принципы API](#4-принципы-api)
5. [Иерархия пространств имён](#5-иерархия-пространств-имён)
6. [Формат мода](#6-формат-мода)
7. [API сущностей](#7-api-сущностей)
8. [API режимов](#8-api-режимов)
9. [Совместимость и хеши](#9-совместимость-и-хеши)
10. [Миграция](#10-миграция)
11. [Критерии приёмки](#11-критерии-приёмки)
12. [Открытые вопросы](#12-открытые-вопросы)

---

## 1. Цель

Сделать так, чтобы автор мода мог:

1. прочитать короткий `mod.toml`;
2. написать `main.lua` с двумя функциями: `mod:init(contract)` и
   `mod:start(ctx)`;
3. в `mod:init` описать только контракт: типы, поля, режимы, права,
   config schema;
4. в `mod:start` описать поведение: view, callbacks, правила;
5. получить понятную ошибку, если контракт и поведение расходятся;
6. не читать C++ и не знать, какие поля драйвер добавляет «от себя».

Критерий: **новый мод на 100–200 строк читается сверху вниз, как
программа, а контракт и поведение не размазаны по разным форматам.**

---

## 2. Три фазы

| Фаза | Где | Что содержит | Кто читает |
| --- | --- | --- | --- |
| Манифест | `mod.toml` | `schema`, `name`, `version`, `api`, `requires`, `dependencies` | загрузчик до Lua |
| Контракт | `main.lua`, `mod:init(contract)` | типы, `network`, state schema, режимы, `types`, `permissions`, config schema | загрузчик; компилирует в registry |
| Поведение | `main.lua`, `mod:start(ctx)` | view, callbacks, правила режима | клиент |

Правило: **манифест — кто ты и что тебе нужно; контракт — что можно
проверить без игры; поведение — что происходит во время игры.**

### 2.1. Что уходит из TOML

В TOML остаётся только манифест:

- `schema`, `name`, `version`, `api`;
- `requires`, `dependencies`.

Уходят:

- `content/types.toml` — типы теперь в `mod:init(contract)`;
- `content/modes.toml` — режимы теперь в `mod:init(contract)`;
- `main` и `content` — заменены соглашением: `main.lua` и `content/`;
- `trusted` — это политика сервера, а не свойство мода;
- `title`, `driver`, `rules`, `view`, `config_defaults` — это поведение
  и переменные, им не место в манифесте.

### 2.2. Почему манифест короткий

Загрузчику до запуска Lua нужно знать только то, что нельзя вывести из
файлов: имя, версии и зависимости. Всё остальное — либо соглашение, либо
код. Чем меньше манифест, тем меньше расхождений между манифестом и
реальным модом.

### 2.3. Пример границы

`mod.toml`:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.entities", "world.read", "combat"]
dependencies = ["shared >= 1.2"]
```

`main.lua`, контракт:

```lua
function mod:init(contract)
	local turret = contract:type("turret:turret", 1)
	turret:network({
		role = "turret",
		visibility = "global",
	})
	turret:field("angle", {
		type = "int",
		min = 0,
		max = 4095,
		required = true,
	})
	turret:field("speed", {
		type = "int",
		min = 1,
		max = 1000,
	})
end
```

`main.lua`, поведение:

```lua
function mod:start(ctx)
	local turret = mod:register_type("turret:turret")
	turret:set_model("BtrEng")
	turret:set_height(0)
	turret:set_scale(2.2)
	turret:set_label("Turret")
end
```

В контракте нет модели, высоты, масштаба и подписи. В поведении нет
state schema и `network`-политики. `network` — это не «сеть» вообще, а
правило публикации записи: под какой ролью, кому видна и какой команде.

### 2.4. Что реально уходит на сервер

Сервер не получает ни TOML, ни Lua. На провод уходят три бинарных
артефакта:

| Артефакт | Что содержит |
| --- | --- |
| `VANGERS-MODS/1` | `name`, `version`, `content_hash`, `flags`, aggregate hash |
| `VANGERS-ENTITIES/3` | type registry: `name`, `version`, `flags`, `content_hash`, state schema |
| `VANGERS-GAMECONFIG/3` | `mode_name`, `mode_version`, `rules_hash`, config fields, включая authority-поля |

Плюс сами entity-запросы: `type_symbol` / `type_version` и state fields.
Версии в таблице — текущие; P2 поднимает их до `VANGERS-MODS/2`,
`VANGERS-ENTITIES/4` и `VANGERS-GAMECONFIG/4`.

`mod:init(contract)` — авторская форма контракта. Загрузчик выполняет
её, компилирует результат в registry, сериализует и отправляет. Сервер
`seal`-ит registry и дальше проверяет `create` / `update` по нему.
Поэтому корректная формулировка — не «сервер читает Lua», а «сервер
применяет скомпилированный контракт».

### 2.5. Почему контракт на Lua

Lua-контракт даёт:

- **один язык** вместо TOML + Lua;
- **меньше дублирования**: имена типов, ролей и полей config задаются в
  одном месте;
- **вычисляемые контракты**: можно генерировать однотипные поля;
- **явную фазу**: `mod:init` не смешивается с `mod:start`;
- **тот же загрузчик**, что и для поведения.

Цена:

- контракт — это код, а не данные;
- его нельзя прочитать, не выполнив;
- для проверки нужен Lua-рантайм;
- нужна песочница, чтобы `mod:init` не делал побочных эффектов;
- инструменты должны уметь исполнять контракт или читать его dump.

Меры против потери читаемости:

- `mod:init` выполняется в **contract sandbox**: только `contract`,
  чистый Lua stdlib, без `vangers.*`, `io`, `os`, `require`, `debug`;
- загрузчик **валидирует** контракт до компиляции: имена, диапазоны,
  дубликаты, роли, ссылки;
- команда `vangers mod contract <mod>` печатает стабильный
  человекочитаемый dump контракта;
- CI может диффить dump для модов, которые проходят ревью.

TOML-контракт был альтернативой, но выбран Lua: один язык и одна фаза
важнее, чем возможность читать контракт без выполнения. Читаемость
восстанавливается dump'ом и валидацией, а не вторым форматом.

---

## 3. Словарь

| Термин | Где | Что означает |
| --- | --- | --- |
| `contract` | Lua | объект, через который `mod:init` описывает типы и режимы |
| `mod:init(contract)` | Lua | инициализирующая функция контракта; выполняется до поведения |
| `mod:start(ctx)` | Lua | функция поведения; выполняется после компиляции контракта |
| `network` | contract, handle | политика публикации сущности: `role`, `visibility`, `team` |
| `role` | contract, permissions | короткое имя типа, по которому режим и права ссылаются на сущность |
| `visibility` | contract | кто получает обновления: `world`, `owner`, `team`, `global` |
| `control_point` | пример | точка, которую удерживает игрок; замена неоднозначному `zone` |
| `view` | Lua, `mod:start` | внешний вид: модель, высота, масштаб, подпись, сообщения |
| `config` | contract + Lua | типизированные параметры режима: схема в контракте, значения по умолчанию в поведении |
| `requires` | manifest | API хоста, которые нужны моду |
| `dependencies` | manifest | другие моды и их версии |

Почему `replication` уходит: слово не говорит, **что** реплицируется и
**кому**. `network` говорит: это блок про то, как запись публикуется в
сеть.

```lua
turret:network({
	role = "turret",
	visibility = "global",
})
```

Читается так: «опубликовать запись под ролью `turret` для всех
клиентов». `role` — короткое имя, по которому режим и права ссылаются на
сущность; `visibility` — кто получает обновления.

Почему `zone` уходит: в примере это была площадка, которую удерживает
игрок, но слово не имело определения. Теперь пример называется
`control_point`, а `world_id` — это мир, а не зона.

| Было | Стало |
| --- | --- |
| `replication` | `network` |
| `zone` (пример) | `control_point` |
| `content/types.toml` | `mod:init(contract)` |
| `content/modes.toml` | `mod:init(contract)` |
| `driver = "checkpoint_race"` | `mode:use_checkpoint_race()` |
| `driver = "timed_race"` | `mode:use_timed_race()` |
| `driver = "lua"` | режим без `use_*`, только `on_*` |
| `rules = {...}` | сеттеры helper'а или код режима |
| `config_defaults = {...}` | `mode:set_default(name, value)` |
| `mod.types[name] = {...}` | `mod:register_type(name)` + сеттеры |
| `mod.modes[name] = {...}` | `mod:register_mode(name)` + сеттеры |

---

## 4. Принципы API

### 4.1. Один корень, три уровня

Всё живёт под `vangers`. Уровни:

- **ядро** — то, что есть всегда: `log`, `events`, `timer`, `rng`,
  `save`, `diagnostics`, `api`;
- **хост** — то, что зависит от режима запуска: `world`, `net`, `mode`,
  `content`;
- **моды** — только `vangers.mods.<name>`.

Мод не пишет в `vangers.*` напрямую. Он получает `mod` в `main.lua`,
описывает контракт в `mod:init`, поведение в `mod:start`, а загрузчик
кладёт возвращённую таблицу в `vangers.mods.<name>`.

### 4.2. Пространство имён — существительное, функция — глагол

- `vangers.net.entities` — существительное;
- `vangers.net.entities.create` — глагол;
- `vangers.world.find` — глагол;
- `vangers.mode.show_message` — глагол.

Не наоборот: `vangers.createEntity` и `vangers.getPlayer` запрещены.

Исключение: если глагол уже в родителе, лист может быть существительным:
`vangers.world.command.spawn.object`, `vangers.world.command.spawn.effect`.

### 4.3. Регистрация — вызов, поведение — callback, данные — аргумент

Контракт:

```lua
local turret = contract:type("turret:turret", 1)   -- регистрация
turret:network({ role = "turret", visibility = "global" })  -- данные
turret:field("angle", { type = "int", min = 0, max = 4095 })
```

Поведение:

```lua
local turret = mod:register_type("turret:turret")
turret:set_model("BtrEng")
turret:on_tick(function(ctx, entity, dt_ms)
	-- ...
end)
```

Запрещено:

```lua
mod.types["turret:turret"] = {
	view = { model = "BtrEng" },
	on_tick = function(ctx, entity) end,
}
```

Почему:

- порядок действий явный: сначала контракт, потом поведение;
- ошибка указывает на конкретный вызов, а не на строку в большой таблице;
- необязательные сеттеры не требуют `nil`-заглушек;
- загрузчик может записать значения `view` для диагностики и
  `--strict-view`;
- поведение — это функция, а не строка, которую C++ интерпретирует.

Таблицы как аргументы данных разрешены: `field("angle", {...})`,
`permission("role", {...})`, `create(type, spec)`, `find(filter)`. Это не
декларация поведения. Декларация — это когда таблица целиком описывает
мод или режим, а C++ решает, что с ней делать.

### 4.4. Одна модель запроса и одна модель мутации

Запросы:

| Операция | Имя |
| --- | --- |
| один объект | `get` |
| все объекты | `list` |
| фильтр | `find` |
| предикат | `exists` / `is_*` / `can_*` |
| количество | `count` |

Контекстные геттеры — исключение: `world.tick`, `world.time_ms`,
`world.local_player`, `world.state_hash`, `net.status`, `mode.context`,
`mode.config` называются существительными, потому что возвращают
текущий контекст, а не выборку по id.

Мутации:

| Операция | Имя |
| --- | --- |
| создать запись | `create` |
| обновить запись | `set_*` |
| удалить запись | `delete` |
| установить скаляр | `set_*` |
| поставить интент в очередь | `request` |
| зарегистрировать декларацию | `register_*` |
| подписаться на событие | `on` |
| поставить таймер | `after` / `every` |

Никаких `new` на уровне домена: `new` допустим только внутри очереди
(`vangers.input.new_queue()`), а не как `vangers.net.new()`.

### 4.5. Разные вещи — разные имена

Слова `type`, `kind`, `id`, `world`, `owner`, `state`, `config`,
`context`, `action`, `mode`, `view`, `network`, `permissions`,
`requires`, `main`, `dependencies` не используются как «универсальные».
У каждого — одно значение, остальные получают суффикс:

- `world_id` / `world_name`;
- `station_id` / `actor_id` / `entity_id` / `client_id`;
- `field_type` / `item_type` / `mech_type` / `game_type`;
- `game_mode` / `weapon_mode`;
- `game_state` / `ui_state` / `save_state`;
- `game_config` / `mode_config`;
- `mode_context` / `behavior_context`;
- `ui_action` / `net_action` / `input_action`;
- `mode_view` / `entity_view`.

### 4.6. Явные возможности

Мод объявляет, что ему нужно:

```toml
requires = ["content", "net.entities", "world.read", "combat"]
```

Если `requires` нет, соответствующий namespace отсутствует в `ctx` или
бросает понятную ошибку:

```text
mod 'turret' requires 'net.entities'
```

### 4.7. Один загрузчик

`mod.toml` парсится **один раз**. Один `ModPackage` содержит манифест,
Lua-модуль, контракт, поведение и состояние загрузки. `ScriptHost` и
`GameData` не читают один и тот же файл двумя разными парсерами.

### 4.8. Совместимость — по коду и контракту

Контракт и поведение живут в одном `main.lua`, но это разные фазы.
`contract_hash` считается по скомпилированному контракту, а
`behavior_hash` — по Lua-коду. `view` остаётся диагностикой. Подробности
— в разделе 9.

---

## 5. Иерархия пространств имён

### 5.1. Дерево

```text
vangers
├─ api
│  ├─ version              integer, текущая версия API
│  ├─ engine_version       string, версия сборки
│  ├─ features             table, какие namespace доступны
│  └─ require              загрузчик модулей
├─ log(...)
├─ diagnostics
│  ├─ stats / eval
│  └─ profile / report / counter / metric / trace / snapshot / reset
├─ events
│  ├─ on / clear
│  ├─ catalog / is_known / describe / validate
├─ timer
│  ├─ after / every / cancel
├─ rng
│  ├─ int / float / seed / get_state / set_state / stream
│  └─ legacy_int / legacy_float / legacy_get_state / legacy_set_state / legacy
├─ save
│  ├─ get / set / clear
│  └─ schema / migrate / set_versioned / get_version / get_versioned
├─ content
│  ├─ data                 read-only базовые .prm-данные
│  ├─ types                sealed-каталог типов
│  ├─ packs                writable-реестр контент-паков
│  ├─ text                 каталоги текста
│  └─ toml                 TOML-парсер
├─ world
│  ├─ get / list / find / neighbors
│  ├─ local_player / list_players / list_actors
│  ├─ tick / time_ms / state_hash / reload
│  └─ command
│     ├─ inventory         add / remove / drop / attach / detach / use
│     ├─ trade             buy / sell / restock_item / assort_item / ...
│     ├─ combat            fire / reload / set_mode / damage
│     ├─ spawn             object / effect / generic / despawn_*
│     ├─ travel            enter_town / to_world / teleport / universe_*
│     └─ get_results
├─ net
│  ├─ status               connected / host / station_id / world_id / map_size
│  ├─ entities             create / get / find / delete / on
│  └─ actions              chat / respawn / team / request / pending / clear
├─ mode
│  ├─ context / config
│  ├─ show_message / set_compass / set_spawn
│  ├─ finish
│  └─ register (legacy)
├─ input
│  ├─ new_queue / request / pending / clear / actions
├─ ui
│  ├─ new / push / pop / replace / current / can_transition / apply
│  ├─ flow / layout / renderer / screen / snapshot / state / text
│  └─ panels.<name>
├─ audio
│  ├─ request / play_music / pending / clear
├─ fx
│  ├─ request / pending / clear
├─ rules.<module>.*
├─ universe.<module>.*
├─ ai.<module>.*
├─ dialogs.<module>.*
├─ session.*
└─ mods.<name>.*          единственное writable-пространство мода
```

Пример согласованных имён:

```lua
local status = vangers.net.status()
local players = vangers.world.find({
	actor_kind = "player",
	world_id = status.world_id,
})
```

### 5.2. Почему так

- `api` — явная точка входа для версии и feature detection. Не нужно
  проверять `type(vangers.net) == "table"` по всему коду.
- `content` — одно место для всех данных: `data` (read-only),
  `types` (sealed), `packs` (writable), `text`, `toml`. Больше нет
  трёх конкурирующих `vangers.data` / `vangers.types` / `vangers.content`.
- `world` — единый фасад live и headless. `vangers.game` и `vangers.sim`
  остаются алиасами на переходный период.
- `net` — только сетевые сущности и сетевые actions. `vangers.net.new()`
  больше не существует; очередь называется `vangers.net.actions`.
- `mode` — lifecycle режима и runtime-действия. `show_message` /
  `set_compass` / `set_spawn` — глаголы; статический `view` живёт в
  сеттерах типа и helper'а режима.
- `input` — ввод и очередь интентов. `vangers.player` больше не
  перегружает слово `player`.
- `mods.<name>` — единственное место, куда мод может писать.

### 5.3. Базовое ядро (всегда доступно)

```lua
vangers.api.version          -- 2
vangers.api.engine_version   -- "0.2.0"
vangers.api.features         -- { world = true, net = true, mode = true, ... }

vangers.log("hello")
vangers.events.on("world.tick", fn)
vangers.timer.every(1000, fn)
vangers.rng.int("loot", 100)
vangers.save.set("key", value)
vangers.diagnostics.stats()
```

Ядро не зависит от live/headless. Оно не содержит `world`, `net` или
`mode`.

### 5.4. Хостовые пространства

| Пространство | Live | Headless | Назначение |
| --- | --- | --- | --- |
| `vangers.world` | да | да | мир, акторы, игроки, команды |
| `vangers.net` | да, при network sink | нет | реплицируемые сущности, сетевые actions |
| `vangers.mode` | да | да, если режим активен | lifecycle режима |
| `vangers.content` | да | да | данные, типы, паки, текст |
| `vangers.ui` | да | нет | UI-модели |
| `vangers.audio` | да | нет | аудио-интенты |
| `vangers.fx` | да | нет | эффекты |

`vangers.api.features` возвращает именно эту таблицу доступности. Это
доступность **на хосте**, а не per-mod `requires`: мод видит в `ctx`
только то, что разрешено его манифестом.

### 5.5. Моды

```lua
-- main.lua получает mod первым аргументом
local mod = ...

-- vangers.mods.turret — таблица, которую вернул main.lua
vangers.mods.turret.deploy(player)
```

`mod` — это объект загрузчика. Он существует, пока выполняется
`main.lua`; после возврата загрузчик кладёт его в `vangers.mods.<name>`.
Публичные функции мода (`mod.deploy`) — обычные поля таблицы, а не часть
контракта загрузчика.

---

## 6. Формат мода

### 6.1. `mod.toml` (schema 2)

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.entities", "world.read", "combat"]
dependencies = ["shared >= 1.2"]
```

Правила:

- `schema` — версия формата манифеста;
- `name` — уникальное имя, `[a-z0-9_]`;
- `version` — версия мода, semver;
- `api` — версия host API;
- `requires` — возможности хоста, которые использует мод
  (namespaced-список API);
- `dependencies` — требования к другим модам и их версиям;
- неизвестные ключи — ошибка, а не молчаливый игнор;
- `main.lua` и `content/` — соглашение, а не поля манифеста;
- content-only мод может не иметь `main.lua`, если ему не нужно
  объявлять типы, режимы или поведение;
- `trusted` — список на стороне сервера/пользователя, не поле мода.

### 6.2. `main.lua`: две функции

```lua
local mod = ...

function mod:init(contract)
	-- контракт: типы, режимы, права, config schema
end

function mod:start(ctx)
	-- поведение: view, callbacks, правила
end

function mod.deploy(player)
	-- публичный метод мода
end

return mod
```

Порядок загрузки — в 6.6.

Правила:

- `load_lua` только загружает chunk и возвращает `mod`; функции не
  вызываются;
- `run_contract` вызывает `mod:init(contract)` в contract sandbox;
- `validate_contract` проверяет имена, дубликаты, диапазоны, роли,
  ссылки на типы и config;
- `compile_contract` строит registry и game config, считает
  `contract_hash`;
- `send_contract` отправляет контракт на сервер;
- `run_start` вызывает `mod:start(ctx)` с полным `ctx` и API
  регистрации;
- `mod:start` может быть пропущен, если мод не объявляет режимов и ему
  не нужно поведение;
- `mod:init` может быть пропущен, если мод не объявляет типы и режимы;
- если `mod:init` бросает ошибку, мод не попадает в контракт и
  manifest;
- если `mod:start` бросает ошибку, мод выгружается; в мультиплеере
  клиент отключается или получает отказ.

Функции, которые определяет мод:

| Функция | Что делает |
| --- | --- |
| `mod:init(contract)` | описывает контракт; вызывается загрузчиком |
| `mod:start(ctx)` | описывает поведение; вызывается загрузчиком |
| `mod:on_stop(ctx)` | опционально; вызывается при выгрузке мода |

Методы, которые предоставляет загрузчик:

| Метод | Что делает |
| --- | --- |
| `mod:register_type(name)` | регистрирует поведение типа, возвращает `Type` |
| `mod:register_mode(name)` | регистрирует поведение режима, возвращает `Mode` |

`mod:init` / `mod:start` / `mod:on_stop` определяет сам мод.
`mod:register_type` / `mod:register_mode` предоставляет загрузчик; они
доступны только внутри `mod:start`.

Правила регистрации:

- `register_type` разрешён только для типов, объявленных в
  `mod:init`;
- `register_mode` разрешён только для режимов, объявленных в
  `mod:init`;
- тип может быть объявлен и не зарегистрирован в `mod:start`: тогда у
  него вид по умолчанию и нет поведения;
- режим, объявленный в `mod:init`, должен быть зарегистрирован в
  `mod:start`;
- `mod:start` не может добавлять поля, типы, режимы, права или config
  schema; только поведение;
- после возврата из `mod:init` контракт замораживается; `mod:start` не
  может его менять.

`ctx`:

```lua
ctx = {
	name = "turret",
	version = "1.0.0",
	api = 2,
	log = ...,
	events = ...,
	timer = ...,
	rng = ...,
	save = ...,
	diagnostics = ...,
	content = ...,
	world = ...,      -- если есть world.read / world.command
	net = ...,        -- если есть net.entities / net.actions
	mode = ...,       -- если есть mode
	input = ...,      -- если есть input
	ui = ...,         -- если есть ui
	audio = ...,      -- если есть audio
	fx = ...,         -- если есть fx
}
```

`ctx` — это не глобальная таблица `vangers`, а явный набор зависимостей.
Это делает мод тестируемым: можно передать fake `ctx`. `ctx` содержит
core-пространства (`log`, `events`, `timer`, `rng`, `save`,
`diagnostics`) и разрешённые host-пространства.

`ctx.events.on` и `ctx.timer.*` — mod-scoped обёртки: callback получает
`(ctx, event)` / `(ctx, timer)`. Глобальный `vangers.events` остаётся
низкоуровневым и передаёт только event.

### 6.3. Contract API: типы

```lua
function mod:init(contract)
	local turret = contract:type("turret:turret", 1)

	turret:network({
		role = "turret",
		visibility = "global",
	})

	turret:field("angle", {
		type = "int",
		min = 0,
		max = 4095,
		required = true,
	})

	turret:field("speed", {
		type = "int",
		min = 1,
		max = 1000,
	})

	turret:field("label", {
		type = "text",
		max_text = 32,
	})

	turret:field("active", {
		type = "bool",
	})
end
```

`contract:type(name, version)`:

| Метод | Что задаёт |
| --- | --- |
| `:network(spec)` | `role`, `visibility`, `team` |
| `:field(name, spec)` | поле state: `type`, `min`, `max`, `max_text`, `required`, `opaque` |

Правила:

- имя типа уникально; версия — положительное целое;
- `network.role` обязателен; `visibility` — `world`, `owner`, `team`
  или `global`; `team` опционален;
- имя поля уникально внутри типа; `type` — `int`, `bool` или `text`;
- для `int` обязательны `min` и `max`, `min <= max`;
- для `text` обязателен `max_text > 0`;
- `required` означает, что поле должно быть в каждом create;
- `opaque` означает, что сервер проверяет только тип и размер, но не
  диапазон; используется для клиентских данных;
- `view` и поведение в контракте не задаются.

`role` — свойство типа, а не экземпляра. Если нужны разные роли, делайте
разные типы. `visibility` обязателен:

| `visibility` | Кто видит |
| --- | --- |
| `world` | все клиенты в том же мире |
| `owner` | только владелец |
| `team` | команда владельца |
| `global` | все клиенты, включая другие миры |

`team` опционален: если его нет, используется команда владельца.

### 6.4. Contract API: режимы

```lua
function mod:init(contract)
	local mode = contract:mode("example:control_point", 1)

	mode:set_default_permission("self")

	mode:type("control_point", "example:control_point_marker")
	mode:type("score", "example:control_point_score")

	mode:permission("control_point", {
		create = "host",
		update = "host",
		delete = "host",
	})

	mode:permission("score", {
		create = "self",
		update = "self",
		delete = "self",
	})

	mode:config("hold_ms", {
		type = "int",
		min = 1000,
		max = 600000,
	})
end
```

`contract:mode(name, version)`:

| Метод | Что задаёт |
| --- | --- |
| `:set_default_permission(authority)` | политика для ролей без явного правила |
| `:type(slot, type_name)` | именованный слот типа |
| `:permission(role, spec)` | `create`, `update`, `delete` для роли |
| `:config(name, spec)` | поле config: `type`, `min`, `max`, `max_text` |

Правила:

- имя режима уникально; версия — положительное целое;
- `set_default_permission` принимает `self`, `host` или `shared`;
- `type(slot, type_name)` ссылается на объявленный тип; слот уникален;
- `permission(role, spec)` ссылается на роль, объявленную в
  `network.role` хотя бы одного типа;
- `config` — только `int`, `bool` или `text`; диапазоны проверяются;
- `config` не содержит `default`: значения по умолчанию задаются в
  `mod:start` через `mode:set_default`.

### 6.5. `requires`

| `requires` | Что даёт |
| --- | --- |
| `content` | загрузка content-паков |
| `mode` | `vangers.mode.*` |
| `audio` | `vangers.audio.*` |
| `fx` | `vangers.fx.*` |
| `net.entities` | `vangers.net.entities.*` |
| `net.actions` | `vangers.net.actions.*` |
| `world.read` | `vangers.world.get/list/find` |
| `world.command` | `vangers.world.command.*` |
| `inventory` | `world.command.inventory.*` |
| `trade` | `world.command.trade.*` |
| `combat` | `world.command.combat.*` |
| `spawn` | `world.command.spawn.*` |
| `travel` | `world.command.travel.*` |
| `ui` | `vangers.ui.*` |

Core-пространства (`log`, `diagnostics`, `events`, `timer`, `rng`,
`save`) всегда доступны и не требуют `requires`. Таблица выше гейтит
только host-пространства.

`world.command` — широкий `requires`: он открывает все подпространства
`world.command.*`. `inventory` / `trade` / `combat` / `spawn` / `travel`
— узкие: только соответствующее подпространство. Мод может объявить
узкие вместо широкого. `world.command` не даёт `world.read`: если моду
нужны и команды, и чтение, он объявляет оба.

`net.entities` и `net.actions` включают read-only `net.status`;
отдельный `net.status` нужен только моду, который не работает ни с
сущностями, ни с actions.

Проверка:

- если `requires` нет, namespace отсутствует в `ctx`;
- если мод вызывает его напрямую через `vangers`, прокси бросает
  `mod '<name>' requires '<cap>'`;
- `--script-domain` остаётся глобальным рубильником, но не заменяет
  per-mod `requires`.

### 6.6. Загрузка и ошибки

Один `ModLoader`:

```text
discover(root) -> [ModPackage]
parse_manifest(package) -> Manifest
load_lua(package) -> mod object
run_contract(package) -> contract object
validate_contract(package) -> names, types, roles, ranges
compile_contract(package) -> registry + game config
send_contract(package) -> server
seal_contract()
run_start(package) -> mod:start(ctx)
```

`run_contract` идёт **до** `run_start`: результат контракта — это
данные, которые можно проверить, не запуская поведение. `run_start` идёт **после**
`seal_contract`: поведение видит только уже зафиксированный контракт.

Contract sandbox:

- доступен только `contract`;
- доступен чистый Lua stdlib: `math`, `string`, `table`, `pairs`,
  `ipairs`, `tonumber`, `tostring`, `type`, `select`, `assert`,
  `error`;
- запрещены `vangers.*`, `io`, `os`, `require`, `dofile`, `loadfile`,
  `debug`, `package`;
- запрещены таймеры, события, сеть и файловые операции;
- `math.random` запрещён: контракт должен быть детерминированным;
- если `mod:init` бросает ошибку, мод не попадает в контракт и
  manifest.

Эти ограничения действуют только на время `mod:init`. `mod:start`
работает в обычном mod sandbox с `ctx` и API регистрации.

Политика ошибок:

| Режим | Ошибка | Поведение |
| --- | --- | --- |
| Contract | ошибка `mod:init` или валидации | мод исключается из manifest; join отклоняется |
| Behavior | ошибка `mod:start` | мод выгружается; клиент отключается или получает отказ |
| Structural | bad `mod.toml` | весь набор модов не загружается, пока не исправят |

`NetworkMods()` возвращает только пакеты со статусом `loaded`. Мод,
который упал, не участвует в сравнении манифеста.

### 6.7. Contract dump

Чтобы контракт можно было читать и ревьюить без выполнения мода,
загрузчик предоставляет команду:

```text
vangers mod contract <path>
```

Она печатает стабильный человекочитаемый dump:

```toml
[[types]]
name = "turret:turret"
version = 1
role = "turret"
visibility = "global"

[[types.fields]]
name = "angle"
type = "int"
min = 0
max = 4095
required = true

[[modes]]
name = "example:control_point"
version = 1
default_permission = "self"

[[modes.types]]
slot = "control_point"
type = "example:control_point_marker"

[[modes.permissions]]
role = "control_point"
create = "host"
update = "host"
delete = "host"

[[modes.config]]
name = "hold_ms"
type = "int"
min = 1000
max = 600000
```

Dump — это **артефакт**, а не источник. Его можно печатать в CI и
диффить при ревью. Источник — `mod:init(contract)`.

---

## 7. API сущностей

### 7.1. Модель

Запись сущности делится на три части:

```text
EntityRecord
├─ entity_id        u64
├─ type             canonical type name
├─ type_version     u16
├─ station_id       u8 (владелец)
├─ world_id         u16
├─ x, y             i32
├─ radius           i16
├─ revision         u32
├─ network
│  ├─ role          string
│  ├─ visibility    "world" | "owner" | "team" | "global"
│  └─ team          u8 | nil
├─ state            gameplay-поля по схеме типа
└─ view             model, height, scale, label (реплицируется, но не входит в contract_hash)
```

`network` — политика публикации, а не игровое состояние. `network.mode`
больше нет: в мире активен один режим, и он известен из контекста. Если
нужна привязка к конкретному режиму, используйте отдельный `role`.

`view` — реплицируемый, но непрозрачный блок: сервер проверяет только
его размер и типы, не интерпретирует значения. Это позволяет менять
модель, высоту или подпись, не меняя state schema.

### 7.2. Создание

```lua
local status = vangers.net.status()
local request = vangers.net.entities.create("example:control_point_marker", {
	world_id = status.world_id,
	x = 1500,
	y = 900,
	radius = 500,
	network = {
		visibility = "global",
	},
	view = {
		model = "Teleport",
		height = 128,
		scale = 2.0,
		label = "Control point",
	},
	-- state необязателен: пустой state допустим, если схема типа
	-- не требует обязательных полей.
})

request:on_created(function(entity)
	vangers.log("control point created: " .. entity:id())
	vangers.mode.set_compass(entity:x(), entity:y())
end)

request:on_rejected(function(error)
	vangers.log("control point rejected: " .. error.code .. ": " .. error.message)
end)
```

`create` не возвращает «магический» `true`. Он возвращает request-handle
с состоянием:

- `pending`;
- `created`;
- `rejected`;
- `cancelled`.

`role` берётся из контракта типа, `mode` — из активного режима.
Переопределять `role` в `create` нельзя: это свойство типа.

### 7.3. Чтение и обновление

```lua
local point = vangers.net.entities.get(entity_id)
if point == nil then
	return
end

point:set_state("holder_station", station_id)
point:set_network({ visibility = "team", team = 3 })
point:set_view({ label = "Blue control point" })

point:on("updated", function(entity)
	vangers.log("control point revision " .. entity:revision())
end)

point:on("removed", function(reason)
	vangers.log("control point removed: " .. reason)
end)
```

`EntityHandle`:

| Метод | Возвращает |
| --- | --- |
| `:id()` | `u64` или `nil`, пока не создана |
| `:type()` | canonical name |
| `:world_id()` | `u16` |
| `:station_id()` | `u8` |
| `:x()`, `:y()` | `i32` |
| `:radius()` | `i16` |
| `:revision()` | `u32` |
| `:network()` | копия network |
| `:state()` | копия state |
| `:view()` | копия view |
| `:get_state(field)` | значение поля |
| `:set_state(field, value)` | `true` / `false, error` |
| `:set_network(spec)` | `true` / `false, error` |
| `:set_view(spec)` | `true` / `false, error` |
| `:delete()` | `true` / `false, error` |
| `:on(event, fn)` | подписка |

### 7.4. Фильтры

```lua
local status = vangers.net.status()
local points = vangers.net.entities.find{
	type = "example:control_point_marker",
	network = { role = "control_point" },
	world_id = status.world_id,
	limit = 1,
}
```

Ключи фильтра:

- `entity_id`;
- `type`;
- `station_id`;
- `world_id`;
- `network.role`, `network.visibility`, `network.team`;
- `state` — точные значения полей;
- `limit`.

### 7.5. События

```lua
vangers.net.entities.on("created", function(entity) end)
vangers.net.entities.on("updated", function(entity) end)
vangers.net.entities.on("removed", function(entity, reason) end)
vangers.net.entities.on("rejected", function(request, error) end)
```

Payload — `EntityHandle`, а не сырая запись. Не нужно делать `get` на
каждый event. Для `removed` handle валиден только на время callback:
после него запись уже удалена. Handle-событие `entity:on("removed", fn)`
передаёт только `reason`, потому что сама сущность — это и есть handle.

### 7.6. Что это исправляет

| Сейчас | Цель |
| --- | --- |
| `create` возвращает `true` | `create` возвращает request-handle |
| id приходит только событием | request знает id после `created` |
| ошибка сервера только в логе | `rejected` с `code`/`message` |
| `state` — мешок магических ключей | `network` / `state` / `view` |
| `replication` — жаргон | `network` с определением |
| `revision` — magic sentinel | handle управляет revision |
| `owner` — station, но имя не говорит | `station_id` |
| `world` — число или строка | `world_id` / `world_name` |

---

## 8. API режимов

### 8.1. Contract: `control_point`

```lua
function mod:init(contract)
	local marker = contract:type("example:control_point_marker", 1)
	marker:network({
		role = "control_point",
		visibility = "global",
	})
	marker:field("holder_station", {
		type = "int",
		min = 0,
		max = 255,
	})

	local score = contract:type("example:control_point_score", 1)
	score:network({
		role = "score",
		visibility = "owner",
	})
	score:field("points", {
		type = "int",
		min = 0,
		max = 1000000,
	})

	local mode = contract:mode("example:control_point", 1)
	mode:set_default_permission("self")
	mode:type("control_point", "example:control_point_marker")
	mode:type("score", "example:control_point_score")
	mode:permission("control_point", {
		create = "host",
		update = "host",
		delete = "host",
	})
	mode:permission("score", {
		create = "self",
		update = "self",
		delete = "self",
	})
	mode:config("hold_ms", {
		type = "int",
		min = 1000,
		max = 600000,
	})
end
```

Здесь нет `driver`, `rules`, `view`, `title`, `default`. Это контракт:
только то, что должен знать сервер.

### 8.2. Behavior: `register_mode`

```lua
function mod:start(ctx)
	local mode = mod:register_mode("example:control_point")

	mode:set_title("Control Point")
	mode:set_default("hold_ms", 30000)

	mode:on_start(function(ctx) end)
	mode:on_tick(function(ctx, dt_ms) end)
	mode:on_finish(function(ctx, reason) end)
end
```

Правила:

- `register_mode` разрешён только для режимов из `mod:init`;
- `set_default` разрешён только для полей из `mode:config`; значение
  проверяется по диапазону;
- `on_start` / `on_tick` / `on_finish` — единственный способ задать
  поведение Lua-режима без `use_*`;
- `mode:use_checkpoint_race()` / `mode:use_timed_race()` устанавливают
  встроенный драйвер; вместе с `on_tick` они не используются, потому что
  драйвер сам владеет тиком;
- у встроенного драйвера есть свои события (`on_checkpoint`,
  `on_finish`), их можно использовать для реакции на ход игры.

Было:

```lua
mod.modes["example:snake"] = {
	driver = "checkpoint_race",
	rules = { pass_radius = 48 },
	view = { checkpoint_model = "Teleport" },
}
```

Стало:

```lua
local mode = mod:register_mode("example:snake")
local race = mode:use_checkpoint_race()
race:set_pass_radius(48)
race:set_checkpoint_model("Teleport")
```

### 8.3. `checkpoint_race`

Contract:

```lua
function mod:init(contract)
	local checkpoint = contract:type("example:snake_checkpoint", 1)
	checkpoint:network({
		role = "checkpoint",
		visibility = "global",
	})
	checkpoint:field("index", {
		type = "int",
		min = 0,
		max = 63,
	})

	local progress = contract:type("example:snake_progress", 1)
	progress:network({
		role = "progress",
		visibility = "owner",
	})
	progress:field("expected", {
		type = "int",
		min = -1,
		max = 63,
	})

	local mode = contract:mode("example:snake", 1)
	mode:set_default_permission("self")
	mode:type("checkpoint", "example:snake_checkpoint")
	mode:type("progress", "example:snake_progress")
	mode:permission("checkpoint", {
		create = "host",
		update = "host",
		delete = "host",
	})
	mode:permission("progress", {
		create = "self",
		update = "self",
		delete = "self",
	})
	mode:config("checkpoints_number", {
		type = "int",
		min = 1,
		max = 64,
	})
end
```

Behavior:

```lua
function mod:start(ctx)
	local mode = mod:register_mode("example:snake")
	mode:set_title("Snake")
	mode:set_default("checkpoints_number", 9)

	local race = mode:use_checkpoint_race()
	race:set_pass_radius(48)
	race:set_spawn_radius(400)
	race:set_spawn_ring_slots(8)
	race:set_progress_field("expected")
	race:set_checkpoint_model("Teleport")
	race:set_checkpoint_scale(2.5)
	race:set_start_message("Grab the checkpoints")

	race:on_finish(function(ctx, reason)
		if reason == "chain_complete" then
			ctx.mode:show_message("Chain complete")
		end
	end)
end
```

`checkpoint_type` и `progress_type` — разные типы. Драйвер узнаёт имя
поля progress из `race:set_progress_field("expected")`, а не из
отдельной аннотации.

### 8.4. `timed_race`

Contract:

```lua
function mod:init(contract)
	local checkpoint = contract:type("example:snake_checkpoint", 1)
	checkpoint:network({
		role = "checkpoint",
		visibility = "global",
	})
	checkpoint:field("index", {
		type = "int",
		min = 0,
		max = 63,
	})

	local timer = contract:type("example:race_timer", 1)
	timer:network({
		role = "timer",
		visibility = "global",
	})
	timer:field("remaining_ms", {
		type = "int",
		min = 0,
		max = 86400000,
	})

	local mode = contract:mode("example:timed_race", 1)
	mode:set_default_permission("self")
	mode:type("checkpoint", "example:snake_checkpoint")
	mode:type("timer", "example:race_timer")
	mode:permission("checkpoint", {
		create = "host",
		update = "host",
		delete = "host",
	})
	mode:permission("timer", {
		create = "host",
		update = "host",
		delete = "host",
	})
	mode:config("time_limit_seconds", {
		type = "int",
		min = 1,
		max = 86400,
	})
end
```

Behavior:

```lua
function mod:start(ctx)
	local mode = mod:register_mode("example:timed_race")
	mode:set_title("Timed Race")
	mode:set_default("time_limit_seconds", 180)

	local race = mode:use_timed_race()
	race:set_pass_radius(48)
	race:set_timer_field("remaining_ms")
	race:set_checkpoint_model("Teleport")
	race:set_checkpoint_scale(2.5)
	race:set_start_message("Collect checkpoints before the timer runs out")
end
```

Драйвер узнаёт имя поля таймера из `race:set_timer_field("remaining_ms")`.

### 8.5. Lua-режим: `control_point`

Contract — как в 8.1. Behavior:

```lua
function mod:start(ctx)
	local mode = mod:register_mode("example:control_point")

	mode:set_title("Control Point")
	mode:set_default("hold_ms", 30000)

	local point = nil
	local held_ms = 0

	mode:on_start(function(ctx)
		point = nil
		held_ms = 0

		local request = ctx.net.entities.create("example:control_point_marker", {
			world_id = ctx.world_id,
			x = ctx.map_size.x / 2,
			y = ctx.map_size.y / 2,
			radius = 500,
			network = { visibility = "global" },
			view = {
				model = "Teleport",
				height = 128,
				scale = 2.0,
				label = "Control point",
			},
		})

		request:on_created(function(entity)
			point = entity
			ctx.mode:set_compass(entity:x(), entity:y())
			ctx.mode:show_message("Hold the center")
		end)

		request:on_rejected(function(error)
			ctx.log("control point rejected: " .. error.message)
			ctx.mode:finish("spawn_failed")
		end)
	end)

	mode:on_tick(function(ctx, dt_ms)
		if point == nil then
			return
		end

		local players = ctx.world:find{
			actor_kind = "player",
			near = {
				x = point:x(),
				y = point:y(),
				radius = point:radius(),
			},
		}

		if #players > 0 then
			held_ms = held_ms + dt_ms
		else
			held_ms = 0
		end

		if held_ms >= ctx.config.hold_ms then
			ctx.mode:finish("held")
		end
	end)

	mode:on_finish(function(ctx, reason)
		if reason == "held" then
			ctx.mode:show_message("Control point secured")
		end
	end)
end
```

Это и есть «императивный режим»: нет `driver`, нет `rules`, нет
`win_condition`. Есть `on_start`, `on_tick`, `on_finish` и вызовы
`ctx.mode.finish`.

`ctx.world:find` принимает `near = { x, y, radius }` — фильтр по
расстоянию, а не отдельный метод. Это тот же `find`, что и в 5.1.

Мод с режимом добавляет в манифест `mode`, `net.entities` и `world.read`
— по тому, что использует код.

### 8.6. Permissions

```lua
function mod:init(contract)
	local mode = contract:mode("example:control_point", 1)
	mode:set_default_permission("self")
	mode:permission("control_point", {
		create = "host",
		update = "host",
		delete = "host",
	})
end
```

Правила:

- `default` — политика для ролей без явного правила;
- роль — identifier, не более 32 байт;
- `create` / `update` / `delete` — только `self`, `host`, `shared`;
- сервер проверяет и stored, и incoming role при update;
- side-мод может объявить свои роли в своём контракте, но политика
  всё равно живёт в режиме. Если режим не знает роль, применяется
  `default`.

### 8.7. Mode context

Это **mode context**, а не mod context из 6.2. Он передаётся в
`on_start` / `on_tick` / `on_finish` и содержит состояние режима; mod
context содержит зависимости мода.

```lua
ctx = {
	mode_name = "example:control_point",
	world_id = 3,
	world_name = "Necross",
	map_size = { x = 4096, y = 4096 },
	station_id = 7,
	tick = 12345,
	time_ms = 67890,
	config = { hold_ms = 30000 },
	log = ...,
	mode = {
		show_message = ...,
		set_compass = ...,
		set_spawn = ...,
		finish = ...,
	},
	world = ...,      -- если requires world.read
	net = ...,        -- если requires net.entities
}
```

`ctx.mode` — это тот же runtime-фасад, что `vangers.mode`, но
привязанный к текущему режиму. В hooks используйте `ctx.mode`, а не
глобальный `vangers.mode`.

Все поля с суффиксами: `world_id` / `world_name`, `station_id`,
`time_ms`, `mode_name`.

---

## 9. Совместимость и хеши

### 9.1. Хеши

Контракт и поведение живут в одном `main.lua`, но это разные фазы.

| Хеш | Что покрывает | Гейт |
| --- | --- | --- |
| `manifest_hash` | все файлы мода: `mod.toml`, `main.lua`, `content/`, ассеты | да |
| `contract_hash` | скомпилированный контракт: типы, режимы, права, config schema | да, для сервера |
| `behavior_hash` | Lua-файлы мода | да, для клиентов |
| `view_hash` | значения, записанные через `set_model` / `set_scale` / `set_label` / `show_message` | нет, диагностика |

`manifest_hash` — это пакет целиком; `behavior_hash` — только код, чтобы
клиенты могли сравнить логику отдельно от ассетов.

`contract_hash` считается по скомпилированному registry, а не по тексту
Lua. Это делает его детерминированным: `mod:init` выполняется в
contract sandbox без побочных эффектов, а результат нормализуется перед
хешированием.

Сервер сравнивает `manifest_hash` + `contract_hash`. Клиенты сравнивают
`behavior_hash`. `view_hash` нужен для `--strict-view` и для UI, но по
умолчанию не блокирует join.

### 9.2. Почему нельзя снова разделить rules и view

Сообщение и модель устанавливаются вызовами в том же файле, что и
правила. Любая попытка исключить косметику из `behavior_hash` потребует
анализа AST и всё равно ошибётся на вычисляемых значениях. Честнее
считать совместимость по коду, а вид — диагностикой.

### 9.3. Версии

- `schema` — версия формата манифеста;
- `api` — версия host API;
- `version` — версия мода;
- `type.version` — версия типа;
- `mode.version` — версия режима.

`version` не является gate совместимости: gate — хеш. Версия нужна для
диагностики и UI.

---

## 10. Миграция

Это продуктовая разбивка по фазам. Детализация задач, файлов и
критериев готовности — в
[`spec/mod-api/12-refactoring-checklist.md`](spec/mod-api/12-refactoring-checklist.md).
Порядок работ и gate'ы — там же; фазы P0–P3 совпадают по смыслу.

### P0 — контракт и документация (без ломающих изменений)

- Добавить `vangers.api` с `version`, `engine_version`, `features`,
  `require`; старые `api_version` / `version` / `require` оставить
  алиасами.
- Добавить `vangers.mods.<name>` для новых модов; старые моды продолжают
  писать в `vangers.*` с warning.
- Ввести `schema = 2` для `mod.toml` и строгий парсер (неизвестные ключи —
  ошибка). `schema = 1` читается старым путём.
- Добавить `mod:init(contract)` и `mod:start(ctx)` как additive API;
  старые `mod.types` / `mod.modes` и `content/types.toml` продолжают
  работать с warning.
- Добавить contract sandbox и компилятор контракта.
- Добавить `vangers mod contract <path>` для dump'а контракта.
- Добавить `[objects.network]` как алиас `[objects.replication]`;
  `EntityRecord.network` — как алиас `replication`.
- Исправить документацию: `vangers.audio.request`, `vangers.fx`,
  возврат `vangers.require`, убрать `mod.install`.
- Добавить request-handle для `net.create` и событие `net.rejected` как
  additive API, не меняя текущий `net.create`; в P1 они переезжают под
  `net.entities`.
- Добавить lint-тест на **новые** имена (`get_*`, `set_*`, `UPPER_SNAKE`);
  старые имена попадают в allowlist.

Затрагиваемые файлы:

- `src/script/script_engine.cpp`
- `src/script/script_host.cpp`
- `src/script/live_session.cpp`
- `docs/scripting/spec/host-api.md`
- `docs/scripting/live.md`

### P1 — новые пространства и алиасы

- `vangers.world` как единый фасад; `vangers.game` и `vangers.sim` —
  алиасы.
- `vangers.content.data/types/packs/text/toml`; старые `vangers.data` /
  `types` / `content` / `text` / `toml` — алиасы.
- `vangers.net.entities` и `vangers.net.actions`; старые
  `net.create/update/delete` и `net.new/request/pending/clear` —
  алиасы.
- `vangers.input`; `vangers.player` — алиас.
- `vangers.mode.show_message` вместо `message`; `set_compass` /
  `set_spawn` остаются без изменений.
- `vangers.world.command.*` с подпространствами; плоские команды —
  алиасы.
- Перевести примеры на `mod:init(contract)` / `mod:start(ctx)`:
  `scripts/mods/example/control_point.lua`,
  `scripts/mods/turret/turret.lua`.
- Переименовать пример `hot_zone` в `control_point`, чтобы убрать
  неоднозначный `zone`.
- Удалить `content/types.toml` и `content/modes.toml` из новых модов;
  старый парсер читает их только для `schema = 1`.

Пример миграции команд:

| Сейчас | Цель |
| --- | --- |
| `vangers.game.command.add_item` | `vangers.world.command.inventory.add` |
| `vangers.game.command.buy` | `vangers.world.command.trade.buy` |
| `vangers.game.command.damage` | `vangers.world.command.combat.damage` |
| `vangers.game.command.spawn_object` | `vangers.world.command.spawn.object` |
| `vangers.game.command.enter_town` | `vangers.world.command.travel.enter_town` |
| `vangers.game.command.results` | `vangers.world.command.get_results` |

- `mod:register_type` / `mod:register_mode` — новый контракт;
  `mod.types` / `mod.modes` и `vangers.mode.register` — legacy-алиасы.
- `requires` enforcement для `schema = 2` модов.

Затрагиваемые файлы:

- `src/script/live_session.cpp`
- `src/script/headless_world.cpp`
- `src/script/game_data.cpp`
- `scripts/core/*.lua`
- `scripts/net/*.lua`
- `scripts/player/*.lua`
- `scripts/ui/*.lua`

### P2 — протокол и схема

- `VANGERS-ENTITIES/4`: first-class `network`, `view`,
  `ENTITY_REJECTED`, request/handle semantics.
- `VANGERS-GAMECONFIG/4`: `types` / `permissions` / `config` schema,
  `contract_hash` / `behavior_hash`.
- `VANGERS-MODS/2`: minimal manifest, `requires`, `mod:init` /
  `mod:start`.
- Один `ModLoader`; failed-моды не попадают в network manifest.
- Сервер: `EntityRecord.network`, `entity_rejected`, раздельные хеши.

Затрагиваемые файлы:

- `src/network_entity.h/.cpp`
- `src/network_mod_manifest.h/.cpp`
- `src/network_game_config.h/.cpp`
- `src/network_game_mode_runtime.h/.cpp`
- `vangers-srv/vangers-srv/src/mod_entity.rs`
- `vangers-srv/vangers-srv/src/game_config.rs`
- `vangers-srv/vangers-srv/src/mod_manifest.rs`
- `vangers-srv/vangers-srv/src/server/callback/entity_*.rs`

### P3 — удаление старых имён

- Удалить `vangers.api_version`, `vangers.version`, `vangers.require`.
- Удалить `vangers.game` / `vangers.sim` (оставить `vangers.world`).
- Удалить `vangers.core`.
- Удалить `vangers.player` (оставить `vangers.input`).
- Удалить `vangers.data.content/text/toml` алиасы.
- Удалить `net.create/update/delete` (оставить `net.entities.*`).
- Удалить `mode.message` (оставить `mode.show_message`); `set_compass` /
  `set_spawn` остаются.
- Удалить `mod.types` / `mod.modes` и `vangers.mode.register`.
- Удалить `content/types.toml` / `content/modes.toml` и их парсер.
- Запретить запись в `vangers.*` из модов; только `vangers.mods.<name>`.
- Удалить `replication` / `presentation` / `scripted` / `meta` /
  `authority` / `capabilities` / `entry` / `depends` / `fields` из
  schema 2.

Удаление — не раньше чем через два релиза после P1.

---

## 11. Критерии приёмки

Это критерии приёмки продуктового плана (ревизия 4). Канонический
feature-level статус — в
[`scripting/spec/checklist.md`](scripting/spec/checklist.md); актуальные
формулировки — в [`spec/mod-api`](spec/mod-api/README.md); инженерные
задачи, которые закрывают каждый раздел, — в
[`12-refactoring-checklist.md`](spec/mod-api/12-refactoring-checklist.md).

| Раздел | Актуальная спецификация | Строки глобального чеклиста | Задачи чеклиста |
| --- | --- | --- | --- |
| 11.1. Манифест | [01-manifest.md](spec/mod-api/01-manifest.md) | `MOD-02`..`MOD-06`, `NET-06` | P0-02, P0-03, P0-04, P1-09 |
| 11.2. Контракт | [03-mod-schema.md](spec/mod-api/03-mod-schema.md) | `MOD-02`, `EXT-01`..`EXT-06` | P0-05–P0-10, P0-19 |
| 11.3. Поведение | [04-behavior.md](spec/mod-api/04-behavior.md) | `EXT-05`, `EXT-06`, `MOD-02` | P0-11–P0-13, P0-16 |
| 11.4. Сущности | [06-objects.md](spec/mod-api/06-objects.md) | `NET-08`, `EXT-10` | P0-14, P2-01 |
| 11.5. API | [11-global-api.md](spec/mod-api/11-global-api.md) | `MOD-01`, `MOD-04`, `MIG-08` | P0-16, P1-01–P1-08 |

### 11.1. Манифест

- [ ] `mod.toml` содержит только `schema`, `name`, `version`, `api`,
      `requires`, `dependencies`.
- [ ] В манифесте нет `main`, `content`, `trusted`, `title`, `driver`,
      `rules`, `view`, `config_defaults`.
- [ ] `main.lua` и `content/` находятся по соглашению.
- [ ] Content-only мод может не иметь `main.lua`, если ему не нужно
      объявлять контракт или поведение.
- [ ] Опечатка в `mod.toml` — ошибка с именем ключа, а не молчаливый
      default.

### 11.2. Контракт

- [ ] В `main.lua` есть `mod:init(contract)` для типов и режимов.
- [ ] В `mod:init` нет `vangers.*`, `io`, `os`, `require`, `debug`,
      таймеров и сети.
- [ ] Тип объявляется `contract:type(name, version)`, поля —
      `type:field(name, spec)`.
- [ ] Режим объявляется `contract:mode(name, version)`, права —
      `mode:permission`, config — `mode:config`.
- [ ] В контракте нет `view`, `driver`, `rules`, `default`, `title`.
- [ ] Контракт не содержит `content/types.toml` / `content/modes.toml`.
- [ ] `vangers mod contract <path>` печатает стабильный dump.
- [ ] Сервер не читает TOML и Lua; он получает скомпилированный
      registry (types, modes, config) и проверяет его.

### 11.3. Поведение

- [ ] В `main.lua` есть `mod:start(ctx)` для поведения.
- [ ] В `main.lua` нет `mod.types = {...}` и `mod.modes = {...}`.
- [ ] Тип регистрируется `mod:register_type(name)` и настраивается
      сеттерами (`set_model`, `set_height`, `set_scale`, `set_label`).
- [ ] Поведение типа — `on_create` / `on_tick` / `on_damage` /
      `on_destroy`, а не строковый `behavior`.
- [ ] Режим регистрируется `mod:register_mode(name)`.
- [ ] Lua-режим использует `on_start` / `on_tick` / `on_finish`.
- [ ] Встроенный драйвер устанавливается `use_checkpoint_race()` /
      `use_timed_race()`, а не строкой `driver`.
- [ ] Значения config задаются `mode:set_default(name, value)`.
- [ ] `view` типа и режима задаётся сеттерами, а не таблицей
      `view = {...}`; `view` в `create` — это данные экземпляра.
- [ ] `mod:start` не добавляет поля, типы, режимы, права или config
      schema.

### 11.4. Сущности

- [ ] `entities.create` возвращает request-handle.
- [ ] `created` / `rejected` приходят в течение одного тика.
- [ ] `EntityHandle:set_state` не требует `revision` от пользователя.
- [ ] `network.role` — first-class поле; в `state` нет `role`,
      `visibility`, `team`, `mode`.
- [ ] `entity.world_id` — число; `world_name` — строка.
- [ ] `entity.station_id` — station; `actor_id` — actor.
- [ ] `network` объяснён в документации одной фразой: политика
      публикации записи.

### 11.5. API

- [ ] `vangers.api.features` перечисляет доступные namespace.
- [ ] Все выборки — `get` / `list` / `find` / `exists` / `count`
      (контекстные геттеры — исключение, см. 4.4).
- [ ] Все мутации записей — `create` / `set_*` / `delete`.
- [ ] Все очереди — `new_queue` / `request` / `pending` / `clear`.
- [ ] Все константы — `UPPER_SNAKE`.
- [ ] В новом API нет `world` / `owner` / `id` без суффикса.
- [ ] `vangers.world` работает в live и headless с одинаковой формой
      `get/list/find`.

---

## 12. Открытые вопросы

1. **Две функции или одна.**
   `mod:init(contract)` + `mod:start(ctx)` дают явную фазу. Альтернатива
   — одна `mod:init(ctx)` с ленивой компиляцией контракта. Решение: две
   функции, потому что контракт должен быть зафиксирован до поведения.

2. **Формат contract dump.**
   TOML, JSON или YAML? Решение: TOML, потому что он уже используется для
   манифеста и хорошо читается.

3. **Строгость sandbox.**
   Запрещать ли `math.random`, `string.format`, `pcall`? Решение:
   `math.random` запрещён; чистые функции stdlib разрешены.

4. **Content-only моды.**
   Нужен ли `main.lua` с одним `mod:init`, или отдельный `contract.lua`?
   Решение: `main.lua` с `mod:init`; если контракта нет, файл не нужен.

5. **Дублирование имён.**
   Имена типов, ролей и полей config задаются в `mod:init` и
   используются в `mod:start`. Решение: загрузчик проверяет, что
   `register_type` / `register_mode` / `set_default` ссылаются только на
   объявленные сущности; для автодополнения можно генерировать
   Lua-заглушки.

6. **Ошибка контракта в мультиплеере.**
   Если `mod:init` упал, мод исключается из manifest; join отклоняется.
   Если `mod:start` упал после join, клиент отключается. Нужно ли
   пытаться перезагрузить мод?

7. **`mod:init` и `require`.**
   Разрешать ли `require` чистых helper-файлов? Решение: нет, пока
   sandbox не умеет проверять их чистоту; helper'ы можно держать в
   `main.lua`.

8. **Имена модов с `-` и `.`.**
   `vangers.mods["my-mod"]` работает, но `vangers.mods.my-mod` — нет.
   Нужно ли ограничить имя мода `[A-Za-z0-9_]`?

9. **`requires` enforcement: load-time или call-time.**
   Load-time (namespace отсутствует) проще для пользователя, но ломает
   код, который проверяет `if vangers.net then`. Call-time (proxy)
   сохраняет форму, но ошибка приходит позже.

10. **Единый `ModLoader` и `--ext-types=off`.**
    Если ext-types выключены, контракт не компилируется. Нужно ли
    запрещать моды с контрактом в этом режиме или пропускать их с
    warning?

---

## Итог

Целевая система:

- **манифест — идентичность и требования**: `schema`, `name`, `version`,
  `api`, `requires`, `dependencies`;
- **контракт — Lua-функция**: `mod:init(contract)` задаёт типы,
  `network`, state schema, режимы, `permissions`, config schema;
- **поведение — Lua-функция**: `mod:start(ctx)` задаёт view, callbacks и
  правила;
- **один язык** для контракта и поведения, но две явные фазы;
- **одно дерево** `vangers.*` с тремя уровнями: ядро, хост, моды;
- **одни правила имён**: существительное — namespace, глагол — функция,
  `snake_case` — поля, `UPPER_SNAKE` — константы;
- **один формат мода**: `mod.toml` + `main.lua`, явные `requires`;
- **одна модель сущности**: `network` / `state` / `view`, handle вместо
  сырого `state`, request вместо `true`;
- **одна модель режима**: `mod:init` + `mod:start` + `on_*` или `use_*`;
- **совместимость по коду и контракту**: `manifest_hash` +
  `contract_hash` + `behavior_hash`; `view_hash` — диагностика;
- **один загрузчик** и одна политика ошибок.

Это не «переписать всё сразу». P0 и P1 можно сделать без протокольных
изменений, с алиасами и warning’ами. P2 меняет wire-format и требует
новых версий протокола. P3 удаляет старое после стабилизации.
