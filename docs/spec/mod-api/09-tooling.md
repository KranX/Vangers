# 9. Инструменты, диагностика и тесты

## 9.1. CLI

```text
vangers mod validate <path> [--no-behavior] [--format text|json]
vangers mod schema <path> [--format toml|json]
vangers mod hash <path>
vangers mod list [--json]
```

`<path>` — каталог мода с `mod.toml`. Для `list` — корень `mods/`.
`vangers mod contract` — deprecated-алиас для `vangers mod schema`.

| Команда | Что делает | Код возврата |
| --- | --- | --- |
| `validate` | манифест + `mod_schema` + регистрация поведения | `0` успех, `1` ошибка, `2` usage |
| `schema` | печатает dump `mod_schema` | `0` успех, `1` ошибка |
| `hash` | печатает хеши | `0` успех, `1` ошибка |
| `list` | список модов и статусов | `0` успех |

Ошибки печатаются в stderr. Успешный `validate` печатает одну строку:

```text
turret 1.0.0: ok (3 object types, 1 multiplayer_mode)
```

## 9.2. `vangers mod validate`

Порядок:

1. читает `mod.toml` строгим парсером;
2. проверяет `requires` и `dependencies`;
3. загружает `main.lua` в mod sandbox;
4. вызывает `mod:init(mod_schema)` в песочнице схемы;
5. валидирует и компилирует `mod_schema`;
6. если не `--no-behavior`, вызывает `mod:start` с **validation ctx**;
7. проверяет, что все объявленные режимы зарегистрированы;
8. проверяет defaults, драйверы и слоты;
9. печатает diagnostics.

Validation ctx:

- содержит core-пространства-заглушки;
- host-пространства возвращают безопасные заглушки: `status()` —
  `connected = false`, `find()` — пустой массив, `local_player()` —
  `nil`;
- мутации (`create`, `delete`, команды) возвращают
  `nil, not_available`;
- регистрация объектов и режимов записывается;
- таймеры не тикают;
- ошибка автора всё равно видна.

`--no-behavior` полезен для CI, который проверяет только `mod_schema`.

Пример ошибки:

```text
mods/turret/main.lua:12: mod_schema_bad_range:
  property 'angle': min (4095) > max (0)
```

## 9.3. `vangers mod schema`

Печатает стабильный TOML в stdout:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = []

[[object_types]]
name = "turret:turret"
version = 1
visible_to = "everyone"

