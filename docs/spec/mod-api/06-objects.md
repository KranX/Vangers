# 6. Сетевые объекты

## 6.1. Модель

```text
NetworkObject
├─ object_id        u64, opaque
├─ object_type      canonical name
├─ type_version     u16
├─ station_id       владелец
├─ world_id         u16
├─ x, y             i32
├─ radius           i16
├─ revision         u32
├─ visible_to       same_world | owner | team | everyone
├─ team             u8 | nil
├─ properties       данные объекта
└─ view             model, height, scale, label
```

Сетевой объект — это запись, которой обмениваются клиенты через relay.
Это не игрок, не мир и не машина.

| Часть | Кто проверяет | Входит в `mod_schema_hash` |
| --- | --- | --- |
| `visible_to` | сервер | да |
| `properties` | сервер по схеме | да |
| `view` | сервер проверяет размер и типы | нет |

## 6.2. Создание

```lua
local marker_creation = ctx.net.objects.create("example:control_point_marker", {
	world_id = ctx.world_id,
	x = 1500,
	y = 900,
	radius = 500,
	visible_to = "everyone",
	properties = {
		holder_station = 0,
		active = true,
	},
	view = {
		model = "Teleport",
		height = 128,
		scale = 2.0,
		label = "Control point",
	},
})
```

| Ключ | Тип | Обязателен | Default |
| --- | --- | --- | --- |
| `object_type` (аргумент) | string или `ObjectType` | да | — |
| `world_id` | integer | нет | текущий мир |
| `x`, `y` | integer | нет | `0` |
| `radius` | integer | нет | `0` |
| `visible_to` | string | нет | из схемы типа объекта |
| `team` | integer | нет | из схемы или команда владельца |
| `properties` | table | нет | `{}` |
| `view` | table | нет | из поведения типа объекта |

Правила:

- `object_type` — canonical name или `ObjectType` handle; тип должен быть
  в скомпилированной схеме;
- `world_id` — `0..65535`;
- `x`, `y` — `-1000000..1000000`;
- `radius` — `0..32767`;
- `properties` проверяются по схеме до постановки в очередь;
- `view` проверяется по размерам до постановки в очередь;
- `visible_to` можно переопределить, если это разрешено режимом.

Возвращает `ObjectCreation` или `nil, error`:

- `nil, error` — локальная ошибка (неизвестный тип, bad property,
  queue full, нет соединения);
- `ObjectCreation` — интент принят в локальную очередь.

`create` не возвращает `true`. Он возвращает handle, у которого есть
состояние и callbacks. Переменную называйте по объекту:
`marker_creation`, `result_creation`, `turret_creation`.

## 6.3. `ObjectCreation`

```lua
marker_creation:on_created(function(marker)
	ctx.log("created", marker:id())
end)

marker_creation:on_rejected(function(error)
	ctx.log("rejected", error.code, error.message)
end)
```

| Метод | Возвращает | Назначение |
| --- | --- | --- |
| `:id()` | u64 или nil | id после `created` |
| `:state()` | string | `pending`, `created`, `rejected`, `cancelled` |
| `:on_created(fn)` | `ObjectCreation` | успех |
| `:on_rejected(fn)` | `ObjectCreation` | отказ |
| `:cancel()` | boolean | отменить, пока pending |

Правила:

- локальная валидация синхронна;
- серверный результат приходит в тике, когда обработан ответ;
- на одно создание приходит ровно один terminal event: `created` или
  `rejected`;
- если callback зарегистрирован после terminal event, он вызывается
  на следующем тике;
- `cancel()` после terminal event возвращает `false`;
- `ObjectCreation` не живёт после выгрузки мода.

## 6.4. Чтение

```lua
local marker = ctx.net.objects.get(object_id)
if marker == nil then
	return
end

local markers = ctx.net.objects.find({
	object_type = "example:control_point_marker",
	world_id = ctx.net.status().world_id,
	limit = 1,
})
```

| Функция | Возвращает | Правило |
| --- | --- | --- |
| `get(object_id)` | `Object` или nil | id > 0 |
| `find(filter)` | array<Object> | локальный snapshot |
| `delete(object_id)` | boolean, error | очередь |

`find` не ходит на сервер: он фильтрует локально реплицированный
snapshot. Результат сортируется по `object_id` возрастанию.

### Фильтр

| Ключ | Значение |
| --- | --- |
| `object_id` | точный id |
| `object_type` | canonical name |
| `station_id` | точная станция |
| `world_id` | точный мир |
| `visible_to` | точная видимость |
| `team` | точная команда |
| `properties` | точные значения свойств |
| `near` | `{ x, y, radius }` |
| `limit` | `1..1024`, default `64` |

Неизвестный ключ — `invalid_filter`. `properties` сравнивает только
указанные свойства.

## 6.5. `Object`

```lua
local marker = ctx.net.objects.get(id)

local holder = marker:get("holder_station")
marker:set("holder_station", station_id)
marker:set_view({ label = "Blue control point" })
marker:set_visible_to("team", 3)
```

| Метод | Возвращает |
| --- | --- |
| `:id()` | u64 |
| `:object_type()` | canonical name |
| `:type_version()` | u16 |
| `:world_id()` | u16 |
| `:station_id()` | u8 |
| `:x()`, `:y()` | i32 |
| `:radius()` | i16 |
| `:revision()` | u32 |
| `:visible_to()` | string |
| `:team()` | u8 или nil |
| `:properties()` | копия table |
| `:view()` | копия table |
| `:get(name)` | value |
| `:set(name, value)` | true / false, error |
| `:set_visible_to(who, team?)` | true / false, error |
| `:set_view(spec)` | true / false, error |
| `:delete()` | true / false, error |
| `:can_update()` | boolean |
| `:can_delete()` | boolean |
| `:is_valid()` | boolean |
| `:on(event, fn)` | `Subscription` |

