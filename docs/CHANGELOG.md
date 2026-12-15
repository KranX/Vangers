# Changelog

Формат: этапы рефакторинга mod API по
[12-refactoring-checklist.md](spec/mod-api/12-refactoring-checklist.md)
и ревизии 6 [спецификации mod API](spec/mod-api/README.md).

## Unreleased — P3 cleanup

### Restored test mods (R-01, R-02)

- Schema 2 тестовые режимы разнесены на отдельные моды (R-02; изначально
  восстановлены вместе в `scripts/mods/example`):
  `scripts/mods/control_point` (`control_point:control_point`, hot zone),
  `scripts/mods/snake` (`snake:snake`, 9 checkpoint'ов, progress, spawn
  ring, compass), `scripts/mods/timed_race` (`timed_race:timed_race`,
  4 checkpoint'а + общий timer) и `scripts/mods/snake_campaign`
  (`snake_campaign:snake_campaign`, 3 checkpoint'а).
- У каждого мода свои типы объектов в его namespace:
  `control_point:{marker,score,result}`, `snake:{checkpoint,progress}`,
  `timed_race:{checkpoint,progress,timer}`,
  `snake_campaign:{checkpoint,progress}`; golden-файлы теперь по одному
  набору на мод в `tests/mod_golden/*`.
- `scripts/mods/turret` снова полноценная стреляющая турель: `Y`
  разворачивает объект, владелец стреляет 8 fireball'ами, клиенты применяют
  10% chip damage своему игроку; `vangers.mods.turret.deploy` сохранён.
- Live schema 2 `ctx` получил `events`, `world` (при `world.*`),
  доставку `show_message` в mode sink/HUD, обновление `ctx.settings` из
  game config; replicated object callbacks (`on_create/on_tick/on_destroy`),
  `Object:set_position`, `view` в create и фильтры/aliases в `find`.
- `IsLuaMode` теперь распознаёт `kind = "lua"`, поэтому schema 2 режимы
  идут через Lua mode runtime, а не legacy C++ driver.
- Schema 2 live replicated objects переведены на 64-битные ID
  (`BehaviorContext::id`, `NetObject`, `ctx.net.objects.get/find/delete`,
  `object:id()`); `SyncFromSink` больше не отбрасывает серверные
  `EntityId > 0xffffffff` (R-03), поэтому змейка снова видит чекпоинты и
  progress-объект.
- Lua-режимы снова показывают прогресс чекпоинтов в HUD/статистике,
  проигрывают штатный звук/свет/deform при взятии чекпоинта и применяют
  spawn ring при входе в мир/выходе из эскейва (R-04).
- `control_point` ставит маркер и result на 200 точек выше нижней границы
  карты (`y = map_size.y - 200`) и публикует компас по детерминированной
  позиции зоны сразу на первом тике, не дожидаясь репликации маркера у
  присоединившегося игрока (R-04).

### Removed

- Lua-алиасы v1: `vangers.api_version`, `vangers.version`, `vangers.require`,
  `vangers.game`, `vangers.sim`, `vangers.player`, `vangers.data.*`,
  `net.create/update/delete`, `mode.message`, `vangers.mode`,
  `vangers.mode.register`, `mod.types`, `mod.modes`.
- Schema 1: `mod.toml` legacy-поля (`entry`, `content`, `capabilities`,
  `trusted`, `depends`, `enabled`), `content/types.toml`,
  `content/modes.toml`, TOML-секции `[[objects]]` / `[[game_modes]]`.
- Deprecated CLI-алиас `vangers mod contract`.
- C++ transitional-имена: `NetworkEntity*`, `NetworkGameConfig*`,
  `EntityStateField*`, `GameModeAuthority*`, `ScriptedObject*`,
  `EntityHandle`, `GameModePresentation*`.

### Changed

- Публичные C++ и Lua-имена переведены на словарь ревизии 6:
  `object`, `object_type`, `properties`, `access`, `settings`, `slot`,
  `view`, `lua`.
- `mod.toml` принимается только в schema 2; загрузка контента идёт по
  соглашению `content/**/*.toml` из schema 2 манифеста.
- `vangers`, `vangers.mods` и `ctx` защищены от записи (`ctx_read_only`).
- `vangers.content.types` и `vangers.net` используют `properties`,
  `slot` и `object_type`; legacy Lua-команды спавна — `spawn_lua` /
  `despawn_lua`.

### Diagnostics (C-05)

- Добавлен `ModDiagnostics` для validation и live: `ctx.diagnostics`
  (`counter`, `metric`, `report`, `snapshot`, `reset`) с полями
  `events_dropped` и `callbacks_disabled`; имена ограничены
  `[a-z][a-z0-9_.]*` до 64 байт.
- `ctx.log` обрезает строку до 1024 байт и печатает её с префиксом
  `[mod:<name>]`; validation проверяет аргументы и `__tostring` без вывода.
- Semantic-ошибки `mod:start` получают `path:line`.
- `ScriptEngine::SetLogCallback` позволяет проверить, что deprecation
  warning логируется один раз на имя.

### Security and limits (C-04)

- Лимиты пакета B.1 (128 модов, 1024 файла, 16 MiB файл, 64 MiB мод,
  240-байтный путь, ASCII, запрет symlink/junction/reparse) проверяются в
  `ScriptHost`, CLI, `ComputeModPackageHash` и `GameData`.
- Schema/behavior sandboxes используют отдельный allocator (64 MiB) и
  VM budget 2M с ошибкой `script_budget`.
- Добавлены phase budgets B.4 для `mod:start`, object callbacks,
  mode `on_tick`/lifecycle и `mod:init`/`mod:start`.
- Runtime-лимиты B.3: per-mod timers (128), subscriptions (256), RNG streams
  (64), save keys (1024), active objects (1024), find (1024), team `0..31`,
  очереди 32; ошибки `limit_exceeded`/`queue_full`/`script_budget`.

### Compatibility, CI and performance

- C-01: golden/backward fixtures `tests/script_fixtures/compat/` для
  `VHLS`, `VRM1`, `VLS1` и `VANGERS_HEADLESS` 1..4.
- C-03: golden `tests/mod_golden/*`, CMake-гейт `mod_api_ci` и шаги
  `Mod API gates` в Linux/MSVC workflows.
- C-06: `mod_perf_gate` с p99-порогами init/start/load/callback.
- Исправлена передача `mode:set_title()` в скомпилированный режим (UI-строка
  Select Game).

### Documentation (C-02)

- `docs/scripting/spec/*`, as-built guides и bilingual manual синхронизированы
  с ревизией 6: schema 2 `mod.toml`, `mod:init`/`mod:start`, `ctx`,
  `vangers.api.version == 2`, `vangers.content.*`, `vangers.world`,
  `spawn_lua`/`despawn_lua`, `ObjectHandle`, `LuaObjectRuntime`,
  `NetworkObject*`, `Lua`-режимы и `slot`/`access`/`settings`/`view`.
- `docs/spec/mod-api/*` обновлён под фактическое удаление P3-алиасов,
  schema 1 и CLI `contract`; все относительные ссылки и якоря проверены.

## P2 — protocol and server

- `VANGERS-MODS/2`, `VANGERS-OBJECTS/4`, `VANGERS-GAMECONFIG/4`.
- `NetworkObject*` с `properties`, `visible_to`, `team`, `content_hash`,
  `OBJECT_REJECTED`, `OBJECT_CREATED` с `client_seq`.
- `NetworkGameConfig/GameSettings` версии 4: слоты, access, settings
  schema/values, `mod_schema_hash`, `behavior_hash`.
- Save/replay контейнеры `VHLS`/`VRM1` версии 2 с загрузкой v1.
- Серверные задачи S-01..S-12 в репозитории `vangers-srv`.

## P1 — namespaces and aliases

- `vangers.world`, `vangers.content`, `vangers.net.objects`,
  `vangers.net.actions`, `vangers.input`, `vangers.multiplayer_mode`,
  `vangers.world.command.*`.
- `vangers.api` и `vangers.mods.<name>`; встроенные моды и примеры
  переведены на schema 2.
- Старые Lua-имена оставлены алиасами и логировали `deprecated` один раз
  на имя; удалены в P3 после двух релизов.

## P0 — schema 2 foundation

- Строгий `ModManifest` schema 2: `schema`, `name`, `version`, `api`,
  `requires`, `dependencies`.
- `mod_schema` как данные в `mod:init`; `mod:start(ctx)` — поведение.
- Песочница `mod`/`mod_schema`, компилятор схемы, CLI
  `vangers mod validate/schema/hash/list`, хеши и dump.
- `ctx`, time/timer/RNG/save/events, `ctx.net.objects` и
  `ObjectCreation`.

## Release policy

Удаление алиасов и старых форматов (P3) разрешено только после двух
релизов, в которых P1-алиасы и P2-протокол уже были доступны, и после
релиза с предупреждениями `deprecated`. Проверка перед тегом —
[13-release-checklist.md](spec/mod-api/13-release-checklist.md).
