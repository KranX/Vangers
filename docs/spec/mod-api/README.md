# Спецификация Lua API и формата модов

Статус: **target specification, ревизия 6**. Документ описывает итоговое
состояние, а не текущую реализацию. Ревизия 6 переходит на игровые
понятия: `object_type` (тип), `object` (экземпляр), `properties`,
`visible_to`, `access`, `settings`.

Текущее поведение описано в
[`scripting/network-mods.md`](../../scripting/network-mods.md),
[`scripting/live.md`](../../scripting/live.md) и
[`scripting/spec/host-api.md`](../../scripting/spec/host-api.md).
Канонический feature-level статус — в
[`scripting/spec/checklist.md`](../../scripting/spec/checklist.md).
Мотивация, глобальный план и критерии приёмки — в
[`api-and-mods-consistency-plan.md`](../../api-and-mods-consistency-plan.md).
Пошаговый инженерный чеклист — в
[`12-refactoring-checklist.md`](12-refactoring-checklist.md).

Это нормативная спецификация. Если код расходится с ней, правится код,
а не документ.

## 0.1. Термины

| Термин | Значение |
| --- | --- |
| **мод** | пакет с `mod.toml`, необязательным `main.lua` и `content/` |
| **манифест** | `mod.toml`: имя, версии, `requires`, `dependencies` |
| **схема мода** | `mod_schema`: типы сетевых объектов, режимы, доступ, настройки |
| **тип сетевого объекта** | схема `visible_to` / `properties`, объявленная в `mod:init` |
| **сетевой объект** | экземпляр типа: id, владелец, мир, свойства, view |
| **свойства** | данные экземпляра, которые синхронизируются |
| **visible_to** | кто видит объекты типа: `same_world`, `owner`, `team`, `everyone` |
| **multiplayer-режим** | правила матча: типы объектов, доступ, настройки, lifecycle |
| **access** | кто может создавать, менять и удалять объекты типа |
| **settings** | типизированные настройки режима |
| **view** | модель, высота, масштаб, подпись |
| **станция** | `station_id`, владелец объекта |
| **мир** | `world_id` и `world_name` |
| **хост** | клиент, который настроил игру |
| **relay** | сервер, который хранит и пересылает состояние |

В тексте «режим» означает `multiplayer_mode`; старое API-имя `mode`
удалено в P3.

## 0.2. Что входит в спецификацию

- формат пакета и манифеста `mod.toml` (schema 2);
- две фазы Lua: `mod:init(mod_schema)` и `mod:start(ctx)`;
- схема: `add_object_type`, `add_multiplayer_mode`;
- поведение: `register_object_type`, `register_multiplayer_mode`, view,
  callbacks, драйверы;
- `ctx` и пространства имён, доступные моду;
- сетевые объекты: `ctx.net.objects`, свойства, `visible_to`, события;
- multiplayer-режимы: lifecycle, access, settings, контекст;
- multiplayer: authority, visibility, хеши, артефакты для сервера;
- ошибки, лимиты, CLI и dump схемы;
- миграция со старых имён.

## 0.3. Чего здесь нет

- полного описания игровых команд `world.command.*`: здесь заданы
  целевые имена и gating, payload'ы остаются как в текущем API;
- полного описания UI-панелей и вёрстки;
- формата content-паков за пределами `content/`;
- wire-format байт-в-байт;
- серверной реализации: сервер не читает TOML и Lua.

## 0.4. Решения

1. **Две функции.** Схема и поведение — разные фазы:
   `mod:init(mod_schema)` и `mod:start(ctx)`.
2. **Схема — таблицы, поведение — код.** Объект и режим описываются
   таблицей, потому что это данные. Поведение остаётся функциями.
3. **Dump — TOML.** Стабильный и читаемый.
4. **Песочница.** Весь код `main.lua` работает в mod sandbox: чистый
   Lua stdlib плюс `mod`; `mod_schema` и `ctx` приходят аргументами.
