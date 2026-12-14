# Приложение A. Имена и словарь

## A.1. Грамматика идентификаторов

| Объект | Грамматика | Пример |
| --- | --- | --- |
| mod name | `[a-z][a-z0-9_]*`, 1..32 | `turret`, `extra_items` |
| object type / multiplayer mode name | `mod ":" segment ("/" segment)*` | `turret:turret`, `example:snake/checkpoint` |
| segment | `[a-z][a-z0-9_]*`, 1..32 | `control_point` |
| property | `[a-z][a-z0-9_]*`, 1..32 | `holder_station` |
| slot | `[a-z][a-z0-9_]*`, 1..32 | `checkpoint` |
| setting | `[a-z][a-z0-9_]*`, 1..32 | `hold_ms` |
| stream | `[a-z][a-z0-9_.]*`, 1..64 | `loot`, `shop.price` |
| event | `[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+` | `world.tick` |
| reason | `[a-z][a-z0-9_]*`, 1..64 | `chain_complete` |
| error code | `[a-z][a-z0-9_]*`, 1..64 | `stale_revision` |
| save key | `[A-Za-z0-9_.:/-]`, 1..128 | `deployed`, `stats/kills` |

Правила:

- только ASCII;
- верхний регистр запрещён в именах типов объектов;
- `-`, `.`, `/`, `:` допустимы только там, где указаны;
- ведущая цифра запрещена;
- пустой segment запрещён;
- имя типа объекта/режима всегда начинается с имени мода;
- mod name не может быть ключевым словом Lua: `vangers.mods.<name>`
  использует точечный доступ.

## A.2. Пространства имён

Правило: **существительное — namespace, глагол — функция**.

```lua
vangers.net.objects.create(...)   -- хорошо
vangers.world.find(...)            -- хорошо
vangers.multiplayer_mode.show_message(...)     -- хорошо

vangers.createObject(...)          -- плохо
vangers.getPlayer(...)             -- плохо
vangers.net.new(...)               -- плохо
```

Исключение: если глагол уже в родителе, лист может быть
существительным:

```lua
vangers.world.command.spawn.object
vangers.world.command.spawn.effect
```

Правила:

- namespace — `snake_case`, множественное число для коллекций:
  `objects`, `actions`, `panels`;
- функция namespace вызывается через точку:
  `ctx.world.find(...)`, `ctx.net.objects.create(...)`;
- метод handle вызывается через двоеточие:
  `object:set(...)`, `multiplayer_mode:finish(...)`;
- `mod:init` / `mod:start` — методы таблицы `mod`, тоже двоеточие;
- `mod:register_object_type` / `mod:register_multiplayer_mode` — методы загрузчика,
  двоеточие;
- функция — глагол в `snake_case`: `create`, `set`, `find`;
- свойство данных — существительное: `world_id`, `station_id`;
- boolean — `is_*`, `can_*`, `has_*`: `is_host`, `can_update`;
- счётчик — `*_count`: `player_count`;
- единицы — в имени: `time_ms`, `radius`, `hold_ms`;
- id — с суффиксом: `world_id`, `station_id`, `object_id`;
- имя — с суффиксом: `world_name`, `multiplayer_mode_name`.

## A.3. Функции

| Операция | Имя | Пример |
| --- | --- | --- |
| один объект по id | `get` | `ctx.world.get(id)` |
| все объекты | `list` | `ctx.world.list()` |
| фильтр | `find` | `ctx.net.objects.find(filter)` |
| предикат | `exists` / `is_*` / `can_*` | `object:can_update()` |
| количество | `count` | `ctx.net.objects.count(filter)` |
| создать запись | `create` | `ctx.net.objects.create(...)` |
| обновить запись | `set_*` | `object:set(...)` |
| удалить запись | `delete` | `object:delete()` |
| установить скаляр | `set_*` | `multiplayer_mode:set_title(...)` |
| поставить интент | `request` | `ctx.input.request(...)` |
| зарегистрировать | `register_*` | `mod:register_object_type(...)` |
| подписаться | `on` | `ctx.events.on(...)` |
| таймер | `after` / `every` | `ctx.timer.after(...)` |
| отменить | `cancel` / `off` | `timer:cancel()` |

Запрещено:

- `new` на уровне домена (`ctx.net.new`);
- `get_*` для контекстных геттеров (`ctx.world.get_tick`);
- `update` без объекта (`ctx.net.update(id, ...)`);
- `remove` вместо `delete` для записей;
- `add` для объектов (используйте `create`);
- `destroy` для объектов (используйте `delete`).

Контекстные геттеры — исключение:

```lua
ctx.world.tick
ctx.world.time_ms
ctx.world.local_player
ctx.net.status
ctx.multiplayer_mode.context
ctx.multiplayer_mode.setting
```

Это существительные, потому что возвращают текущий контекст, а не
выборку по id.

## A.4. Переменные и константы

| Вид | Стиль | Пример |
| --- | --- | --- |
| локальная переменная | `snake_case` | `held_ms` |
| свойство таблицы | `snake_case` | `world_id` |
| константа | `UPPER_SNAKE` | `MAX_CHECKPOINTS` |
| функция | `snake_case` | `ensure_host_objects` |
| callback | `on_*` | `on_tick` |
| boolean | `is_*` / `has_*` | `is_host` |

