# 11. Глобальный `vangers` и граница с модами

## 11.1. Два входа

В системе два Lua-входа:

| Вход | Кто использует | Что видит |
| --- | --- | --- |
| `vangers` | core-скрипты, host-модули | полное дерево API |
| `ctx` | мод | только разрешённые зависимости |

Мод **не видит** глобальный `vangers`. Это не ограничение
функциональности, а граница доверия: мод получает `ctx` с явными
capability, а не весь движок.

Core-скрипты не получают `ctx`: они работают с `vangers` напрямую.
Если core-скрипту нужен публичный API мода, он читает
`vangers.mods.<name>`.

## 11.2. Дерево

```text
vangers
├─ api
│  ├─ version              integer, 2
│  ├─ engine_version       string
│  ├─ features             table
│  └─ require              загрузчик core-модулей
├─ log(...)
├─ diagnostics
│  ├─ stats / eval
│  └─ profile / report / counter / metric / trace / snapshot / reset
├─ events
│  ├─ on / once / off / clear
│  └─ catalog / is_known / describe
├─ timer
│  └─ after / every / cancel / pending
├─ rng
│  ├─ int / float / seed / get_state / set_state / stream
│  └─ legacy_int / legacy_float / legacy_get_state / legacy_set_state
├─ save
│  ├─ get / set / clear
│  └─ schema / migrate / set_versioned / get_version / get_versioned
├─ content
│  ├─ data                 read-only базовые данные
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
│     ├─ trade             buy / sell / restock_item / assort_item
│     ├─ combat            fire / reload / set_mode / damage
│     ├─ spawn             object / effect / generic / despawn_*
│     ├─ travel            enter_town / to_world / teleport / universe_*
│     └─ get_results
├─ net
│  ├─ status
│  ├─ objects             create / get / find / delete / on
│  └─ actions              chat / respawn / team / request / pending / clear
├─ multiplayer_mode
│  ├─ context / setting / object_type
│  ├─ show_message / set_compass / set_spawn
│  └─ finish
├─ input
│  └─ new_queue / request / pending / clear / actions
├─ ui
│  ├─ new / push / pop / replace / current / can_transition / apply
│  ├─ flow / layout / renderer / screen / snapshot / state / text
│  └─ panels.<name>
├─ audio
│  └─ request / play_music / pending / clear
├─ fx
│  └─ request / pending / clear
├─ rules.<module>.*
├─ universe.<module>.*
├─ ai.<module>.*
├─ dialogs.<module>.*
├─ session.*
└─ mods.<name>.*          read-only публичные таблицы модов
```

## 11.3. `vangers.api`

```lua
vangers.api.version          -- 2
vangers.api.engine_version   -- "0.2.0"
vangers.api.features         -- { world = true, net = true, multiplayer_mode = true, ... }
```

`features` — доступность host-пространств на хосте. Это не per-mod
`requires`: мод видит в `ctx` только то, что разрешено манифестом.

`vangers.api.require(name)` загружает core-модуль. Это не `require`
мода: мод не может им пользоваться.

## 11.4. Core-пространства

`log`, `diagnostics`, `events`, `timer`, `rng`, `save` — общие для
core и mod API. Формы совпадают, отличие только в контексте callback:

| | `vangers.events.on` | `ctx.events.on` |
| --- | --- | --- |
| callback | `(event)` | `(ctx, event)` |
| scope | global | mod |
| отмена | `off` | `off` / выгрузка мода |

`vangers.timer` callback получает `(timer)`, `ctx.timer` —
`(ctx, timer)`.

## 11.5. Host-пространства

`content`, `world`, `net`, `multiplayer_mode`, `input`, `ui`, `audio`, `fx` —
host-пространства. В `ctx` они появляются только при capability. В
`vangers` они есть, если хост их установил.

| `vangers` | `ctx` | Capability |
| --- | --- | --- |
| `vangers.content` | `ctx.content` | `content` |
| `vangers.world` | `ctx.world` | `world.read` / `world.command` |
| `vangers.net` | `ctx.net` | `net.status` / `net.objects` / `net.actions` |
| `vangers.multiplayer_mode` | `ctx.multiplayer_mode` | `multiplayer_mode` |
| `vangers.input` | `ctx.input` | `input` |
| `vangers.ui` | `ctx.ui` | `ui` |
| `vangers.audio` | `ctx.audio` | `audio` |
| `vangers.fx` | `ctx.fx` | `fx` |

## 11.6. `vangers.mods`

```lua
vangers.mods.turret.deploy(player)
```

Правила:

- `vangers.mods.<name>` — публичная таблица, которую вернул
  `main.lua`;
- read-only: нельзя заменить таблицу или удалить мод;
- мод появляется после успешного `mod:start`;
- мод исчезает после `mod:on_stop`;
- если мод упал, его нет в registry;
- `vangers.mods` не является способом обойти `requires`: мод всё
  равно видит только `ctx`.

## 11.7. Host-only модули

Эти пространства не входят в `ctx`:

- `vangers.rules.<module>`;
- `vangers.universe.<module>`;
- `vangers.ai.<module>`;
- `vangers.dialogs.<module>`;
- `vangers.session.*`.