5. **Content-only мод.** `main.lua` не обязателен, если моду не нужны
   типы объектов, режимы или поведение.
6. **Регистрация.** `register_object_type` / `register_multiplayer_mode`
   проверяются по `mod_schema`.
7. **Ошибки.** Ошибка схемы исключает мод; ошибка поведения выгружает
   мод.
8. **`require`.** В v1 мод — один `main.lua`; `require` нет.
9. **Имена модов.** `[a-z][a-z0-9_]*`, до 32 символов, не ключевое
   слово Lua.
10. **`requires`.** Мод не видит глобальный `vangers`; `ctx` содержит
    только разрешённые пространства.
11. **`visible_to` обязателен.** Каждый объект явно говорит, кто его
    видит.
12. **Слоты драйверов.** `checkpoint_race` требует слоты `checkpoint`,
    `progress`; `timed_race` — `checkpoint`, `timer`.
13. **`on_host_start`.** Уведомление о миграции хоста.
14. **Coalescing.** Несколько `set` / `set_view` / `set_visible_to` на
    одном handle в одном тике сливаются в один update.
15. **Точка и двоеточие.** Namespace-функции — через точку
    (`ctx.net.objects.create(...)`), методы handle — через двоеточие
    (`object:set(...)`).
16. **`entity` → `object`.** Сетевой объект — это запись, которую видят
    игроки; не игрок, не мир, не машина.
17. **`state` → `properties`.** Свойства — данные объекта.
18. **`permission` → `access`.** Значения: `owner`, `host`, `everyone`.
19. **`config` → `settings`.** Настройки режима.
20. **`request` → `creation`.** Переменная называется по объекту:
    `marker_creation`, `result_creation`.
21. **Тип и экземпляр.** `add_object_type` / `object_types` /
    `ObjectType` — схема и поведение типа; `Object` — экземпляр.

## 0.5. Карта документов

| Файл | Содержание |
| --- | --- |
| [01-manifest.md](01-manifest.md) | `mod.toml`, `requires`, `dependencies`, пакет |
| [02-loading.md](02-loading.md) | discovery, фазы, sandbox, ошибки |
| [03-mod-schema.md](03-mod-schema.md) | `add_object_type`, `add_multiplayer_mode`, dump |
| [04-behavior.md](04-behavior.md) | `mod:start`, ObjectType/MultiplayerMode, драйверы |
| [05-context.md](05-context.md) | `ctx`, core-пространства, события |
| [06-objects.md](06-objects.md) | сетевые объекты, свойства, `visible_to` |
| [07-multiplayer-modes.md](07-multiplayer-modes.md) | lifecycle, access, settings |
| [08-multiplayer.md](08-multiplayer.md) | relay, хеши, артефакты |
| [09-tooling.md](09-tooling.md) | CLI, dump, диагностика, тесты |
| [10-migration.md](10-migration.md) | старые имена и фазы |
| [11-global-api.md](11-global-api.md) | глобальный `vangers` и граница с модами |
| [12-refactoring-checklist.md](12-refactoring-checklist.md) | порядок работ, P0–P3, server-задачи, критерии готовности |
| [appendix-a-naming.md](appendix-a-naming.md) | грамматика имён и словарь |
| [appendix-b-limits-errors.md](appendix-b-limits-errors.md) | лимиты и коды ошибок |
| [appendix-c-legacy-inventory.md](appendix-c-legacy-inventory.md) | legacy-имена и задачи на удаление |
| [examples/turret.md](examples/turret.md) | side-мод с типом объекта и `deploy` |
| [examples/control-point.md](examples/control-point.md) | Lua-режим с результатом |
| [examples/checkpoint-race.md](examples/checkpoint-race.md) | встроенный драйвер |
| [examples/content-only.md](examples/content-only.md) | мод без Lua |

## 0.6. Минимальный пример