Правила:

- не сокращайте без нужды: `station`, а не `st`;
- допустимые сокращения: `id`, `ms`, `x`, `y`, `ui`, `fx`, `rng`,
  `api`;
- не используйте `data`, `info`, `value`, `item` как универсальные
  имена;
- не используйте `type` как имя переменной, если это не тип;
- не используйте `world` без суффикса, если это id или имя.

## A.5. Зарезервированные и неоднозначные слова

Слова ниже имеют одно значение. Для других смыслов — суффикс.

| Слово | Значение | Не путать с |
| --- | --- | --- |
| `object` | экземпляр сетевого объекта | `object_type`, `object_id` |
| `object_type` | схема/тип сетевого объекта | `object` (экземпляр) |
| `id` | идентификатор | `object_id`, `station_id` |
| `world` | мир | `world_id`, `world_name` |
| `owner` | владелец в `access` | `station_id` |
| `properties` | данные экземпляра | `save_state`, `ui_state` |
| `settings` | настройки режима | `game_config` |
| `context` | контекст | `multiplayer_mode_context`, `behavior_context` |
| `action` | действие | `ui_action`, `net_action` |
| `multiplayer_mode` | режим | `weapon_mode` |
| `view` | внешний вид | `object_view`, `multiplayer_mode_view` |
| `visible_to` | кто видит объекты типа | `net` (namespace) |
| `access` | кто может менять объекты типа | `owner`, `host`, `everyone` |
| `team` | команда | `station_id` |
| `host` | клиент-настройщик | `server` |
| `server` | relay | `host` |

Зарезервированные имена свойств:

```text
id, object_id, object_type, type_version, station_id, world_id,
x, y, radius, revision, visible_to, team, properties, view,
multiplayer_mode, mode
```

Зарезервированные имена настроек:

```text
multiplayer_mode, multiplayer_mode_name, mode, world, world_id, station, station_id,
host, tick, time_ms, map_size, mod_schema_hash, behavior_hash
```

## A.6. Словарь

| Термин | Определение |
| --- | --- |
| **мод** | пакет с `mod.toml`, необязательным `main.lua` и `content/` |
| **манифест** | `mod.toml`: идентичность и требования |
| **схема мода** | `mod_schema`: типы объектов, режимы, доступ, настройки |
| **поведение** | результат `mod:start`: view, callbacks, правила |
| **тип сетевого объекта** | схема `visible_to` / `properties`, объявленная в `mod:init` |
| **сетевой объект** | экземпляр типа с id, владельцем, миром, свойствами и view |
| **свойства** | данные экземпляра, которые синхронизируются |
| **visible_to** | кто видит объекты типа |
| **multiplayer-режим** | lifecycle + settings + access + драйвер |
| **access** | кто может создавать, менять и удалять объекты типа |
| **settings** | типизированные настройки режима |
| **view** | модель, высота, масштаб, подпись |
| **станция** | `station_id`, владелец записи |
| **мир** | `world_id` / `world_name` |
| **хост** | клиент, настроивший игру |
| **relay** | сервер, который хранит и пересылает |
| **capability** | разрешение на host-пространство |
| **dependency** | другой мод, нужный этому моду |
| **`mod_schema_hash`** | хеш скомпилированной схемы мода |
| **behavior hash** | хеш Lua-кода |
| **view hash** | хеш косметики, диагностика |

## A.7. Хорошо и плохо

| Плохо | Почему | Хорошо |
| --- | --- | --- |
| `vangers.getPlayer()` | глагол в корне | `ctx.world.local_player()` |
| `vangers.net.new()` | `new` на домене | `ctx.net.objects.create()` |
| `add_object` | не говорит, что это тип | `add_object_type` |
| `marker` для типа | путает тип и экземпляр | `marker_type` |
| `object.owner` | не говорит, что station | `object:station_id()` |
| `object.world` | число или строка | `object:world_id()` |
| `properties.role` | role больше нет | `object:visible_to()` |
| `properties.model` | view — отдельно | `object:view().model` |
| `multiplayer_mode.message()` | не глагол | `multiplayer_mode.show_message()` |
| `multiplayer_mode.setting_defaults` | declarative-таблица | `multiplayer_mode:set_setting_default()` |
| `driver = "lua"` | магическая строка | нет `use_*` |
| `zone` | неоднозначно | `control_point` |
| `presentation` | жаргон | `view` |
| `replication` | не говорит, кому | `visible_to` |
| `create` → `true` | нет id и ошибки | `ObjectCreation` |
| `request` (переменная) | не говорит, что создаётся | `marker_creation` |
| `revision` в API | утечка протокола | handle управляет |

## A.8. Deprecated-имена

Старые имена ревизии 5 удалены в P3 и описаны в таблице 10.6 как история
миграции. Механизм `deprecated` сохранён для будущих замен:

- имя сначала работает как алиас с заменой;
- логирует `deprecated` один раз на имя (`vangers.diagnostics.deprecated`);
- имеет срок удаления не меньше двух релизов после появления замены;
- новый код не должен использовать deprecated-имена.