[[object_types.properties]]
name = "angle"
type = "int"
min = 0
max = 4095
required = true
```

Правила:

- порядок детерминирован (раздел 3.9);
- `--format json` печатает эквивалентный JSON;
- dump не содержит `view`, callbacks, `title`, `default`, `driver`,
  `rules`;
- dump — артефакт, а не источник;
- dump можно сохранить в репозиторий и диффить в CI.

Пример CI:

```sh
vangers mod schema mods/turret > /tmp/turret.mod_schema.toml
diff -u docs/mod_schemas/turret.toml /tmp/turret.mod_schema.toml
```

## 9.4. `vangers mod hash`

```text
name        turret
version     1.0.0
package     8f3c1a0d9b7e4c21
manifest    3a91f0c2d4e5b678
mod_schema    77c1e2a4b9d0f135
behavior    1f0e2d3c4b5a6978
view        9a8b7c6d5e4f3021
```

Правила:

- все хеши — 16 lowercase hex;
- `manifest` / `mod_schema` / `behavior` — aggregate по включённым модам;
- для одного мода aggregate совпадает с единственным entry;
- `package` — per-mod;
- `view` — диагностика.

## 9.5. Диагностика

### Лог

```text
[mod:turret] turret created: 42
[mod:example] control point rejected: not_authorized: create is host-only
```

Правила:

- префикс `[mod:<name>]`;
- максимум 1024 байта на строку;
- `ctx.log` не бросает ошибок;
- лог не входит в save/replay/hashes.

### Ошибка

```lua
{
	code = "property_out_of_range",
	message = "angle must be in 0..4095",
	property = "angle",
	object_id = 42,
}
```

| Поле | Обязательно | Значение |
| --- | --- | --- |
| `code` | да | стабильный snake_case |
| `message` | да | человекочитаемое объяснение |
| `property` | нет | имя свойства |
| `object_id` | нет | id объекта |
| `creation_id` | нет | id создания |
| `path` | нет | путь к файлу |

`code` — `mod_schema` для кода; `message` — для человека. Код не должен
меняться между версиями без причины.

### ModSchema diagnostics

`validate` печатает:

```text
<path>:<line>: <code>: <message>
```

Если строки нет (ошибка манифеста), печатается путь без line.

### Runtime diagnostics

`ctx.diagnostics.report()`:

```lua
{
	counters = { shots = 12, hits = 3 },
	metrics = { hold_ms = 24000 },
	events_dropped = 0,
	callbacks_disabled = 0,
}
```

## 9.6. Тесты

### Unit

- парсер манифеста: неизвестный ключ, тип, имя, версия;
- граф зависимостей: missing, cycle, version conflict;
- mod_schema validation: duplicate object type, missing visible_to, bad range,
  reserved property, unknown slot;
- нормализация: порядок вызовов не меняет `mod_schema_hash`;
- dump: TOML парсится обратно и совпадает с compiled mod_schema;
- sandbox: `io`, `os`, `require`, `vangers`, `math.random` недоступны;
- `ctx` gating: `requires_missing` для `net` без capability;
- hash: стабильность на одном пакете, чувствительность к файлу;
- limits: свойства, settings, слоты, text.

### Integration

- single-player: мод загружается, объект создаётся, view рисуется;
- multiplayer: два клиента с одинаковым пакетом входят;
- mismatch: изменённый `main.lua` отклоняет join по behavior hash;
- mod_schema mismatch: изменённая schema отклоняет join;
- host migration: `on_host_start` восстанавливает объекты;
- rejection: `not_authorized` приходит в `on_rejected`;
- stale revision: update отклоняется, revision обновляется;
- unload: `on_stop` вызывается, подписки отменены.

### Determinism

- два запуска `vangers mod schema` дают одинаковый dump;
- два запуска `vangers mod hash` дают одинаковые хеши;
- `math.random` в `mod_schema` не компилируется;
- порядок `mod_schema:add_object_type` не влияет на hash.

### Acceptance

Ссылка на критерии плана:
[11. Критерии приёмки](../../api-and-mods-consistency-plan.md#11-критерии-приёмки).

## 9.7. CI

Рекомендуемый набор:

```sh
vangers mod validate mods/turret
vangers mod schema mods/turret > /tmp/turret.toml
diff -u docs/mod_schemas/turret.toml /tmp/turret.toml
vangers mod hash mods/turret
```

Правила:

- dump хранится в репозитории для модов, которые проходят ревью;
- diff dump'а — сигнал, что `mod_schema` изменился;
- hash печатается в лог, но не сравнивается между машинами, если
  меняется `README.md`;
- `validate --no-behavior` быстрее и достаточно для mod_schema-only PR;
- `validate` с поведением обязателен для PR, меняющих callbacks.

## 9.8. Версионирование API

- `api = 2` — текущая версия host API;
- additive changes (новое поле, новая функция) не меняют `api`;
- удаление или несовместимое изменение поведения меняет `api`;
- `schema = 2` — текущий формат манифеста;
- `schema = 1` читается legacy-путём и не получает новые поля;
- `object_type.version` / `multiplayer_mode.version` — версии контента, не API;
- `version` мода — диагностика и зависимости.

Deprecated-алиасы живут не меньше двух релизов после появления
замены. Каждый алиас логирует `deprecated` один раз.

## 9.9. Безопасность

- sandbox: нет I/O, сети, `require`, `debug`, `load`;
- пути: относительные, без `..`, без symlink;
- файлы: лимиты размера и количества;
- instruction budget на `mod:init`, `mod:start` и callbacks;
- `ctx` gating по `requires`;
- серверная schema validation;
- `view` не интерпретируется сервером;
- `--strict-view` для серверов, которым важен косметический
  mismatch;
- ошибка в callback не роняет весь процесс.

Инструкции по бюджету и лимитам — в
[appendix-b-limits-errors.md](appendix-b-limits-errors.md).