`mod.toml`:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = []
```

`main.lua`:

```lua
local mod = ...

function mod:init(mod_schema)
	local turret_type = mod_schema:add_object_type("turret:turret", {
		visible_to = "everyone",
		properties = {
			angle = {
				type = "int",
				min = 0,
				max = 4095,
				required = true,
			},
		},
	})
end

function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")
	turret_type:set_model("BtrEng")
	turret_type:set_scale(2.2)

	turret_type:on_tick(function(ctx, object, dt_ms)
		local angle = object:get("angle")
		object:set("angle", (angle + 8) % 4096)
	end)
end

return mod
```

Полный разбор — в [examples/turret.md](examples/turret.md).

## 0.7. API одним взглядом

| Фаза | Что вызывает автор |
| --- | --- |
| Схема | `mod_schema:add_object_type`, `mod_schema:add_multiplayer_mode` |
| Поведение | `mod:register_object_type`, `ObjectType:set_*`, `ObjectType:on_*`, `mod:register_multiplayer_mode`, `MultiplayerMode:set_*`, `MultiplayerMode:on_*`, `MultiplayerMode:use_*` |
| Runtime | `ctx.log`, `ctx.events`, `ctx.timer`, `ctx.rng`, `ctx.save`, `ctx.content`, `ctx.world`, `ctx.net`, `ctx.multiplayer_mode`, `ctx.input`, `ctx.ui`, `ctx.audio`, `ctx.fx` |
| Объекты | `ctx.net.objects.create/get/find/delete/on`, `Object:get/set/set_view/set_visible_to/delete/on` |
| Режим | `ctx.multiplayer_mode.context/setting/is_host/object_type/show_message/set_compass/set_spawn/finish` |
| Handles | `ObjectType`, `Object`, `ObjectCreation`, `Actor`, `CommandRequest`, `Subscription`, `Timer` |

## 0.8. Частые вопросы

| Вопрос | Где ответ |
| --- | --- |
| Что такое `mod_schema`? | [03-mod-schema.md, 3.1](03-mod-schema.md#31-что-такое-mod_schema) |
| Что такое тип сетевого объекта? | [03-mod-schema.md, 3.2](03-mod-schema.md#32-тип-сетевого-объекта-и-экземпляр) |
| Что такое `visible_to`? | [03-mod-schema.md, visible_to](03-mod-schema.md#visible_to) |
| Что такое `properties`? | [03-mod-schema.md, 3.4](03-mod-schema.md#34-свойства-типа-объекта) |
| Что такое `access`? | [03-mod-schema.md, 3.6](03-mod-schema.md#36-доступ) |
| Что такое `settings`? | [03-mod-schema.md, 3.7](03-mod-schema.md#37-настройки-режима) |
| Где `multiplayer_mode` используется в single-player? | [07-multiplayer-modes.md, 7.4](07-multiplayer-modes.md#74-где-режим-активен) |
| Где описан текущий `vangers`? | [11-global-api.md, 11.11](11-global-api.md#1111-где-описан-текущий-vangers) |

Коротко:

- `mod_schema` — схема объектов и режимов;
- объект — запись, которую видят игроки;
- `properties` — данные объекта;
- `visible_to` — кто видит;
- `access` — кто может менять;
- `settings` — настройки режима.

## 0.9. Критерий готовности

Спецификация считается реализованной, когда:

- `schema = 2` мод загружается одним загрузчиком и не требует
  `content/types.toml` / `content/modes.toml`;
- `vangers mod schema <path>` печатает стабильный dump;
- сервер получает `VANGERS-MODS/2`, `VANGERS-OBJECTS/4` и
  `VANGERS-GAMECONFIG/4` и не читает Lua;
- примеры из `examples/` проходят `vangers mod validate` и
  multiplayer acceptance;
- старые имена из [10-migration.md](10-migration.md) удалены в P3;
  таблица переименований остаётся для миграции существующих модов.
