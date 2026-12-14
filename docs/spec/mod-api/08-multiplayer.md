# 8. Multiplayer: relay, authority и хеши

## 8.1. Модель

Сервер — **relay**, а не симуляция:

| Слой | Отвечает за |
| --- | --- |
| C++ клиент | транспорт, id, сериализация, schema validation, локальная authority-проверка, репликация, lifecycle, рендер |
| Lua мод | правила режима, поведение объектов, счёт, таймеры, локальные решения |
| Сервер | реестр игр, сравнение manifest и `mod_schema`, хранение и пересылка объектов, authority enforcement, visibility filtering, host migration, snapshots |
| Серверный Lua | ничего; сервер не загружает мод и не симулирует игру |

Сервер не решает, кто победил, не двигает турели и не наносит урон.
Он проверяет, что изменение разрешено политикой доступа, что свойства
соответствуют sealed schema, и пересылает запись тем, кому можно.

## 8.2. Артефакты

Сервер получает три бинарных артефакта. Ни TOML, ни Lua на провод не
уходят.

| Артефакт | Содержимое |
| --- | --- |
| `VANGERS-MODS/2` | entries: `name`, `version`, `package_hash`, `flags`, `requires`, `dependencies`; aggregate `manifest_hash` |
| `VANGERS-OBJECTS/4` | object types: `name`, `version`, `visible_to`, `team`, `properties`; `mod_schema_hash` |
| `VANGERS-GAMECONFIG/4` | `multiplayer_mode_name`, `multiplayer_mode_version`, `slots`, `access`, `settings_schema`, `settings_values`, `mod_schema_hash`, `behavior_hash` |

Версии — целевые. Текущие `/1`, `/3`, `/3` заменяются в P2.

## 8.3. `VANGERS-MODS/2`

Один entry на включённый мод:

```text
ModEntry
├─ name             string
├─ version          string
├─ package_hash     u64
├─ flags            u8
├─ requires         [string], sorted
└─ dependencies     [Dependency], sorted by name
```

`flags` — серверная/пользовательская политика (`trusted`), не поле
манифеста. Клиент не может повысить себе trusted.

`manifest_hash` — aggregate по всем entries, отсортированным по
`name`. Меняет любой файл любого мода, версия, requires или
dependencies.

## 8.4. `VANGERS-OBJECTS/4`

Один object type record на тип объекта:

```text
ObjectTypeRecord
├─ name             canonical object type name
├─ version          u16
├─ visible_to       same_world | owner | team | everyone
├─ team             u8 | nil
├─ properties       [Property], sorted by name
└─ content_hash     u64
```

`Property`:

```text
Property
├─ name             string
├─ type             int | bool | text
├─ min              i64 | nil
├─ max              i64 | nil
├─ max_text         u16 | nil
├─ required         bool
└─ opaque           bool
```

Registry сортируется по `name`; symbol ids детерминированы на всех
клиентах. Изменение схемы без смены версии типа объекта всё равно меняет
`mod_schema_hash` и отклоняется.

`content_hash` типа объекта — FNV-1a по нормализованному `ObjectTypeRecord` без
самого поля `content_hash`. Он нужен для диагностики и для сравнения
объекта отдельно от aggregate `mod_schema_hash`.

Байтовый layout реестра (little-endian; `string` — `u16` длина + UTF-8):

```text
u16    type_count
  string name
  u16    version
  u8     visible_to              1 same_world, 2 owner, 3 team, 4 everyone
  u8     has_team
  u8     team                    only when has_team = 1
  u16    property_count
    string name
    u8     type                  1 int, 2 bool, 3 text
    u8     has_min; i64 min      int only
    u8     has_max; i64 max      int only
    u8     has_max_text; u16 max_text   text only
    u8     required
    u8     opaque
  u64    content_hash
```

Свойства (`properties`) в `ObjectTypeRecord` сортируются по `name` при
нормализации. Для `int` присутствуют `min`/`max`, для `text` — `max_text`,
для `bool` все три поля `nil`. Symbol id — индекс в отсортированном по `name`
реестре.

