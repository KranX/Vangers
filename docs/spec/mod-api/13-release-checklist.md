# 13. Release checklist

Чек-лист выпуска после P3. P3-удаления (алиасы, schema 1 TOML, старые
имена и CLI-алиас `contract`) нельзя включать в релиз, пока не выполнены
предусловия ниже.

## 13.1. Предусловия удаления (P3 gate)

- [ ] P0, P1 и P2 закрыты по
  [12-refactoring-checklist.md](12-refactoring-checklist.md); серверные
  S-01..S-12 закрыты в `vangers-srv`.
- [ ] P1-алиасы (`vangers.world`, `vangers.content`,
  `vangers.net.objects`, `vangers.multiplayer_mode`, `vangers.api`)
  вышли минимум в двух релизах после P1.
- [ ] В релизе перед P3 включены `deprecated`-предупреждения (один раз на
  имя) для каждого удаляемого алиаса/поля; предупреждения перечислены в
  release notes.
- [ ] `13-release-checklist.md` этого релиза подписан владельцем mod API
  и владельцем сервера.

## 13.2. Сборка и тесты

- [ ] Windows: `cmake --build build-msvc` и `ctest --test-dir build-msvc`
  зелёные.
- [ ] Linux/macOS CI зелёный (или зафиксировано исключение по ADR 0003).
- [ ] `vangers-srv`: `cargo fmt --all -- --check` и
  `cargo test --workspace` зелёные.
- [ ] `script_perf_gate` и `ui_harness` зелёные на чистой машине.

## 13.3. Mod tooling и примеры

- [ ] `vangers mod validate` проходит для `scripts/mods/turret`,
  `scripts/mods/example` и `docs/spec/mod-api/examples/*`.
- [ ] `vangers mod schema` стабилен (два запуска совпадают; diff схема
  ревьюится в PR).
- [ ] `vangers mod hash` совпадает с ожидаемыми package/manifest/
  mod_schema/behavior/view хешами.
- [ ] `vangers mod contract` отсутствует и возвращает usage-ошибку.
- [ ] Встроенные schema 2 моды загружаются без
  `manifest_legacy_mod_schema_file` и `manifest_legacy_mod_schema_section`.

## 13.4. Совместимость и миграция

- [ ] Golden/backward fixtures save/replay читаются: `VHLS` v1/v2,
  `VRM1` v1/v2, `VLS1` v1/v2, replay metadata v1, `VANGERS_HEADLESS`
  1..4.
- [ ] `VANGERS-MODS/2`, `VANGERS-OBJECTS/4`,
  `VANGERS-GAMECONFIG/4` interop с `vangers-srv` (golden bytes/hash и
  `snake_acceptance`) зелёный.
- [ ] [10-migration.md](10-migration.md) и
  [migration guide](../../scripting/spec/migration.md) содержат таблицы
  соответствия старых и новых имён, timeline удаления и чек-лист
  миграции мода.
- [ ] `docs/CHANGELOG.md` содержит запись для P3 со списком удалённых
  алиасов и форматов.
- [ ] Пользователям явно сообщено: schema 1 и старые Lua-имена удалены
  после двух релизов P1; откат — предыдущий тег, а не частичное
  восстановление алиасов.

## 13.5. Проверка P3-удалений

- [ ] В public headers и Lua API нет `NetworkEntity*`,
  `NetworkGameConfig*`, `EntityStateField*`, `GameModeAuthority*`,
  `ScriptedObject*`, `EntityHandle`, `GameModePresentation*`.
- [ ] Legacy-имена отсутствуют в коде и тестах, кроме migration docs и
  negative-тестов отсутствия.
- [ ] `vangers`, `vangers.mods`, `ctx` read-only; запись даёт
  `ctx_read_only`.
- [ ] `content/types.toml` и `content/modes.toml` отклоняются с
  `manifest_legacy_mod_schema_file`; `[[objects]]` и `[[game_modes]]` —
  с `manifest_legacy_mod_schema_section`.
- [ ] `mod.toml` содержит только `schema`, `name`, `version`, `api`,
  `requires`, `dependencies`.
- [ ] В `vangers` global API остались только новые пространства
  (`vangers.api`, `vangers.content`, `vangers.world`, `vangers.net.objects`,
  `vangers.multiplayer_mode`, `vangers.mods`).

## 13.6. Выпуск

- [ ] Версия и дата зафиксированы в `docs/CHANGELOG.md`.
- [ ] Тег создан после прохождения всех пунктов выше; PR/notes содержат
  ссылку на этот чек-лист и на закрытые P3/C задачи.
- [ ] После публикации проверены smoke-загрузка сохранения v1/v2,
  подключение к `vangers-srv` и загрузка примерного мода.
