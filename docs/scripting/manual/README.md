# Vangers Lua and Modding Manual / Руководство по Lua и моддингу Vangers

A complete, task-oriented manual for the Vangers Lua runtime, live/headless APIs,
content packs, lua object drivers and UI modding.

Полное практическое руководство по Lua-рантайму Vangers, live/headless API,
контент-пакам, lua-сущностям и UI-моддингу.

Status / Статус: current implementation reference for API version `2`
(Lua 5.4.8). The scripting layer is pre-1.0 and experimental.
Текущая реализация API версии `2` (Lua 5.4.8). Слой скриптинга
экспериментальный, до версии 1.0.

## English

| Chapter | Contents |
| --- | --- |
| [00. Overview](en/00-overview.md) | capabilities, architecture, modes, quick start, doc map |
| [01. Runtime](en/01-runtime.md) | VM, sandbox, limits, loading, events, timers, determinism, reload |
| [02. Host API](en/02-host-api.md) | `vangers.log`, diagnostics, events, timer, RNG, save, fx, audio, require, commands |
| [03. Data and types](en/03-data-and-types.md) | `vangers.content.data`, record schemas, `vangers.content.types`, Lua content registry |
| [04. Live API](en/04-live-api.md) | snapshots, world graph, shop, all commands, tabutask hooks, persistence |
| [05. Modding](en/05-modding.md) | mod layout, `mod.toml`, full content-pack TOML, behaviors, lua drivers, saves |
| [06. UI](en/06-ui.md) | layout TOML, widget schema, screen actions, text catalogs, renderer |
| [07. Libraries](en/07-libraries.md) | shipped `scripts/` modules and the C++ decision bridge |
| [08. Cookbook](en/08-cookbook.md) | complete recipes and troubleshooting |
| [09. Reference](en/09-reference.md) | limits, formats, env vars, event/command/type tables, API index |
| [10. Multiplayer mods](en/10-multiplayer.md) | replicated entities, authority, visibility, lua modes, side mods, host migration |

## Русский

| Глава | Содержание |
| --- | --- |
| [00. Обзор](ru/00-overview.md) | возможности, архитектура, режимы, быстрый старт, карта документации |
| [01. Рантайм](ru/01-runtime.md) | VM, песочница, лимиты, загрузка, события, таймеры, детерминизм, reload |
| [02. Host API](ru/02-host-api.md) | `vangers.log`, diagnostics, events, timer, RNG, save, fx, audio, require, commands |
| [03. Данные и типы](ru/03-data-and-types.md) | `vangers.content.data`, схемы записей, `vangers.content.types`, Lua-реестр контента |
| [04. Live API](ru/04-live-api.md) | снапшоты, граф миров, магазин, все команды, табутаски, сохранения |
| [05. Моддинг](ru/05-modding.md) | структура мода, `mod.toml`, полный TOML контент-паков, behavior, Lua-драйверы, сохранения |
| [06. UI](ru/06-ui.md) | layout TOML, схема виджетов, действия экранов, каталоги текста, рендер |
| [07. Модули](ru/07-libraries.md) | поставляемые модули `scripts/` и C++-мост решений |
| [08. Рецепты](ru/08-cookbook.md) | готовые рецепты и диагностика |
| [09. Справочник](ru/09-reference.md) | лимиты, форматы, env-переменные, таблицы событий/команд/типов, индекс API |
| [10. Моды для мультиплеера](ru/10-multiplayer.md) | реплицируемые сущности, authority, видимость, Lua-режимы, side-моды, смена хоста |

## Normative references / Нормативные ссылки

- [Runtime specification / Спецификация рантайма](../spec/runtime.md)
- [Host API](../spec/host-api.md)
- [Data API](../spec/data-api.md)
- [Simulation API](../spec/sim-api.md)
- [Live API](../spec/live-api.md)
- [Modding specification](../spec/modding.md)
- [Extensible types plan](../spec/extensibility.md)
- [Authoring guide](../spec/authoring.md)
- [Feature checklist](../spec/checklist.md)
- [Multiplayer mods reference / Справочник по модам мультиплеера](../network-mods.md)

## Shortest path / Самый короткий путь

1. Read the overview / прочитайте обзор.
2. Run the game / запустите игру: `vangers`. Live scripting is on by default;
   `--scripting=off` restores the legacy runtime / live-скриптинг включён по
   умолчанию, `--scripting=off` возвращает legacy-режим.
3. The data root is auto-detected / data root определяется автоматически. For a
   non-standard layout set `VANGERS_LIVE_DATA_ROOT=<dir-with-prm>`.
4. Extensible types are on by default / расширяемые типы включены по умолчанию;
   `--ext-types=off` disables them and keeps the legacy save byte shape.
5. Start with chapter 05 if you are making a mod / начните с главы 05, если
   делаете мод.
6. Use chapter 08 for recipes and troubleshooting / глава 08 — рецепты и
   диагностика.
7. Read chapter 10 before making a network mode or a side mod / перед созданием
   сетевого режима или side-мода прочитайте главу 10.