Правила:

- `properties()` и `view()` возвращают копии;
- `get` на неизвестном свойстве — `unknown_property`;
- `set` проверяет тип и диапазон до постановки в очередь;
- `set_visible_to` не может менять `object_type`;
- `set_view` частичный: указанные поля заменяются;
- `revision` управляется handle; пользователь его не передаёт;
- `can_update` / `can_delete` — локальная оптимистичная проверка;
- после `on_destroy` handle invalid.

### Coalescing

Несколько `set` одного handle в одном тике сливаются в один update:

```lua
marker:set("holder_station", 1)
marker:set("holder_station", 2)
marker:set("active", true)
```

Уйдёт один update с `holder_station = 2`, `active = true`.

### Revision

`set` не требует `revision` от пользователя. Handle хранит последнюю
известную ревизию и подставляет её в update. Если сервер ответил
`stale_revision`, handle обновляет revision из ошибки; повтор — на
следующем тике.

## 6.6. Видимость

`visible_to` — это не «сеть вообще», а ответ на вопрос «кто видит
объект».

| Значение | Кто видит | Мир |
| --- | --- | --- |
| `same_world` | игроки в мире объекта | текущий |
| `owner` | только владелец | между мирами |
| `team` | команда владельца или `team` | между мирами |
| `everyone` | все игроки | между мирами |

`team` имеет смысл только при `visible_to = "team"`. Если `team` нет,
используется команда владельца.

## 6.7. Удаление

```lua
local ok, err = marker:delete()
```

Правила:

- проверяется `delete`-доступ слота;
- удаление не проверяет мир;
- удаление несуществующего объекта — `object_not_found`;
- после успешного delete handle invalid.

## 6.8. События

```lua
ctx.net.objects.on("created", function(object) end)
ctx.net.objects.on("updated", function(object) end)
ctx.net.objects.on("removed", function(object, reason) end)
ctx.net.objects.on("rejected", function(creation, error) end)
```

| Событие | Payload | Когда |
| --- | --- | --- |
| `created` | `object` | запись появилась в локальном view |
| `updated` | `object` | revision изменилась |
| `removed` | `object, reason` | запись удалена |
| `rejected` | `creation, error` | сервер отклонил create/update/delete |

Правила:

- payload — `Object`, а не сырая запись;
- `removed` handle валиден только на время callback;
- события доставляются до `world.tick` и до `multiplayer_mode:on_tick`;
- очередь — 256 событий на тик; переполнение отбрасывает самое старое.

`Object:on`:

```lua
marker:on("updated", function(object)
	ctx.log("revision", object:revision())
end)

marker:on("removed", function(reason)
	ctx.log("removed", reason)
end)
```

## 6.9. Доступ

Локальная проверка:

- `create`: слот объекта и `access` режима;
- `update`: текущий слот и новый слот;
- `delete`: текущий слот.

Сервер проверяет то же самое и является финальным арбитром. Если
локальная проверка прошла, а сервер отклонил — придёт `rejected` с
`not_authorized`.

Side-мод использует `default_access` активного режима. Если режим не
знает слот side-мода, применяется default. Поэтому side-мод работает
под `owner`, но может быть отклонён под `host`, если режим не объявил
для него правило.

## 6.10. Ошибки

```lua
{
	code = "property_out_of_range",
	message = "index must be in 0..63",
	property = "index",
	object_id = 42,
}
```

| Код | Причина |
| --- | --- |
| `invalid_argument` | неверный тип аргумента |
| `unknown_object_type` | объект не в схеме |
| `unknown_property` | свойство не объявлено |
| `missing_property` | нет required-свойства |
| `property_out_of_range` | int вне диапазона |
| `property_text_too_long` | text длиннее `max_text` |
| `invalid_filter` | неизвестный ключ фильтра |
| `not_connected` | нет network sink |
| `not_authorized` | нет доступа |
| `object_not_found` | id не найден |
| `stale_revision` | ревизия устарела |
| `queue_full` | очередь интентов заполнена |
| `limit_exceeded` | превышен лимит |
| `server_rejected` | сервер отклонил |

Локальные ошибки возвращаются синхронно. Серверные приходят через
`rejected`.

## 6.11. Лимиты

| Лимит | Значение |
| --- | --- |
| create/update/delete в очереди | 32 на операцию |
| события объектов на тик | 256 |
| `find` результатов | 1024 |
| свойств на объект | 32 |
| text-свойство | 256 байт |
| `view.model` | 64 байта |
| `view.label` | 64 байта |
| `radius` | `0..32767` |
| `x`, `y` | `-1000000..1000000` |

## 6.12. Пример

```lua
local marker_creation = ctx.net.objects.create("example:control_point_marker", {
	world_id = ctx.world_id,
	x = 1500,
	y = 900,
	radius = 500,
	visible_to = "everyone",
	properties = {
		holder_station = 0,
		active = true,
	},
	view = {
		model = "Teleport",
		label = "Control point",
	},
})

marker_creation:on_created(function(marker)
	marker:set("active", true)
end)

marker_creation:on_rejected(function(error)
	ctx.log("create rejected", error.code, error.message)
end)
```