Это внутренние модули хоста. Мод не должен их вызывать; если
функциональность нужна моду, она должна быть выражена через
`world`, `net`, `multiplayer_mode` или `content`.

## 11.8. Версионирование

- `vangers.api.version` — 2;
- additive changes не меняют версию;
- удаление или несовместимое изменение поведения меняет версию;
- `vangers.api.engine_version` — информационная строка, не парсить
  для feature detection;
- deprecated-алиасы логируют `deprecated` один раз.

## 11.9. Правила доступа

- мод не пишет в `vangers.*`;
- мод пишет только в `mod` и `vangers.mods.<name>` через публичные
  функции;
- core-скрипт не пишет в `ctx` мода;
- `vangers.mods` read-only;
- `ctx` read-only;
- `vangers.api.require` недоступен моду;
- `require` недоступен ни моду, ни `mod_schema`.

## 11.10. Связь с планом

Это дерево — целевое состояние
[плана](../../api-and-mods-consistency-plan.md), раздел 5. Отличия
этой спецификации:

- мод не видит `vangers`, только `ctx`;
- `ctx` gated по `requires`;
- host-only модули не входят в `ctx`;
- `vangers.mods` — read-only registry;
- `vangers.api.require` — core-only.

Эти отличия закрывают открытый вопрос плана о load-time vs call-time
`requires`: мод не может проверить `if vangers.net then`, потому что
`vangers` у него нет. Вместо этого `ctx` либо содержит namespace, либо
поднимает `requires_missing`.

## 11.11. Где описан текущий `vangers`

Этот документ — **target-state**. Текущий, as-built API описан в
[`scripting/spec`](../../scripting/spec/README.md):

| Документ | Что описывает |
| --- | --- |
| [`host-api.md`](../../scripting/spec/host-api.md) | `vangers.log`, `diagnostics`, `events`, `timer`, `rng`, `save`, `fx`, `audio` |
| [`live-api.md`](../../scripting/spec/live-api.md) | `vangers.game` и live-команды |
| [`sim-api.md`](../../scripting/spec/sim-api.md) | `vangers.sim` и headless-мир |
| [`data-api.md`](../../scripting/spec/data-api.md) | `vangers.data` и content-паки |
| [`live.md`](../../scripting/live.md) | live bridge и текущие модули |
| [`network-mods.md`](../../scripting/network-mods.md) | текущий multiplayer mod API |

Коротко:

- текущий `vangers` — это v1 API, где `vangers.game` и `vangers.sim`
  существуют раздельно, а `vangers.data` — отдельное пространство;
- target заменяет их на `vangers.world` и `vangers.content`;
- target-мод не видит глобальный `vangers` вообще: он получает `ctx`;
- если вы пишете core-скрипт, используйте as-built документацию; если
  пишете мод по этой спецификации — `ctx` и разделы 1–10.

Разница между as-built и target намеренная: спецификация описывает,
куда мы переезжаем, а не то, что уже лежит в `src/script`.

## 11.12. As-built после P1-алиасов

В live- и headless-сессиях уже доступны target-имена, сохраняющие
старые вызовы:

| Пространство | Что реализовано |
| --- | --- |
| `vangers.world` | `get/list/find/neighbors/local_player/list_players/list_actors/tick/time_ms/state_hash/reload/actors/entities`; `vangers.game` и `vangers.sim` — те же таблицы |
| `vangers.world.command` | `inventory.*`, `trade.*`, `combat.damage`, `spawn.*`, `travel.*`, `get_results`; плоские `vangers.game.command.*` сохранены |
| `vangers.net.objects` | `entities/get/create/update/delete`; старые `vangers.net.create/update/delete` сохранены |
| `vangers.net.actions` | `chat/respawn/team/request/pending/clear`; `Tick()` дренирует очередь через `LiveNetworkSink::SubmitAction`; `chat` уходит в `MessageDispatcher`, остальные действия ждут серверного протокола (S) |
| `vangers.multiplayer_mode` | `show_message/setting/context/finish/object_type`; `vangers.mode` — тот же таблица |
| `vangers.input` | `pending/clear/request/actions`; `vangers.player` — тот же таблица |
| `vangers.content` | `data/types/packs/text/toml`; `data/types` — те же таблицы, что `vangers.data/types`; `text/toml` — те же таблицы, что `vangers.text/toml` и `vangers.data.text/toml` |

`content.text` и `content.toml` — реальные таблицы модулей
`vangers.text`/`vangers.toml`; их методы появляются после
`vangers.require("data/text")` и `vangers.require("data/toml")`.
`net.actions` дренируются в network sink на тике; `chat` реализован в
live-мосте, `respawn`/`team`/`request` ждут серверного протокола.

Live и headless используют общий `world_api` и одинаковую id-based форму
`get/list/find/neighbors`. Headless дополнительно принимает legacy
`get(index, generation)` и `neighbors(index, generation, radius)` и
добавляет в snapshot поля `index`/`generation`; live их не содержит.
Parity покрыт тестом `script_world_api`.