Object wire (`create`, `update`, `record` и `snapshot`) использует
`properties` вместо `state` и top-level `visible_to`/`team`:

```text
... existing position/header fields ...
u8     visible_to
u8     has_team
u8     team                    only when has_team = 1
u16    property_count
  string name; u8 type; i64 int_value; string text_value
```

`visible_to` и `team` проверяются сервером и не входят в `properties`.
`ENTITY_CREATED` (`0xDD`) в `/4` несёт `u32 client_seq` перед `ObjectRecord`;
клиент оставляет `ObjectCreation` в `pending` до этого события и привязывает
серверный object id. `OBJECT_REJECTED` (event `0xE7`) сообщает об отказе
create/update/delete:

```text
u8     operation               1 create, 2 update, 3 delete
u32    client_seq              create client sequence
u64    object_id               update/delete object id
string code                    e.g. not_authorized, stale_revision
string message
```

## 8.5. `VANGERS-GAMECONFIG/4`

```text
GameConfig
├─ multiplayer_mode_name        canonical multiplayer mode name
├─ multiplayer_mode_version     u16
├─ slots            [{ slot, object_name }], sorted by slot
├─ access           [{ slot, create, update, delete }], sorted by slot
├─ default_access
├─ settings_schema  [{ name, type, min, max, max_text }], sorted by name
├─ settings_values  [{ name, value }], sorted by name
├─ mod_schema_hash  u64
└─ behavior_hash    u64
```

Сервер интерпретирует `slots`, `access` и `default_access`,
потому что он проверяет authority. `settings_schema` и `settings_values`
он хранит, но не использует для gameplay.

Байтовый layout (little-endian; `string` — `u16` длина + UTF-8 bytes):

```text
u16    format = 4
string multiplayer_mode_name
u16    multiplayer_mode_version
u16    slot_count
  string slot                    schema slot name, not a symbol id
  string object_name             canonical object type name
u16    access_count
  string slot
  u8     create                  1 owner, 2 host, 3 everyone
  u8     update
  u8     delete
u8     default_access
u16    settings_schema_count
  string name
  u8     type                    1 int, 2 bool, 3 text
  i64    min
  i64    max
  u16    max_text
u16    settings_values_count
  string name
  u8     type
  i64    int_value               0 for text
  string text_value              empty for int/bool
u64    mod_schema_hash
u64    behavior_hash
```

Правила:

- `slots` и `access` сортируются по `slot`, `settings_schema` и
  `settings_values` — по `name`;
- `access` может ссылаться только на объявленный `slot`; неизвестный слот
  отклоняет payload;
- каждая запись `settings_schema` имеет ровно одно значение в
  `settings_values`; тип и диапазон проверяются по schema;
- для int-настроек legacy-контента `min = max = 0` означает «диапазон не
  объявлен»; schema 2 всегда объявляет реальный диапазон;
- `mod_schema_hash` и `behavior_hash` — aggregate по включённым модам из
  8.6; join пересчитывает их локально и отклоняется при mismatch;
- `rules_hash` не входит в wire; обе стороны выводят его из
  нормализованного payload для логов и сравнения;
- для base game modes `slots`/`access` пусты, а `settings_*` содержат
  значения из `ServerData`; RNG seed остаётся в `ServerData`.

## 8.6. Хеши

Все хеши — FNV-1a 64-bit, lowercase hex, 16 символов.

### `package_hash`

Для одного мода:

1. собрать все regular files под корнем мода;
2. исключить `.git/`, `.svn/`, `.hg/`, `.DS_Store`, `Thumbs.db`,
   `desktop.ini`;
3. отсортировать по relative path (UTF-8, byte order);
4. для каждого файла обновить хеш: path, `0x00`, `u64 size` LE, bytes.

`package_hash` меняется от любого файла, включая `README.md`.

### `manifest_hash`

1. entries сортируются по `name`;
2. для каждого: `name`, `version`, `package_hash`, `flags`,
   `requires` (sorted), `dependencies` (sorted by name, normalized);
3. hash инициализируется FNV offset basis.

`manifest_hash` — gate для сервера.

