# 3. Mod schema API

## 3.1. Что такое `mod_schema`

`mod_schema` — это **схема мода**: какие типы сетевых объектов и
multiplayer-режимы он добавляет.

Схема отвечает только на вопросы, которые можно проверить без игры:

- какие типы сетевых объектов существуют;
- кто видит объекты этого типа;
- какие у них свойства;
- какие есть multiplayer-режимы;
- какие типы объектов входят в режим;
- кто может создавать, менять и удалять объекты этих типов;
- какие настройки есть у режима.

Схема **не содержит**:

- модель, высоту, масштаб и подпись — это `view` в поведении;
- callbacks и правила — это `mod:start`;
- значения настроек по умолчанию — это поведение;
- title режима и драйвер — это поведение.

Схема — это данные, поэтому она задаётся таблицами. Поведение — это
код, поэтому оно задаётся функциями в `mod:start`.

## 3.2. Тип сетевого объекта и экземпляр

**Тип сетевого объекта** — это схема, которую объявляет `mod:init`:
`visible_to`, `properties`, версия. **Сетевой объект** — это экземпляр
этого типа, запись, которую видят другие игроки:

```text
NetworkObject
├─ object_id        u64
├─ object_type      canonical name
├─ type_version     u16
├─ station_id       владелец
├─ world_id         мир
├─ x, y             координаты
├─ radius           радиус
├─ revision         версия записи
├─ visible_to       кто видит
├─ team             команда, если visible_to = "team"
├─ properties       данные объекта
└─ view             модель, высота, масштаб, подпись
```

`object_type` — имя типа; `object_id` — идентификатор экземпляра.
`add_object_type` объявляет тип, `ctx.net.objects.create(object_type, ...)`
создаёт экземпляр.

Это **не** игрок, не мир и не машина. Игрок — это `station`/`actor`,
мир — это `world_id`, машина — это игровой актор. Сетевой объект — это
запись, которой обмениваются клиенты через relay.

## 3.3. `mod_schema:add_object_type(name, spec)`

```lua
local checkpoint_type = mod_schema:add_object_type("example:snake_checkpoint", {
	visible_to = "everyone",
	properties = {
		index = { type = "int", min = 0, max = 63, required = true },
	},
})
```

| Поле `spec` | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `version` | integer | нет | версия схемы типа объекта; default `1` |
| `visible_to` | string | да | `same_world`, `owner`, `team`, `everyone` |
| `team` | integer | нет | `0..31`; только при `visible_to = "team"` |
| `properties` | table | нет | свойства типа объекта |

Правила:

- `name` — canonical name вида `mod:segment`, например
  `example:snake_checkpoint`;
- namespace должен совпадать с именем мода;
- имя уникально в пределах `mod_schema`;
- `version` — версия **схемы типа объекта**, не версия мода; в простом
  случае её можно не писать;
- `visible_to` обязателен: автор должен явно решить, кто видит объекты
  этого типа;
- `team` допустим только при `visible_to = "team"`;
- `properties` может быть пустым, если объектам этого типа не нужны
  данные;
- `view` в схеме не задаётся.

### `visible_to`

| Значение | Кто видит объект |
| --- | --- |
| `same_world` | только игроки в том же мире |
| `owner` | только владелец объекта |
| `team` | команда владельца или `team` |
| `everyone` | все игроки, в любом мире |

`visible_to` не «публикует» объект из ниоткуда. Клиент отправляет
состояние объекта на relay; relay пересылает его тем клиентам, которые
попадают под `visible_to`.

## 3.4. Свойства типа объекта

`properties` — это схема данных, которые синхронизируются у экземпляров
этого типа:

