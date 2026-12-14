# 12. План рефакторинга

Статус: рабочий чеклист к [спецификации, ревизия 6](README.md).
Спецификация отвечает на вопрос «что должно получиться»; этот файл — «в
каком порядке и какими PR это делать».

## 12.0. Связь с глобальным чеклистом и планом

Канонический feature-level чеклист — в
[`docs/scripting/spec/checklist.md`](../../scripting/spec/checklist.md):
он отвечает, что уже сделано (`MOD-*`, `NET-06`..`NET-09`, `EXT-*`,
`MIG-08`). Продуктовая рамка и критерии приёмки — в
[`api-and-mods-consistency-plan.md`](../../api-and-mods-consistency-plan.md),
разделы [10 «Миграция»](../../api-and-mods-consistency-plan.md#10-миграция)
и [11 «Критерии приёмки»](../../api-and-mods-consistency-plan.md#11-критерии-приёмки).
Этот файл — инженерная декомпозиция target-спецификации (ревизия 6):
что делать, в каком порядке и какими PR.

| Документ | Отвечает на вопрос |
| --- | --- |
| [`scripting/spec/checklist.md`](../../scripting/spec/checklist.md) | что уже сделано (as-built) |
| [README.md](README.md) | что должно быть (target) |
| [`api-and-mods-consistency-plan.md`](../../api-and-mods-consistency-plan.md) | зачем и критерии приёмки |
| этот файл | в каком порядке и какими PR |

При расхождении терминов приоритет у спецификации ревизии 6; статус
фич — у `scripting/spec/checklist.md`; порядок работ — у этого файла.

| Глобальный чеклист | Задачи |
| --- | --- |
| `MOD-01`..`MOD-06` | P0-02..P0-16, P1-07, P2-03 |
| `NET-06`..`NET-09` | P2-01..P2-09, S-01..S-12 |
| `EXT-01`..`EXT-12` | P0-05..P0-15, P0-24, P1-01..P1-03, P2-01, P2-09 |
| `MIG-08` | P2-04, P2-05, S-01..S-12 |

| Глобальный план (rev 4) | Спецификация (rev 6) |
| --- | --- |
| `contract` | `mod_schema` |
| `type` (схема) | `object_type` |
| `Object` (schema handle) | `ObjectType` |
| `state` | `properties` |
| `permission` | `access` |
| `config` | `settings` |
| `entity` | `object` |
| `net.entities` | `net.objects` |

См. также:

- [10-migration.md](10-migration.md) — старые имена, TOML → Lua и
  [чек-лист миграции мода](10-migration.md#1010-чек-лист-миграции-мода);
- [09-tooling.md](09-tooling.md) — CLI, dump, диагностика и тесты;
- [appendix-b-limits-errors.md](appendix-b-limits-errors.md) — лимиты и
  коды ошибок;
- [appendix-c-legacy-inventory.md](appendix-c-legacy-inventory.md) —
  legacy-имена и задачи, которые их убирают.

## 12.1. Как пользоваться

- Один пункт — один mergeable PR, если в пункте не сказано «пакет».
- Пункт не начинается, пока не выполнены его зависимости.
- `[x]` — код в основной ветке, тесты и документация обновлены.
- `[ ]` — не начато; `[~]` — в работе (ставьте вручную).
- Если пункт меняет поведение, он обновляет `docs/spec/mod-api` и
  `docs/scripting/spec` в том же PR.
- Перед закрытием этапа прогоняется gate из 12.3.

## 12.2. Инварианты

- P0 не ломает schema 1 и старые имена.
- P1 переводит встроенные моды и примеры, но старые алиасы живы.
- P2 меняет провод и сервер; старый клиент становится несовместим.
- P3 удаляет алиасы не раньше чем через два релиза после P1.
- Сервер не читает Lua и TOML ни на одном этапе.
- `mod_schema` — данные, `mod:start` — поведение. Это разделение не
  размывается.
- Новый код использует `object_type` для типа, `object` для экземпляра,
  `properties`, `visible_to`, `access`, `settings`, `slot`, `view`,
  `lua`. Старые термины живут только в алиасах и
  migration-документации.

## 12.3. Этапы и gate

| Этап | Что появляется | Gate |
| --- | --- | --- |
| P0 | schema 2, `mod:init` / `mod:start`, `mod_schema`, CLI, хеши | schema 2 мод загружается рядом со schema 1; `vangers mod schema` стабилен; примеры проходят `validate`; провод не менялся |
| P1 | `vangers.world`, `vangers.content`, `vangers.net.objects`, `vangers.multiplayer_mode`, `requires` | встроенные моды и примеры на schema 2; старые имена — только алиасы; новых старых имён в коде нет |
| P2 | `VANGERS-MODS/2`, `VANGERS-OBJECTS/4`, `VANGERS-GAMECONFIG/4` | клиент и сервер понимают артефакты; хеши и mismatch работают; save/replay мигрируют |
| P3 | удаление старого | старые имена, TOML-схема и schema 1 удалены; два релиза после P1 прошли |

## 12.4. P0 — фундамент

### P0-A. Манифест и загрузчик

- [x] **P0-01. Инвентаризация legacy-поверхности.**
  - Собрать список: `entry`, `capabilities`, `content`, `trusted`,
    `mod.types`, `mod.modes`, `vangers.mode`, `vangers.net.*`,
    `content/types.toml`, `content/modes.toml`, `entity`, `state`,
    `permission`, `config`, `role`, `presentation`, `scripted`.
  - Для каждого пункта указать задачу P1/P2/P3, которая его убирает.
  - **Сделано:** таблица в
    [appendix-c-legacy-inventory.md](appendix-c-legacy-inventory.md).
  - **Готово:** список полный; ни один legacy-элемент не остался без
    задачи.

- [x] **P0-02. `ModManifest` и строгий парсер schema 2.**
  - Новый `src/script/mod_manifest.{h,cpp}`: ключи `schema`, `name`,
    `version`, `api`, `requires`, `dependencies`.
  - Проверки: unknown key, semver, grammar имени, grammar зависимостей,
    topological sort, missing/cycle/version conflict.
  - `ScriptHost::LoadMods` читает schema 2 новым парсером, schema 1 —
    старым.
  - **Файлы:** `src/script/script_host.{h,cpp}`,
    `src/script/mod_manifest.{h,cpp}`,
    `tests/script_mod_manifest_test.cpp`.
  - **Сделано:** парсер, semver/name/capability/dependency checks,
    `ModVersionSatisfies`, интеграция в `ScriptHost`, version conflict и
    missing dependency, тесты; strict-режим `LoadMods` с
    `manifest_missing`, тест; `manifest_dependency_failed` для
    зависимого мода, чья зависимость не загрузилась.
  - **Готово:** все `manifest_*` коды покрыты тестами;
    `content/types.toml` в schema 2 даёт
    `manifest_legacy_mod_schema_file`.

- [x] **P0-03. `ModPackage` и один загрузчик.**
  - Один объект на мод: `root`, `manifest`, `chunk`, `mod`, `mod_schema`,
    `behavior`, `status`, `errors`.
  - `ScriptHost` и `GameData` не парсят `mod.toml` двумя разными
    парсерами; `NetworkMods()` отдаёт только `loaded`.
  - **Файлы:** `src/script/script_host.{h,cpp}`,
    `src/script/game_data.{h,cpp}`, `src/script/script_engine.{h,cpp}`.
  - **Сделано:** `ModPackage` со статусами, `ScriptHost::Packages()`,
    один `toml::parse` на манифест, schema 2 использует уже разобранную
    таблицу, `mod_schema` и `behavior` в пакете; `chunk`/`module`
    заполняются; failed-пакеты остаются в `Packages()` с `errors`;
    `ManifestParseCount()` и явный тест «3 мода = 3 parse».
  - **Готово:** один read/parse на мод; failed-мод не попадает в
    manifest.

- [x] **P0-04. `main.lua` и `content/` по соглашению.**
  - В schema 2 нет `entry`; `main.lua` лежит в корне; `content/` — по
    соглашению.
  - `main.lua` без `return mod` — `manifest_bad_module`; мод без
    `main.lua` и `content/` — `manifest_empty_mod`.
  - **Файлы:** `src/script/script_host.cpp`,
    `tests/script_module_test.cpp`.
  - **Сделано:** обнаружение `main.lua`/`content/`, `manifest_empty_mod`,
    `manifest_content_capability`,
    `manifest_legacy_mod_schema_file`, проверка «main.lua вернул таблицу»;
    `mod:init`/`mod:start` ошибки приходят как `manifest_bad_module` /
    `mod_behavior` до загрузки пакета.
  - **Готово:** schema 2 мод без `entry` загружается; content-only мод
    не требует `main.lua`.

### P0-B. Схема

- [x] **P0-05. C++ модель `mod_schema`.**
  - Новые типы: `ObjectTypeSchema`, `PropertySchema`,
    `MultiplayerModeSchema`, `ObjectTypeSlot`, `AccessRule`,
    `SettingSchema`, `CompiledModSchema`.
  - `TypeRecord` и `GameModeDefinition` остаются внутренним
    представлением; компилятор заполняет их.
  - **Файлы:** новый `src/script/mod_schema.{h,cpp}`,
    `src/script/type_registry.{h,cpp}`,
    `src/script/game_mode.{h,cpp}`.
  - **Сделано:** модель, `ObjectVisibility` / `ModAccess`,
    `ObjectTypeSchema` отделён от runtime `Object`, нормализация,
    валидация имён/диапазонов/слотов/access/settings, компилятор в
    `TypeRegistry` / `GameModeRegistry`, тесты.
  - **Готово:** модель выражает все примеры из `examples/`; в core нет
    Lua-типов.

- [x] **P0-06. `mod_schema` userdata и `add_object_type` /
  `add_multiplayer_mode`.**
  - Lua API: `mod_schema:add_object_type(name, spec)` возвращает handle
    типа объекта, `mod_schema:add_multiplayer_mode(name, spec)` — handle
    режима.
  - `version` — необязательный, default `1`; `visible_to` обязателен;
    `team` только при `visible_to = "team"`; `properties` — таблица;
    `object_types` — слоты; `access`; `settings`.
  - **Файлы:** новый `src/script/mod_schema_lua.{h,cpp}`,
    `src/script/script_engine.cpp`.
  - **Сделано:** userdata, object type/mode handles,
    `add_object_type` / `add_multiplayer_mode`,
    properties/access/settings, гарантированные `path:line` в
    диагностике, тесты; `examples/mods/turret` и
    `examples/mods/control_point` проходят `validate`.
  - **Готово:** turret и control-point примеры строят схему; ошибки
    содержат путь и строку.

- [x] **P0-07. Песочница `mod:init`.**
  - Отдельный `lua_State` или окружение: чистый stdlib, без `vangers`,
    `io`, `os`, `require`, `debug`, `math.random`.
  - `mod:init` вызывается один раз; ошибка исключает мод.
  - **Файлы:** новый `src/script/mod_schema_lua.{h,cpp}`,
    `src/script/script_engine.cpp`.
  - **Сделано:** отдельный `lua_State`, safe libs, блокировка
    `vangers`/`io`/`os`/`require`/`debug`/`math.random`, один вызов
    `mod:init`, вычисляемые схемы, sandbox-тесты.
  - **Готово:** sandbox-тесты; вычисляемые схемы (цикл `for wave = 1, 5`)
    работают.

- [x] **P0-08. Валидация схемы.**
  - Все `mod_schema_*` коды; порядок проверок из
    [03-mod-schema.md, 3.8](03-mod-schema.md#38-валидация); лимиты из
    [appendix-b](appendix-b-limits-errors.md#b2-лимиты-mod_schema).
  - `mod_schema_frozen` после `mod:init`;
    `mod_schema_ext_objects_disabled` при `--ext-types=off`.
  - **Файлы:** `src/script/mod_schema.{h,cpp}`,
    `src/script/mod_schema_lua.{h,cpp}`, `src/script/script_host.{h,cpp}`.
  - **Сделано:** порядок 3.8 (имена → visible_to/team → свойства →
    слоты → access → settings), общие лимиты в `mod_schema.h`, коды для
    каждого шага, `mod_schema_ext_objects_disabled` в sandbox и
    `ScriptHost::SetExtTypesEnabled`, заморозка после `mod:init` с
    прогоном финализаторов, `path:line` для ошибок валидации,
    table-driven тесты на коды и лимиты.
  - **Готово:** table-driven тест на каждый код; ошибка содержит
    `path:line`.

- [x] **P0-09. Компилятор и нормализация.**
  - Сортировка объектов, свойств, режимов, слотов, access и settings;
    type tags `i` / `b` / `t`.
  - Заполнение `TypeRegistry` и `GameModeRegistry`;
    `mod_schema_hash`.
  - **Файлы:** `src/script/mod_schema_compile.{h,cpp}`,
    `src/script/type_registry.cpp`, `src/script/game_mode.cpp`,
    `src/script/script_host.{h,cpp}`.
  - **Сделано:** `CompileModSchema`, `ComputeModSchemaHash`,
    `ScriptHost::CompileModSchemas`, object type records со
    `state_schema`, scripted `GameModeDefinition` со слотами, access,
    settings и диапазонами, multi-segment имена object type в
    `TypeRegistry`, тесты на порядок, dump и ошибки.
  - **Готово:** порядок вызовов не меняет hash; dump ↔ compiled schema.

- [x] **P0-10. Хеши загрузки.**
  - `package_hash`, `manifest_hash`, `mod_schema_hash`,
    `behavior_hash`, `view_hash` по
    [08-multiplayer.md, 8.6](08-multiplayer.md#86-хеши).
  - FNV-1a 64, lowercase hex, 16 символов; aggregate по модам.
  - **Файлы:** `src/script/mod_hash.{h,cpp}`,
    `src/script/script_host.cpp`.
  - **Сделано:** per-mod package/manifest/mod_schema/behavior/view
    hashes, `FormatHash`, aggregate по модам без учёта порядка,
    `ScriptHost::AggregateHashes`, CLI-вывод, sensitivity-тесты
    `README.md` vs `main.lua`.
  - **Сделано (view):** `ComputeModHashes` принимает
    `CompiledModBehavior`; `view_hash` строится из отсортированных
    default view object types и mode cosmetics (title, driver, radii,
    checkpoint model/scale, start message); `vangers_mod hash` запускает
    behavior.
  - **Готово:** golden tests; изменение `README.md` меняет package, но
    не behavior.

### P0-C. Поведение

- [x] **P0-11. `mod:start` и `register_object_type`.**
  - `mod:register_object_type(name)` возвращает `ObjectType`; сеттеры
    `set_model`, `set_height`, `set_scale`, `set_label`; callbacks
    `on_create`, `on_tick`, `on_damage`, `on_destroy`.
  - Регистрация только в `mod:start`; unknown/duplicate/outside —
    ошибки.
  - `mod:on_stop(ctx)` вызывается в обратном порядке после остановки
    новых callbacks/таймеров и до отмены подписок; ошибка — warning.
  - **Файлы:** `src/script/mod_behavior.{h,cpp}`,
    `src/script/behavior_host.{h,cpp}`,
    `src/script/scripted_object.{h,cpp}`,
    `src/script/live_session.cpp`.
  - **Сделано:** `RunModBehaviorSandbox`, registration proxy,
    `ObjectType` handle и сеттерами/callbacks, коды
    `behavior_unknown_object_type` / `behavior_duplicate_registration` /
    `behavior_duplicate_callback` / `behavior_bad_setter`, CLI
    `validate` запускает behavior (кроме `--no-behavior`),
    `ScriptHost::LoadMods` сохраняет `CompiledModBehavior`, тесты.
  - **Сделано (live):** `LiveBehaviorHost` вызывает `mod:start` в
    рабочей VM, хранит registry-refs на `on_create`/`on_tick`/
    `on_damage`/`on_destroy`, `ctx.log` и `Object:id/object_type/get/
    set/is_valid`; `BehaviorHost` делегирует schema 2 типы,
    `ScriptedObjectRuntime` регистрирует их для `TypeCategory::Object`,
    `mod:on_stop` вызывается в обратном порядке и ошибки идут в
    warnings; `ScriptedObjectStore::Spawn` принимает schema 2 тип без
    записи в sealed base registry.
  - **Осталось:** физический view/physical sink для schema 2 объектов
    (сейчас view хранится в `Object`, но рендер идёт через legacy
    `vangers.game.command`).
  - **Готово:** turret example работает в single-player; schema 2
    `ctx.net.objects.create` проходит через `LiveScriptSession` и
    network sink.

- [x] **P0-12. `register_multiplayer_mode` и `MultiplayerMode`.**
  - `set_title`, `set_setting_default`, `on_start`, `on_tick`,
    `on_finish`, `on_host_start`, `finish`,
    `use_checkpoint_race`, `use_timed_race`.
  - Драйверы, конфликты, обязательные default'ы.
  - **Файлы:** `src/script/mod_behavior.{h,cpp}`,
    `src/script/game_mode.{h,cpp}`, `src/script/live_session.{h,cpp}`.
  - **Сделано:** `register_multiplayer_mode`, mode handle, title,
    setting defaults с проверкой типа/диапазона, callbacks, finish,
    driver choice и conflict, helper-сеттеры, проверки
    unregistered mode / missing default, тесты.
  - **Сделано (live):** `LiveBehaviorHost` регистрирует режимы в
    `mod:start`, хранит registry-refs на callbacks, `ctx.settings`,
    `ctx.multiplayer_mode.setting/show_message/finish`, `StartMode` /
    `TickMode` / `HostStartMode` / `FinishMode` с идемпотентным finish;
    обязательные слоты/настройки/сеттеры драйверов проверяются в
    sandbox (`behavior_missing_slot` / `behavior_missing_setting` /
    `behavior_missing_setter`), тесты.
  - **Сделано (live session):** `ScriptHost::CompileModSchemas` заполняет
    `LiveScriptSession::ModGameModes()`, `Tick` запускает/tick'ает
    schema 2 mode из `LiveGameModeContext`, вызывает `on_host_start`,
    передаёт `finish` в `LiveModeSink` и не дублирует legacy-handler
    ошибкой.
  - **Осталось:** сетевой mode runtime для двух клиентов (S/P0-22).
  - **Готово:** control-point и checkpoint-race примеры;
    `behavior_*` тесты; schema 2 mode живёт в live session.

- [x] **P0-13. `ctx` и gating.**
  - Core: `log`, `diagnostics`, `events`, `timer`, `rng`, `save`,
    `mods`.
  - Host: `content`, `world`, `net`, `multiplayer_mode`, `input`, `ui`,
    `audio`, `fx` — только по `requires`.
  - `ctx` read-only; `requires_missing` с подсказкой, какую capability
    добавить.
  - **Файлы:** `src/script/mod_behavior.cpp`,
    `src/script/live_session.cpp`.
  - **Сделано:** validation `ctx` с `name`/`version`/`api`, core-поля,
    host-поля по `requires`, ошибка `mod '<name>' requires '<cap>'`,
    `ctx_read_only` на запись, negative-тесты для `ui` и записи;
    вложенные таблицы (`ctx.net.objects`, `ctx.content.types`) завёрнуты
    в read-only proxy; `ctx.mods` содержит read-only таблицы для
    declared dependencies.
  - **Сделано (live):** `LiveBehaviorHost` выдаёт `ctx.net` только при
    `net.*` в `requires`, `ctx.mods` содержит реальные public values
    загруженных зависимостей, а live `ctx` и вложенные таблицы — read-only
    proxy; тесты `has_net() == false` и `ctx_read_only`.
  - **Готово:** negative-тесты на каждую capability.

- [x] **P0-14. `ctx.net.objects` и `ObjectCreation`.**
  - `create` возвращает `ObjectCreation`; `get`, `find`, `delete`,
    `on`; `Object:get`, `set`, `set_view`, `set_visible_to`, `delete`,
    `on`.
  - Coalescing, revision, `created` / `rejected` в одном тике.
  - **Файлы:** `src/script/live_session.cpp`, новый
    `src/script/object_handle.{h,cpp}`, `src/network_entity*`.
  - **Сделано:** live `ctx.net` с `status`, `objects.create/get/find/
    delete/on`; `ObjectCreation` (`id`, `state`, `on_created`,
    `on_rejected`, `cancel`) с очередью тика; `Object` (`get`, `set`,
    `set_view`, `set_visible_to`, `delete`, `on`, `revision`, `view`,
    позиция/мир/владелец, `can_update`/`can_delete`); property
    defaults/validation; сетевой sink, coalescing нескольких `set` в
    один update, revision и `stale_revision`; `created`/`updated`/
    `removed`/`rejected` события; `on_rejected` для `server_rejected`;
    интеграция с `LiveScriptSession`; тесты.
  - **Осталось:** сверка с серверным snapshot (`Entities()`) и
    перенос remote id в локальные handles (S-задачи, отдельный
    server-репозиторий).
  - **Готово:** turret и control-point создают объекты; `on_rejected`
    приходит; stale revision обрабатывается.

- [x] **P0-15. `ctx.multiplayer_mode` и контекст режима.**
  - `context`, `setting`, `is_host`, `object_type`, `show_message`,
    `set_compass`, `set_spawn`, `finish`.
  - `ctx.settings`; обычная single-player кампания →
    `context() == nil`.
  - **Файлы:** `src/script/behavior_host.cpp`,
    `src/script/live_session.cpp`, `src/script/game_mode.cpp`.
  - **Сделано:** live mode ctx с `settings`, `multiplayer_mode.setting/
    is_host/object_type/context/show_message/finish`; `context()` отдаёт
    mode name/version/settings/world/station/tick/time/map_size из
    `LiveGameModeContext`; `object_type(slot)` возвращает `ObjectType`
    handle; `set_compass`/`set_spawn` вызывают `LiveModeSink` (или
    `nil, not_available` без sink); тест на control-point-style mode.
  - **Готово:** control-point читает `ctx.settings` и `mode_ctx`;
    `context()` возвращает `nil`, пока режим не активен; compass/spawn
    intents доходят до live-сессии.

- [x] **P0-16. `vangers.api` и `vangers.mods`.**
  - `api.version = 2`, `engine_version`, `features`, `require`.
  - `vangers.mods.<name>` read-only; публичные функции мода.
  - **Файлы:** `src/script/script_engine.cpp`,
    `src/script/script_host.cpp`.
  - **Сделано:** `kApiVersion = 2`, `vangers.api` с version/
    engine_version/features/require, `vangers.mods` как read-only proxy,
    публикация загруженных модов и тест на запись.
  - **Сделано (P0-16):** `features` отражает поддержку host-пространств;
    schema 2 module environment скрывает глобальный `vangers` (core
    scripts и legacy schema 1 модули сохраняют доступ), тест
    `vangers.mods.alpha.vangers_hidden()`.
  - **Готово:** core-скрипт вызывает `vangers.mods.turret.deploy`; мод
    не видит глобальный `vangers`.

### P0-D. Инструменты

- [x] **P0-17. CLI `vangers mod ...`.**
  - `validate`, `schema`, `hash`, `list`; exit codes; stderr;
    `--format`; `--no-behavior`; `contract` — deprecated-алиас `schema`.
  - **Файлы:** `src/script/mod_tool.{h,cpp}`, `tools/vangers_mod.cpp`,
    target `vangers_mod`, `tests/script_mod_tool_test.cpp`.
  - **Сделано:** `RunModTool`, target `vangers_mod`, manifest+schema
    validation, behavior validation через validation ctx, TOML/JSON dump,
    hashes, list, exit codes 0/1/2, `contract`, `--no-behavior`.
  - **Готово:** `vangers mod validate mods/turret` и
    `vangers mod schema mods/turret` работают.

- [x] **P0-18. Validation ctx.**
  - Заглушки host-пространств; мутации возвращают
    `nil, not_available`; таймеры не тикают; регистрация записывается.
  - **Файлы:** `src/script/mod_behavior.cpp`, `tools/vangers_mod.cpp`.
  - **Сделано:** `ctx` со core- и host-заглушками, `status().connected =
    false`, пустые `find`/`list`, `local_player = nil`, mutations
    `nil, not_available`, no-op timer/events, регистрация object types
    записывается.
  - **Готово:** `validate` работает без игры; `--no-behavior` пропускает
    `mod:start`.

- [x] **P0-19. Dump схемы.**
  - Стабильный TOML; сортировка; `team` только если задан;
    `required` / `opaque` только если `true`; `--format json`.
  - **Файлы:** `src/script/mod_schema_dump.{h,cpp}`.
  - **Сделано:** стабильный TOML dump, нормализация, JSON dump,
    тест обратного парсинга, подключение к CLI.
  - **Готово:** dump парсится обратно; два запуска идентичны.

- [x] **P0-20. `hash` и CI-рецепт.**
  - Печать `name`, `version`, `package`, `manifest`, `mod_schema`,
    `behavior`, `view`.
  - **Файлы:** `src/script/mod_hash.{h,cpp}`, `src/script/mod_tool.cpp`,
    `tools/vangers_mod.cpp`.
  - **Сделано:** FNV-1a 64, 16 lowercase hex, per-mod package/manifest/
    schema/behavior, view-заглушка до P0-16, стабильный вывод и CLI-тест.
  - **Готово:** `vangers mod hash` стабилен; CI diff dump.

### P0-E. Тесты и документация

- [x] **P0-21. Unit-тесты.**
  - Манифест, зависимости, schema validation, sandbox, dump, hash,
    limits.
  - **Файлы:** `tests/script_mod_manifest_test.cpp`,
    `tests/script_mod_schema_test.cpp`,
    `tests/script_mod_schema_lua_test.cpp`,
    `tests/script_mod_schema_dump_test.cpp`,
    `tests/script_mod_schema_compile_test.cpp`,
    `tests/script_mod_behavior_test.cpp`,
    `tests/script_mod_tool_test.cpp`.
  - **Готово:** `ctest -R mod_` зелёный.

- [x] **P0-22. Integration-тесты.**
  - Single-player: мод загружается, объект создаётся, view рисуется.
  - Multiplayer: два клиента; mismatch; rejection; host migration;
    unload.
  - **Файлы:** `tests/script_live_session_test.cpp`,
    `tests/script_live_network_test.cpp`,
    `tests/script_mod_content_test.cpp`.
  - **Сделано:** schema 2 мод загружается в `LiveScriptSession`,
    `ctx.net.objects.create` доходит до network sink, `on_created`
    срабатывает на тике, update coalescing/revision и `on_rejected`
    проверены; single-player runtime покрыт
    `script_scripted_runtime_test`; два клиента через общий relay видят
    `created`/`updated`; `not_authorized` приходит в `on_rejected`;
    `stale_revision` повторяется; `on_host_start` вызывается; `on_stop`
    и очистка подписок проверены.
  - **Осталось:** mismatch join по behavior/schema hash выполняется
    сервером (S-09); физический рендер view — P1/P2.
  - **Готово:** acceptance из
    [09-tooling.md, 9.6](09-tooling.md#96-тесты).

- [x] **P0-23. Determinism-тесты.**
  - Два dump/hash идентичны; `math.random` в схеме не компилируется;
    порядок `add_object_type` не влияет на hash.
  - **Готово:** тесты в CI.

- [x] **P0-24. Примеры и as-built docs.**
  - `examples/turret`, `control-point`, `checkpoint-race`,
    `content-only` проходят `validate`.
  - Обновить `docs/scripting/spec` и `docs/scripting/network-mods.md`
    ссылками на target.
  - **Готово:** `vangers mod validate` на всех примерах; ссылки
    резолвятся.

## 12.5. P1 — пространства и миграция

- [x] **P1-01. `vangers.world`.**
  - `get`, `list`, `find`, `neighbors`, `local_player`,
    `list_players`, `list_actors`, `tick`, `time_ms`, `state_hash`,
    `reload`.
  - `vangers.game` и `vangers.sim` — алиасы; live и headless дают одну
    форму.
  - **Файлы:** `src/script/live_session.cpp`,
    `src/script/headless_world.cpp`, новый
    `src/script/world_api.{h,cpp}`.
  - **Сделано (live):** `vangers.world`/`vangers.sim` — те же таблицы,
    что `vangers.game`; `list`, `list_actors`, `list_players`,
    `local_player`, `time_ms`; `find` принимает `actor_id`/`id`,
    `actor_kind`, `world_id`, `near`.
  - **Сделано (headless):** `vangers.world`/`vangers.game`/`vangers.sim`
    — алиасы; те же `get/list/find/neighbors/local_player/list_players/
    list_actors/tick/time_ms/state_hash/reload/entities/actors`.
  - **Сделано:** общий read-adapter `WorldReadAdapter`; live и headless
    используют один `PushWorldActorTable`, один фильтр и одну
    neighbor-логику. `get` и `neighbors` в обоих режимах принимают
    actor id; headless дополнительно сохраняет legacy-форму
    `(index, generation[, radius])` и поля `index`/`generation` в
    snapshot. Headless `reload()` возвращает `false` (hot reload не
    поддерживается), `time_ms` задаётся `SetNowMs`.
  - **Готово:** `script_world_api` сравнивает одинаковый Lua-digest
    live/headless, включая поля акторов, `find`, `neighbors`, тик,
    время, форму `state_hash` и `reload`.

- [x] **P1-02. `vangers.content`.**
  - `data`, `types`, `packs`, `text`, `toml`; `vangers.data.*` —
    алиасы.
  - **Файлы:** `src/script/game_data.cpp`,
    `src/script/script_engine.cpp`.
  - **Сделано:** `vangers.content.data/types/packs/text/toml`;
    `content.data` и `types` — те же таблицы, `packs` — список
    загруженных content-паков; `vangers.data` остаётся.
  - **Сделано (text/toml):** `vangers.content.text` указывает на ту же
    таблицу, что `vangers.text` и `vangers.data.text`;
    `vangers.content.toml` — на ту же таблицу, что `vangers.toml` и
    `vangers.data.toml`. `data/text` и `data/toml` заполняют эти
    таблицы (`get/format/...`, `parse`), поэтому placeholder-функции
    удалены. `content.from_toml`/`text.from_toml` сохраняют явную
    ошибку, если `data/toml` ещё не загружен.
  - **Готово:** `script_mod_content` (алиасы), `script_lua_rules`
    (`content.text.get`, `content.toml.parse`), live-сессия
    (`content.text == vangers.text`); gating по `content`.

- [x] **P1-03. `vangers.net.objects` и `vangers.net.actions`.**
  - `net.create/update/delete` → `net.objects.*`; очередь actions.
  - **Файлы:** `src/script/live_session.cpp`,
    `src/script/live_network.h`, `src/network.cpp`,
    `src/network_entity*`.
  - **Сделано:** `vangers.net.objects` содержит `entities/get/
    create/update/delete`; `vangers.net.actions` содержит `chat/
    respawn/team/request/pending/clear` с очередью на 32 записи;
    старые `net.create/update/delete` остаются.
  - **Сделано (sink):** `Tick()` дренирует `net.actions` через
    `LiveNetworkSink::SubmitAction`; успешные действия учитываются в
    `NetworkIntentsApplied()`, отказы пишут `LastNetworkError()`, очередь
    очищается. `LiveNetworkBridge` отправляет `chat` существующим
    `MessageDispatcher`, а `respawn`/`team`/`request` явно отклоняет до
    появления серверного протокола (S-задачи).
  - **Готово:** `script_live_network` проверяет доставку payload'ов,
    счётчик intents, очистку pending и отчёт об отказе; старые имена —
    алиасы.

- [x] **P1-04. `vangers.input`.**
  - `new_queue`, `request`, `pending`, `clear`, `actions`;
    `vangers.player` — алиас.
  - **Файлы:** `src/script/script_engine.cpp`,
    `src/script/live_session.cpp`.
  - **Сделано:** `vangers.input.pending/clear/request/actions`,
    `vangers.player` — тот же таблица; pending читает
    `LiveScriptSession::PendingInput()`, request ставит ключ в обычную
    очередь.
  - **Готово:** input-тесты.

- [x] **P1-05. `vangers.multiplayer_mode`.**
  - `vangers.mode` — алиас; `show_message`;
    `context`, `setting`, `object_type`, `finish`.
  - **Файлы:** `src/script/live_session.cpp` (`LuaMode*`).
  - **Сделано:** `vangers.multiplayer_mode` и `vangers.mode` — одна
    таблица; `show_message`, `setting` (по ключу), `context`, `finish`,
    `object_type` (legacy-заглушка `nil, not_available`), `register`,
    `config`, compass/spawn.
  - **Готово:** control-point без `vangers.mode`; mode aliases test.

- [x] **P1-06. `vangers.world.command.*`.**
  - `inventory.add`, `trade.buy`, `combat.damage`, `spawn.object`,
    `travel.enter_town`, `get_results`.
  - `vangers.game.command.*` — алиасы.
  - **Файлы:** `src/script/live_session.cpp`, `src/uvs/live_*`.
  - **Сделано:** `vangers.world.command` содержит `inventory`,
    `trade`, `combat`, `spawn`, `travel`, `get_results`; плоские
    `vangers.game.command.*` сохранены, `command.travel` — callable
    table с `__call` для старого вызова.
  - **Готово:** command-тесты; capability `inventory`, `trade`,
    `combat`, `spawn`, `travel`.

- [x] **P1-07. Встроенные моды на schema 2.**
  - `scripts/mods/turret` и `scripts/mods/example`: `mod:init` /
    `mod:start`, `requires`, `add_object_type`, `add_multiplayer_mode`.
  - `hot_zone` → `control_point`.
  - **Файлы:** `scripts/mods/**`, `tests/script_fixtures/**`.
  - **Сделано:** оба встроенных мода переписаны на `mod.toml` schema 2
    с `main.lua`, `requires` и `mod:init`/`mod:start`;
    `scripts/mods/example` объявляет
    `example:control_point_marker`, `example:control_point_result` и
    режим `example:control_point` (вместо `example:hot_zone`);
    `scripts/mods/turret` объявляет `turret:turret` и не регистрирует
    режим. `types.toml`/`modes.toml` и legacy `init.lua` из
    `scripts/mods` удалены. Полные schema 1 сценарии (`example:snake`,
    timed race, campaign, `hot_zone`, key-туррель) перенесены в
    `tests/script_fixtures/legacy_mods/**`, чтобы сохранить покрытие.
  - **Готово:** `script_game_mode_test` проверяет, что legacy-загрузчик
    не видит schema 2 типы/режимы, а live-сессия компилирует
    `example:control_point` и регистрирует `turret:turret`;
    `script_live_session_test` гоняет legacy-поведение из фикстур;
    `vangers_mod validate`/`schema` проходят для обоих встроенных модов.

- [x] **P1-08. `requires` enforcement.**
  - `ctx` не содержит неразрешённых пространств;
    `manifest_content_capability`; `vangers` недоступен моду.
  - **Файлы:** `src/script/mod_context.cpp`,
    `src/script/script_host.cpp`.
  - **Сделано:** validation `ctx` возвращает `requires_missing`-ошибку
    для необъявленного host-поля; live `ctx.net` скрыт, если `net.*`
    нет в `requires`; `manifest_content_capability` проверяется;
    schema 2 module environment скрывает глобальный `vangers`.
  - **Готово:** negative-тесты по каждой capability.

- [x] **P1-09. Content TOML без legacy-секций.**
  - Запретить `[[objects]]` и `[[game_modes]]` в `content/**/*.toml`;
    ошибка `manifest_legacy_mod_schema_section`.
  - **Файлы:** `src/script/game_data.cpp`.
  - **Сделано:** `ContentPackManifest` хранит `schema`; для `schema = 2`
    секции `objects`/`game_modes` отклоняются с
    `manifest_legacy_mod_schema_section`.
  - **Готово:** тест на каждый legacy-раздел.

- [x] **P1-10. P1 docs и тесты.**
  - Обновить `docs/scripting/*`, `docs/spec/mod-api/*`, changelog.
  - **Сделано:** в [11-global-api.md](11-global-api.md#1112-as-built-после-p1-алиасов)
    добавлен as-built раздел с реализованными P1-алиасами; статусы
    P1-01/P1-02/P1-03/P1-07 отмечены в чеклисте.
  - **Готово:** `ctest`; примеры; нет новых предупреждений.

## 12.6. P2 — протокол и сервер

- [~] **P2-01. `VANGERS-OBJECTS/4`.**
  - `NetworkEntity*` → `NetworkObject*` (или alias),
    `state` → `properties`, `visible_to`, `team`, `content_hash`.
  - `OBJECT_REJECTED`; creation/handle semantics; symbol ids.
  - **Файлы:** `src/network_entity.{h,cpp}`,
    `src/network_entity_store.*`, `src/network_entity_world.*`,
    `src/network_game_mode_runtime.*`, `src/network.{h,cpp}`,
    `src/zmod_client.*`.
  - **Сделано:** канонические `NetworkObject*` типы и функции с
    `NetworkEntity*` aliases; registry v4 несёт `visible_to`, `team`,
    `properties` (nullable `min`/`max`/`max_text` по типу) и
    `content_hash` (FNV-1a по нормализованному ObjectTypeRecord);
    `content_hash` вычисляется `ComputeNetworkObjectTypeContentHash`,
    symbol ids детерминированы сортировкой по `name`. Create/update/record
    wire несут `properties`, top-level `visible_to`/`team`; `LiveNetworkEntity`
    и live behavior host используют `properties`/`visible_to`/`team`.
    Schema 2 object types из `LiveScriptSession::ModTypes()` входят в
    локальный object registry вместе с content types и сохраняют
    visibility/team из `mod_schema`. Локальная проверка
    `ctx.net.objects` использует `slots`/`access`/`default_access`
    активного `VANGERS-GAMECONFIG/4` (side-моды без слота получают
    default). `OBJECT_REJECTED` (`0xE7`) парсится и через
    `LiveScriptSession::QueueNetworkRejection` доходит до
    `ObjectCreation:on_rejected`; `ENTITY_CREATED` (`0xDD`) несёт
    `u32 client_seq` + `ObjectRecord`, создание остаётся `pending` до
    этого события, затем привязывает серверный id и вызывает
    `on_created` (production `LiveNetworkBridge` выдаёт `client_seq`).
  - **Осталось:** client/server interop после S-01/S-08..S-10;
    `--strict-view`/per-mod mismatch diagnostics относятся к P2-06.
  - **Готово (частично):** protocol-тесты, async create/reject
    сценарии (`script_scripted_runtime`, `script_live_session`),
    golden bytes/hash v4; `script_|network_` ctest зелёные; interop
    ждёт серверный репозиторий.

- [x] **P2-02. `VANGERS-GAMECONFIG/4`.**
  - `multiplayer_mode_name`, `multiplayer_mode_version`, `slots`,
    `access`, `default_access`, `settings_schema`, `settings_values`,
    `mod_schema_hash`, `behavior_hash`.
  - Убрать reserved-поля `authority.*` и `mode_schema_hash`.
  - **Файлы:** `src/network_game_config.{h,cpp}`,
    `src/network_game_mode_runtime.*`.
  - **Сделано:** байтовый layout версии 4 в `08-multiplayer.md` 8.5;
    `slots`/`access`/`default_access` собираются из schema 2 mode, а
    legacy `authority_rules` больше не разворачиваются в reserved-поля.
    `settings_schema`/`settings_values` заменили `fields`; default из
    `mode:set_setting_default` копируется в `GameModeDefinition.fields`
    при `CompileModSchema` (через validation-behavior), поэтому
    schema 2 mode отдаёт реальные значения (например, `hold_ms = 30000`).
    `mod_schema_hash`/`behavior_hash` — aggregate по включённым модам
    (`ScriptHost::AggregateHashes` → `LiveScriptSession::AggregateModHashes`);
    join пересчитывает config из значений сервера со своими хешами и
    отклоняет mismatch с отдельным логом. Base game modes кодируются
    теми же `settings_*` из `ServerData`; `rng_seed` остаётся в
    `ServerData`, `rules_hash` вычисляется локально и не передаётся.
    Capability string и protocol-cutover остаются за `S-01`.
  - **Готово:** `network_game_config_test` проверяет `/4` round-trip,
    golden hashes, slots/access/settings, отказ от reserved-полей,
    mismatch `mod_schema_hash`/`behavior_hash` и отсутствие значения;
    `script_game_mode_test` проверяет legacy/schema 2 config и default
    `hold_ms`.

- [x] **P2-03. `VANGERS-MODS/2`.**
  - `name`, `version`, `package_hash`, `flags`, `requires`,
    `dependencies`; aggregate `manifest_hash`.
  - **Файлы:** `src/network_mod_manifest.{h,cpp}`,
    `src/script/script_host.cpp`, `src/script/live_session.cpp`,
    `src/network.cpp`.
  - **Сделано:** wire-формат поднят до version 2: entry содержит
    `package_hash` (канонический хеш всех файлов мода), `flags`,
    отсортированные `requires` и `dependencies` (`name/op/version`);
    `ComputeNetworkModHash` нормализует и сортирует entry/requires/
    dependencies и совпадает с `ModHashSet::manifest_hash`.
    `ScriptHost` хранит структурированные schema 2 dependencies,
    `AggregateHashes` нормализует их, `LiveScriptSession::NetworkMods`
    берёт только `Loaded`-пакеты (failed исключены) и их канонический
    `package_hash`; legacy-моды получают хеш файлов через
    `ComputeModPackageHash`.
  - **Готово:** `network_mod_manifest` (round-trip, независимость от
    порядка, чувствительность к requires/dependencies/package_hash,
    отклонение version 1), `script_module` (совпадение wire-хеша с
    агрегатным `manifest_hash`), `script_live_session`.

- [ ] **P2-04. Контракт для серверного репозитория (внешняя
  зависимость).**
  - `NetworkObject`, `object_rejected`, раздельные хеши,
    visibility/access; сервер не читает Lua и TOML.
  - **Внешняя зависимость:** sibling server repo. В этом репозитории
    меняется только клиент и протокол; PR для сервера не входит в этот
    чеклист. Серверные задачи — S-01..S-12 ниже.
  - Детали артефактов и проверок —
    [08-multiplayer.md, 8.2–8.13](08-multiplayer.md#82-артефакты).
  - **Готово:** interop acceptance с сервером.

- [~] **P2-05. Runtime cutover.**
  - `ctx.net.objects` на новом проводе; `vangers.net.*` — алиасы;
    save/replay version bump.
  - **Файлы:** `src/script/live_session.cpp`,
    `src/script/headless_world.cpp`, `src/script/headless_save.cpp`,
    `src/script/live_save.cpp`.
  - **Сделано:** `ctx.net.objects` и legacy Lua-алиасы `vangers.net.*`
    работают через `VANGERS-OBJECTS/4` (Lua-поля legacy-алиаса `state`
    сохранены для совместимости); schema 2 object types входят в
    локальный registry; save/replay metadata и контейнеры подняты до v2
    с загрузкой v1 (P2-08).
  - **Осталось:** multiplayer acceptance с сервером; старые live-save
    сценарии дополнительно проверить после cutover.
  - **Готово:** `script_|network_` ctest зелёные; interop ждёт сервер.

- [ ] **P2-06. Хеши и mismatch UX.**
  - `manifest_hash` и `mod_schema_hash` на сервере; `behavior_hash` на
    клиентах; `view_hash` — warning, `--strict-view` — gate.
  - Понятные ошибки: какой мод, файл или объект не совпал.
  - **Файлы:** `src/script/mod_hash.*`, `src/network_*`,
    `src/script/live_session.cpp`.
  - **Готово:** mismatch-тесты; сообщения.

- [~] **P2-07. Host migration.**
  - `on_host_start`; durable state в объектах;
    `RESTORE_CONNECTION`; `HOST_CHANGED`.
  - **Файлы:** `src/network_game_mode_runtime.*`,
    `src/script/live_session.cpp`.
  - **Сделано:** `HOST_CHANGED` обновляет `network_game_is_host`;
    schema 2 mode в `TickLiveMode` отслеживает `live_mode_host_` и
    вызывает `HostStartMode`/`on_host_start` как на старте, так и при
    смене хоста в середине матча; `script_live_session` проверяет
    переход host=false → host=true.
  - **Осталось:** durable state в объектах, `RESTORE_CONNECTION` и
    integration-тест с сервером (S-задачи).
  - **Готово:** клиентский hook и transition-тест; полный integration
    ждёт сервер.

- [x] **P2-08. Save и replay.**
  - Версия save/replay metadata (не путать с `vangers.api.version`),
    миграция с v1; replay metadata.
  - **Файлы:** `src/script/headless_save.*`,
    `src/script/live_save.*`, `src/script/script_engine.*`,
    `tests/script_replay*`.
  - **Сделано:** `ReplayMetadata` получил независимый
    `format_version` и `engine_version`; `VRM1` пишется версией 2,
    версия 1 (28 байт, без engine-строки) загружается с
    `format_version = 1`. Контейнер `VHLS` поднят до версии 2;
    загрузчик принимает v1 и v2, неизвестная версия отклоняется.
  - **Готово:** `script_headless_save` проверяет v2-байты, v1
    replay-metadata, v1/v2 bundle и отказ для v3; старые round-trip
    тесты replay проходят.

- [ ] **P2-09. P2 acceptance.**
  - Два клиента с одинаковым пакетом; behavior mismatch; schema
    mismatch; rejection; host migration; unload.
  - **Готово:** `ctest`; server interop.

### P2-S. Серверный репозиторий (внешняя зависимость)

Задачи для sibling server repo (`vangers-srv`). Они не входят в PR
этого репозитория, но P2 не закрыт, пока S-01..S-12 и interop
acceptance не выполнены. Пути модулей — ориентиры: структура server
repo может отличаться.

- [ ] **S-01. Зафиксировать protocol/capability set.**
  - Принимать `VANGERS-MODS/2`, `VANGERS-OBJECTS/4`,
    `VANGERS-GAMECONFIG/4`; проверять capability string и отклонять
    join при отсутствии нужной.
  - Согласовать `kProtocolVersion` с клиентом; старые
    `VANGERS-MODS/1`, `VANGERS-GAMECONFIG/3`, `VANGERS-ENTITIES/3`
    допустимы только на время rollout и удаляются в S-11.
  - **Готово:** handshake-тесты; target-клиент входит, старый — нет.

- [ ] **S-02. `VANGERS-MODS/2`: manifest и `manifest_hash`.**
  - Парсер entries: `name`, `version`, `package_hash`, `flags`,
    `requires`, `dependencies`.
  - Per-game freeze, aggregate `manifest_hash`, сравнение с клиентом,
    исключение failed-модов; ошибки malformed/mismatch.
  - **Модули:** `mod_manifest`, game attach/handshake.
  - **Готово:** Rust-тесты manifest; mismatch отклоняет join.

- [ ] **S-03. `VANGERS-OBJECTS/4`: registry.**
  - Object record: `name`, `version`, `visible_to`, `team`,
    `properties`, `content_hash`; aggregate `mod_schema_hash`.
  - Sealed registry на игру, детерминированные symbol ids, проверка
    `type_version`.
  - **Модули:** `mod_entity`, registry/handshake.
  - **Готово:** registry hash стабилен; неизвестный объект отклонён.

- [ ] **S-04. Object store и wire path.**
  - `NetworkObject`: `object_id`, `object_type`, `type_version`,
    `station_id`, `world_id`, `x/y/radius`, `revision`, `visible_to`,
    `team`, `properties`.
  - Create/update/delete/snapshot; generation; idempotency
    `(owner, client_seq)`; `OBJECT_REJECTED`.
  - **Модули:** `mod_entity`, `server/callback/entity_*`.
  - **Готово:** round-trip, retry и stale revision.

- [ ] **S-05. Access enforcement.**
  - `owner` / `host` / `everyone` для create/update/delete;
    `default_access` для слотов без правила.
  - Проверять текущий и новый слот при update; `same_world` при
    update; delete мир не проверяет; host-only нельзя обойти сменой
    слота.
  - **Готово:** матрица тестов по каждому значению и операции.

- [ ] **S-06. Visibility filtering.**
  - `same_world`, `owner`, `team`, `everyone`; фильтрация broadcast и
    snapshot; `team` без явного значения — команда owner.
  - **Готово:** два клиента не видят чужих записей; snapshot не
    протекает.

- [ ] **S-07. Property validation.**
  - `int`/`bool`/`text`; `min`/`max`/`max_text`; `required`;
    `opaque`; лимиты полей и записей.
  - **Готово:** `property_violation`, `unknown_object_type`,
    `limit_exceeded`; `type_version` проверяется.

- [ ] **S-08. `VANGERS-GAMECONFIG/4`.**
  - `multiplayer_mode_name`, `multiplayer_mode_version`, `slots`,
    `access`, `default_access`, `settings_schema`, `settings_values`,
    `mod_schema_hash`, `behavior_hash`.
  - Убрать reserved-поля `authority.*` и `mode_schema_hash`; сервер
    интерпретирует только `slots`/`access`/`default_access`.
  - **Модули:** `game_config`, `set_game_data`.
  - **Готово:** join rebuild и hash match.

- [ ] **S-09. Hash policy и mismatch UX.**
  - `manifest_hash` и `mod_schema_hash` — gate на сервере;
    `behavior_hash` сравнивают клиенты; `view_hash` — warning,
    `--strict-view` — gate.
  - Ошибки называют мод, объект или поле, а не только «mismatch».
  - **Готово:** тесты mismatch и понятные сообщения.

- [ ] **S-10. Host migration и restore.**
  - Host — клиент, настроивший игру; 60 секунд на restore;
    `RESTORE_CONNECTION`; `HOST_CHANGED`; snapshot новому хосту.
  - Durable state — в replicated objects, не в Lua locals.
  - **Готово:** two-client тест миграции и reconnect.

- [ ] **S-11. Удалить legacy-протокол.**
  - `VANGERS-MODS/1`, `VANGERS-GAMECONFIG/3`, `VANGERS-ENTITIES/3`,
    `ENTITY_*`, `entity`/`state`/`role` в публичных именах; старые
    парсеры и тесты.
  - Сервер не читает Lua и TOML ни в одной фазе.
  - **Готово:** grep по legacy пуст; target-тесты зелёные.

- [ ] **S-12. Server acceptance.**
  - Rust-тесты `mod_manifest`, `game_config`, `mod_entity`,
    `snake_acceptance`; добавить object type/access/visibility/hash/host
    migration.
  - Два клиента, одинаковый пакет, join/reject/reconnect.
  - **Готово:** CI server repo; interop с P2-09.

## 12.7. P3 — удаление старого

- [ ] **P3-01. Удалить алиасы API.**
  - `vangers.api_version`, `vangers.version`, `vangers.require`;
    `vangers.game`, `vangers.sim`; `vangers.player`;
    `vangers.data.*`; `net.create/update/delete`; `mode.message`;
    `vangers.mode`; `mod.types`, `mod.modes`;
    `vangers.mode.register`.
  - **Файлы:** `src/script/script_engine.cpp`,
    `src/script/live_session.cpp`, `src/script/game_data.cpp`.
  - **Готово:** grep по старым именам пуст, кроме migration-документации.

- [ ] **P3-02. Удалить legacy TOML.**
  - `content/types.toml`, `content/modes.toml`, schema 1 parser,
    legacy-поля `TypeRegistry`.
  - **Файлы:** `src/script/game_data.cpp`,
    `src/script/script_host.cpp`, `src/script/type_registry.*`,
    `src/script/game_mode.*`.
  - **Готово:** loader не содержит TOML-схему; старые тесты удалены.

- [ ] **P3-03. Переименовать C++ термины.**
  - `entity` → `object` (экземпляр), `type` → `object_type` (схема),
    `Object` (schema handle) → `ObjectType`, `state` → `properties`,
    `permission` → `access`, `config` → `settings`, `role` → `slot`,
    `presentation` → `view`, `scripted` → `lua` (где это публичное имя).
  - **Файлы:** `src/network_entity*` → `src/network_object*`,
    `src/script/*`.
  - **Готово:** в public headers нет старых терминов; base type names
    не тронуты.

- [ ] **P3-04. Запретить запись в `vangers.*`.**
  - Read-only metatable; sandbox; ошибка `ctx_read_only`.
  - **Файлы:** `src/script/script_engine.cpp`,
    `src/script/mod_context.cpp`.
  - **Готово:** тест на запись в `vangers`, `ctx`, `vangers.mods`.

- [ ] **P3-05. Удалить старые тесты и fixtures.**
  - `tests/script_fixtures/**` schema 1; тесты `vangers.mode`; старые
    имена.
  - **Готово:** `ctest` зелёный; мёртвых fixtures нет.

- [ ] **P3-06. Release gate.**
  - Не раньше двух релизов после P1; changelog; migration guide;
    предупреждение за релиз до удаления.
  - **Готово:** release checklist.

## 12.8. Сквозные задачи

- [ ] **C-01. Save/replay compatibility на каждом этапе.**
  - После P0, P1 и P2 проверить, что старый save/replay читается или
    имеет явную миграцию.
  - **Файлы:** `src/script/headless_save.*`, `src/script/live_save.*`.

- [ ] **C-02. Docs и changelog.**
  - `docs/spec/mod-api/*` — target; `docs/scripting/spec/*` — as-built;
    changelog на каждый этап.
  - **Готово:** ссылки резолвятся; нет противоречий между target и
    as-built.

- [ ] **C-03. CI.**
  - `vangers mod validate`, `vangers mod schema` diff, `vangers mod hash`,
    `ctest`.
  - **Готово:** CI ловит изменение схемы и hash.

- [ ] **C-04. Security и limits.**
  - Sandbox, пути, лимиты пакета, VM budget, `limit_exceeded`.
  - **Готово:** тесты на лимиты и бюджет из appendix B.

- [ ] **C-05. Diagnostics.**
  - `ctx.diagnostics.report()`, deprecation warning один раз на имя,
    `path:line` в ошибках.
  - **Готово:** тесты на warning и report.

- [ ] **C-06. Performance.**
  - Бюджет `mod:init` / `mod:start` / callbacks; отсутствие регрессии
    на загрузке.
  - **Готово:** perf gate в CI.

## 12.9. Что не входит

- Серверная реализация: отдельный репозиторий. Это не значит, что сервер
  не меняется: P2-S (S-01..S-12) — внешние задачи, но код и PR — в
  server repo.
- Байт-в-байт wire format: спецификация его не фиксирует.
- UI-панели и вёрстка.
- Полные payload'ы `world.command.*`: здесь только имена и gating.
- Криптографические подписи модов.

## 12.10. Первые три PR

1. **P0-02 + P0-03** — манифест schema 2 и один `ModPackage`.
2. **P0-05 + P0-06 + P0-07** — модель схемы, Lua API и песочница.
3. **P0-08 + P0-09 + P0-19** — валидация, компилятор и dump.

После третьего PR уже можно прогнать `vangers mod schema` на примерах
и увидеть, где спецификация расходится с кодом.