### `mod_schema_hash`

Считается по **нормализованной скомпилированной схеме мода**, а не по
тексту Lua:

1. `schema`, `api`;
2. object types, sorted by `name`: name, version, visible_to, team,
   properties sorted by name (name, type tag, min/max/max_text, required,
   opaque);
3. multiplayer modes, sorted by `name`: name, version, default_access,
   slots sorted by slot, access sorted by slot, settings sorted by name;
4. type tag: `i` для int, `b` для bool, `t` для text.

Порядок вызовов в `mod:init` не влияет: нормализация сортирует всё.
`mod_schema_hash` — gate для сервера.

### `behavior_hash`

1. mods сортируются по `name`;
2. для каждого: `name`, `version`, `api`, bytes `main.lua` (или
   маркер «нет Lua»);
3. hash обновляется этими полями.

`behavior_hash` — gate для клиентов. Он не включает ассеты и
`README.md`: это отделяет логику от контента.

### `view_hash`

1. object types sorted by name: default view (model, height, scale, label);
2. multiplayer modes sorted by name: title, driver cosmetic values, start message;
3. hash обновляется нормализованными значениями.

`view_hash` — диагностика. По умолчанию mismatch не блокирует join;
`--strict-view` делает его gate.

### Сводка

| Хеш | Что покрывает | Кто сравнивает | Блокирует |
| --- | --- | --- | --- |
| `package_hash` | файлы одного мода | сервер (в manifest) | да |
| `manifest_hash` | все entries | сервер | да |
| `mod_schema_hash` | объекты, режимы, доступ, settings schema | сервер | да |
| `behavior_hash` | `main.lua` всех модов | клиенты | да |
| `view_hash` | view/title/messages | клиенты | нет, кроме `--strict-view` |

## 8.7. Переговоры

```text
TCP handshake
  -> SERVER_TIME_QUERY с capability list
  <- SERVER_TIME с распознанными tokens
  -> MOD_MANIFEST (game id 0 или выбранная игра)
  <- MOD_MANIFEST_ACK
  -> OBJECT_TYPES (game id + sealed registry)
  <- OBJECT_TYPES_ACK
  -> ATTACH_TO_GAME
  <- ATTACH_TO_GAME_RESPONSE, Z_TIME_RESPONSE, global object replay
  -> GAME_CONFIG_QUERY
  <- GAME_CONFIG_RESPONSE
  -> SET_WORLD
  <- world snapshot, player list, object snapshot, WORLD_SNAPSHOT_END
```

Свойства:

- capabilities фиксируются до attach; нельзя включить новую
  extension в уже идущей сессии;
- manifest и registry отправляются до attach;
- для новой игры (`game id 0`) первый клиент замораживает manifest и
  registry;
- каждый следующий клиент должен представить те же manifest content и
  registry, иначе attach отклоняется;
- game config задаётся один раз хостом и читается всеми;
- snapshot мира и объектов отправляется каждому входящему.

Capability string:

```text
VANGERS-MODS/2,VANGERS-OBJECTS/4,VANGERS-GAMECONFIG/4
```

Если мод загружен, а сервер не объявил matching capability, клиент
отказывается подключаться, а не входит в игру без репликации.

## 8.8. Совместимость

| Сравнение | Сторона | Результат |
| --- | --- | --- |
| `manifest_hash` | сервер | mismatch → join rejected |
| `mod_schema_hash` | сервер | mismatch → join rejected |
| `behavior_hash` | клиенты | mismatch → join rejected |
| `view_hash` | клиенты | warning; `--strict-view` → reject |
| `type_version` | сервер | входит в `mod_schema_hash` |
| `version` мода | никто | диагностика/UI |

`version` не является gate. Два мода с одинаковым кодом, но разными
`version`, могут быть несовместимы по хешу; два мода с разными
`version`, но одинаковым содержимым — совместимы.

## 8.9. Authority

| Значение | Create | Update | Delete |
| --- | --- | --- | --- |
| `owner` | любой игрок; создатель — owner | owner | owner |
| `host` | host | host | host |
| `everyone` | любой игрок | любой игрок | любой игрок |

