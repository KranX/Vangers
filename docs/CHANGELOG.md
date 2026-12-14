# Changelog

Формат: этапы рефакторинга mod API по
[12-refactoring-checklist.md](spec/mod-api/12-refactoring-checklist.md)
и ревизии 6 [спецификации mod API](spec/mod-api/README.md).

## Unreleased — P3 cleanup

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
