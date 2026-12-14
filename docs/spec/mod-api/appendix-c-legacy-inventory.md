# Приложение C. Инвентаризация legacy-поверхности

Таблица фиксирует старые имена и форматы, которые были удалены или
заменены в ходе рефакторинга P0–P3 (историческая инвентаризация).
Приоритет задач — в [12-refactoring-checklist.md](12-refactoring-checklist.md).

| Legacy | Где ещё используется | Замена | Задача |
| --- | --- | --- | --- |
| `entry` в `mod.toml` | `ScriptHost` schema 1 | `main.lua` в корне по соглашению | P0-04, P1-09 |
| `capabilities` в content-паке | `GameData::LoadContentPacks` | `requires` мода и capability host-пространств | P1-09, S-03 |
| `content = [...]` в `mod.toml` | `GameData::LoadContentPacks` | каталог `content/` и `requires = ["content"]` | P0-04, P1-09 |
| `trusted` в `mod.toml` | `ScriptHost::LoadMods` | серверная/user-политика во flags, не поле манифеста | P2-04, S-04 |
| `mod.types` / `mod.modes` | старый API загрузки | `mod:init(mod_schema)` | P1-09 |
| `vangers.mode` | `live_session.cpp`, старые режимы | `ctx.multiplayer_mode` / `MultiplayerMode` | P1-06, P1-07 |
| `vangers.net.*`, `vangers.net.entities` | `live_session.cpp` | `ctx.net.objects` и `ObjectCreation` | P0-14, P1-05, P2-01 |
| `content/types.toml` | schema 1 loader | `mod:init` + `add_object_type` | P1-09, P3-02 |
| `content/modes.toml` | schema 1 loader | `mod:init` + `add_multiplayer_mode` | P1-09, P3-02 |
| `entity` (запись) | `gameplay_hooks`, `network_*`, `live_session` | `object` | P2-01, P3-03 |
| `state` | `EntityStateField*`, `state_schema` | `properties` | P3-03 |
| `permission` | старые authority-правила | `access` | P3-03 |
| `config` | `GameConfig`, `game_mode.fields` | `settings` | P3-03 |
| `role` | `GameModeAuthorityRule.role` | `slot` | P3-03 |
| `presentation` | `GameModePresentation` | `view` | P3-03 |
| `scripted` (публичный kind) | `GameModeDefinition.kind` | `lua` / `ctx`-режим | P0-12, P3-03 |
| `mode` | старые имена полей | `multiplayer_mode` | P3-03 |
| `Object` как schema handle | schema/behavior API | `ObjectType` | P0-05, P3-03 |

Правила:

- каждая строка имеет задачу; после P3 legacy-элементы удалены либо
  заменены target-именами;
- `P0-*` — target-путь; `P1`/`P2` — миграция; `P3` — удаление старых
  имён и форматов;
- серверные артефакты и их поля перечислены в задачах `S-01`..`S-12`
  и в [08-multiplayer.md](08-multiplayer.md).