Правила:

- доступ читается из слота режима, не из `properties`;
- сервер проверяет текущий и новый слот при update;
- смена слота не позволяет обойти host-only policy;
- объект с `visible_to = "same_world"` может обновлять только игрок в этом мире;
- `owner` / `team` / `everyone` можно обновлять между мирами;
- delete не проверяет мир;
- side-мод использует `default_access` активного режима.

Локальная проверка клиента — оптимизация, не замена серверной.

## 8.10. Visibility

| Значение | Кто получает | Мир |
| --- | --- | --- |
| `same_world` | игроки в мире записи | текущий |
| `owner` | owner station | между мирами |
| `team` | команда owner или `team` | между мирами |
| `everyone` | все | между мирами |

Правила:

- `same_world` — default;
- `team` без явного `team` использует цвет owner;
- `everyone` — не команда рендеру: клиент сам проверяет
  `object:world_id() == ctx.net.status().world_id`;
- snapshot фильтруется по тем же правилам;
- сервер не отправляет запись тем, кто не должен её видеть.

## 8.11. Host migration

- host — клиент, успешно настроивший игру (`SET_GAME_DATA`), а не
  первый вошедший;
- при обрыве host сохраняется 60 секунд для restore;
- reconnect с `RESTORE_CONNECTION` возвращает станцию и host status;
- после истечения окна сервер удаляет игрока, повышает первого
  оставшегося в мире (fallback — порядок входа) и рассылает
  `HOST_CHANGED`;
- клиент обновляет `ctx.multiplayer_mode.is_host()` и вызывает `on_host_start`;
- новый host восстанавливает состояние из replicated objects, а не
  из Lua locals.

Durable state:

- маршрут/точки;
- счёт и прогресс игроков;
- таймер;
- результат и победитель.

## 8.12. Что проверяет сервер

При create/update:

1. `object_type` есть в sealed registry;
2. `type_version` совпадает;
3. `properties` соответствуют схеме: имена, типы, диапазоны, text length;
4. `required` свойства присутствуют в create;
5. `visible_to` допустима;
6. `access` разрешает операцию;
7. `revision` совпадает с текущей;
8. idempotency `(owner, client_seq)` для retry;
9. лимиты очередей и записей.

При delete:

1. запись существует;
2. authority разрешает delete;
3. мир не проверяется.

Сервер не интерпретирует `view` и не применяет gameplay-эффекты.

## 8.13. Ошибки

| Код | Где | Действие |
| --- | --- | --- |
| `manifest_mismatch` | сервер | join rejected |
| `mod_schema_mismatch` | сервер | join rejected |
| `behavior_mismatch` | клиент | join rejected |
| `capability_missing` | клиент/сервер | refuse connection |
| `unknown_object_type` | сервер | object_rejected |
| `property_violation` | сервер | object_rejected |
| `not_authorized` | сервер | object_rejected |
| `stale_revision` | сервер | object_rejected; handle обновляет revision |
| `object_not_found` | сервер | object_rejected |
| `queue_full` | клиент | local error |
| `limit_exceeded` | сервер | object_rejected |

`object_rejected` не bump'ит revision. Следующий успешный update
использует старую revision.

## 8.14. Порядок применения

1. Lua phase: callbacks, `on_tick`, команды.
2. Очереди объектов: create/update/delete.
3. Локальная проверка authority и schema.
4. Отправка на сервер.
5. Серверная проверка и broadcast.
6. Приход событий на клиенты до следующего `world.tick`.

Retry после `stale_revision` — на следующем тике, не в том же
callback.

## 8.15. Ограничения

- сервер не загружает Lua и не знает, что такое `mod:init`;
- сервер не интерпретирует `view`;
- сервер не решает исход матча;
- сервер не хранит Lua locals;
- сервер не может «попросить» мод что-то сделать: он только
  фильтрует и пересылает;
- клиент не может обойти sealed schema, даже если его Lua считает
  свойство допустимым.

Эти ограничения — не недостатки, а граница доверия: сервер проверяет
данные, клиент выполняет правила.