```lua
properties = {
	index = {
		type = "int",
		min = 0,
		max = 63,
		required = true,
	},
	label = {
		type = "text",
		max_text = 64,
	},
	active = {
		type = "bool",
	},
}
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `type` | string | да | `int`, `bool`, `text` |
| `min` | integer | для `int` | нижняя граница |
| `max` | integer | для `int` | верхняя граница |
| `max_text` | integer | для `text` | `1..256` байт |
| `required` | boolean | нет | свойство обязано быть в `create` |
| `opaque` | boolean | нет | сервер проверяет тип и размер, не диапазон |

Правила:

- имя свойства — `[a-z][a-z0-9_]*`, 1..32 байта;
- имя уникально внутри объекта;
- для `int` обязательны `min` и `max`, `min <= max`;
- для `text` обязателен `max_text`;
- для `bool` границы запрещены;
- `required` по умолчанию `false`;
- `opaque` по умолчанию `false`;
- неизвестный ключ — ошибка.

Если свойство не `required` и отсутствует в `create`:

| Тип | Значение |
| --- | --- |
| `int` | `0` |
| `bool` | `false` |
| `text` | `""` |

`index` в примере — это просто имя свойства, которое выбрал автор. Для
Snake это номер чекпоинта. API не придаёт `index` смысла; сервер
проверяет только тип и диапазон.

### Зарезервированные имена

Нельзя использовать как свойства:

```text
id, object_id, object_type, type_version, station_id, world_id,
x, y, radius, revision, visible_to, team, properties, view,
multiplayer_mode, mode
```

## 3.5. `mod_schema:add_multiplayer_mode(name, spec)`

```lua
local mode = mod_schema:add_multiplayer_mode("example:snake", {
	default_access = "owner",
	object_types = {
		-- checkpoint_type и progress_type объявлены выше
		checkpoint = checkpoint_type,
		progress = progress_type,
	},
	access = {
		checkpoint = {
			create = "host",
			update = "host",
			delete = "host",
		},
		progress = {
			create = "owner",
			update = "owner",
			delete = "owner",
		},
	},
	settings = {
		checkpoints_number = {
			type = "int",
			min = 1,
			max = 64,
		},
	},
})
```

| Поле `spec` | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `version` | integer | нет | версия схемы режима; default `1` |
| `default_access` | string | нет | `owner`, `host`, `everyone`; default `owner` |
| `object_types` | table | нет | слот -> тип объекта |
| `access` | table | нет | слот -> правила доступа |
| `settings` | table | нет | настройки режима |

Правила:

- `object_types` — это **именованные слоты режима**. Ключ слота — это
  локальное имя типа объекта в режиме, значение — тип, объявленный в
  этом же `mod_schema`;
- слот уникален; один тип может быть в нескольких слотах;
- `access` ссылается на слот из `object_types`;
- `default_access` применяется к слотам без явного `access`;
- `settings` — типизированные настройки режима;
- `version` — версия схемы режима, не версия мода.

## 3.6. Доступ

`access` отвечает на вопрос «кто может это сделать с объектом»:

| Значение | Create | Update | Delete |
| --- | --- | --- | --- |
| `owner` | любой игрок; создатель становится владельцем | владелец | владелец |
| `host` | только хост игры | только хост | только хост |
| `everyone` | любой игрок | любой игрок | любой игрок |

`owner` — это игрок, который создал объект. `host` — игрок, который
настроил игру. `everyone` — любой игрок.

`default_access` применяется к объектам, для которых нет явного
правила. Это нужно side-модам: они не обязаны описывать права в каждом
режиме.

## 3.7. Настройки режима

`settings` — это параметры режима, которые задаёт хост:

```lua
settings = {
	checkpoints_number = {
		type = "int",
		min = 1,
		max = 64,
	},
	allow_draw = {
		type = "bool",
	},
	banner = {
		type = "text",
		max_text = 128,
	},
}
```

Правила:

- имя настройки — `[a-z][a-z0-9_]*`, 1..32 байта;
- тип — `int`, `bool` или `text`;
- для `int` обязательны `min` и `max`;
- для `text` обязателен `max_text`;
- `required` и `opaque` запрещены;
- значения по умолчанию задаются в поведении:
  `multiplayer_mode:set_setting_default("checkpoints_number", 9)`.

## 3.8. Валидация

Порядок:

1. Проверить имена типов объектов и режимов.
2. Проверить `visible_to` и `team`.
3. Проверить свойства: имена, типы, диапазоны, reserved names.
4. Проверить `object_types`: слоты и ссылки на типы.
5. Проверить `access`: слоты и значения.
6. Проверить `settings`: имена, типы, диапазоны.
7. Нормализовать и посчитать `mod_schema_hash`.

Типичные ошибки:

| Код | Причина |
| --- | --- |
| `mod_schema_duplicate_object_type` | два типа объекта с одним именем |
| `mod_schema_bad_object_type_name` | имя не по грамматике |
| `mod_schema_missing_visible_to` | тип объекта без `visible_to` |
| `mod_schema_bad_visible_to` | неизвестное `visible_to` |
| `mod_schema_bad_team` | `team` без `visible_to = "team"` |
| `mod_schema_duplicate_property` | два свойства с одним именем |
| `mod_schema_bad_property` | неверный тип или ключ свойства |
| `mod_schema_bad_range` | неверный диапазон |
| `mod_schema_reserved_property` | зарезервированное имя свойства |
| `mod_schema_duplicate_multiplayer_mode` | два режима с одним именем |
| `mod_schema_unknown_object_type` | слот ссылается на неизвестный тип |
| `mod_schema_duplicate_object_type_slot` | два слота с одним именем |
| `mod_schema_unknown_slot` | `access` ссылается на неизвестный слот |
| `mod_schema_bad_access` | неверное значение доступа |
| `mod_schema_duplicate_access` | две записи для одного слота |
| `mod_schema_bad_setting` | неверная настройка |
| `mod_schema_duplicate_setting` | две настройки с одним именем |
| `mod_schema_reserved_setting` | зарезервированное имя настройки |
| `mod_schema_frozen` | изменение после `mod:init` |

Ошибка схемы — фатальная для мода. В мультиплеере join отклоняется;
в single-player мод disabled.

## 3.9. Dump схемы

`vangers mod schema <path>` печатает стабильный TOML:

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode", "net.objects"]
dependencies = []

[[object_types]]
name = "example:snake_checkpoint"
version = 1
visible_to = "everyone"

[[object_types.properties]]
name = "index"
type = "int"
min = 0
max = 63
required = true

[[multiplayer_modes]]
name = "example:snake"
version = 1
default_access = "owner"

[[multiplayer_modes.object_types]]
slot = "checkpoint"
object_type = "example:snake_checkpoint"

[[multiplayer_modes.access]]
slot = "checkpoint"
create = "host"
update = "host"
delete = "host"

[[multiplayer_modes.settings]]
name = "checkpoints_number"
type = "int"
min = 1
max = 64
```

Правила:

- типы объектов сортируются по `name`;
- свойства сортируются по `name`;
- режимы сортируются по `name`;
- слоты, доступ и настройки сортируются по имени;
- `team` печатается только если задан;
- `required` и `opaque` печатаются только если `true`;
- dump не содержит `view`, callbacks, title, default, driver.

## 3.10. Замороженная схема

После `mod:init`:

- `add_object_type` и `add_multiplayer_mode` поднимают `mod_schema_frozen`;
- изменение типов объектов, свойств, режимов, слотов, доступа и настроек
  запрещено;
- `mod:start` видит только скомпилированную схему;
- dump остаётся доступным инструментам.

## 3.11. Почему таблицы, а не цепочка вызовов

Схема — это данные. Таблица позволяет увидеть тип объекта или режим
целиком:

```lua
local checkpoint_type = mod_schema:add_object_type("example:snake_checkpoint", {
	visible_to = "everyone",
	properties = {
		index = { type = "int", min = 0, max = 63, required = true },
	},
})
```

Цепочка вызовов разнесла бы одно объявление по строкам и усложнила бы
чтение. Поведение остаётся кодом: `mod:start` и callbacks — это
функции, а не таблицы.
