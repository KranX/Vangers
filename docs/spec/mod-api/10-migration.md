# 10. Миграция

## 10.1. Принципы

Миграция не ломает существующие моды сразу. Сначала появляются новые
имена и алиасы, потом новые примеры, потом протокол, и только потом
удаляются старые имена.

Три правила:

1. **Один источник истины.** Новый мод описывает схему в `mod:init`,
   а не в TOML.
2. **Alias, не fork.** Старое имя работает через алиас с warning.
3. **Удаление после стабилизации.** Старое удаляется не раньше чем
   через два релиза после появления замены.

## 10.2. Schema 1 и schema 2

| | schema 1 | schema 2 |
| --- | --- | --- |
| `mod.toml` | старые поля | только `schema`, `name`, `version`, `api`, `requires`, `dependencies` |
| Схема | `content/types.toml`, `content/modes.toml` | `mod:init(mod_schema)` |
| Поведение | `mod.types`, `mod.modes`, `vangers.mode.register` | `mod:register_object_type`, `mod:register_multiplayer_mode` |
| `api` | `1` | `2` |
| Статус | удалён в P3 | единственный формат |

Правила:

- `schema = 1` отклоняется (`manifest_bad_schema`) после P3;
- `schema = 2` требует `api = 2`;
- `schema = 2` + `content/types.toml` — ошибка
  `manifest_legacy_mod_schema_file`;
- все моды должны использовать schema 2.

## 10.3. Манифест

| Было | Стало |
| --- | --- |
| `entry = "mods/turret/init.lua"` | `main.lua` по соглашению |
| `capabilities = ["content", "events"]` | `requires = ["content"]`; `events` — core |
| `content = ["content/types.toml"]` | `content/` по соглашению |
| `trusted = true` | серверная/пользовательская политика |
| `title = "..."` | `multiplayer_mode:set_title(...)` |
| `driver = "checkpoint_race"` | `multiplayer_mode:use_checkpoint_race()` |
| `driver = "timed_race"` | `multiplayer_mode:use_timed_race()` |
| `driver = "lua"` | режим без `use_*` |
| `rules = {...}` | сеттеры helper'а или код режима |
| `view = {...}` | сеттеры объекта/режима |
| `config_defaults = {...}` | `multiplayer_mode:set_setting_default(...)` |
| `api = 1` | `api = 2` |
| нет `schema` | `schema = 2` |

Старый манифест:

```toml
name = "turret"
entry = "mods/turret/init.lua"
api = 1
capabilities = ["content", "events"]
content = ["content/types.toml"]
```

Новый:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = []
```

## 10.4. Схема: TOML → Lua

### Тип объекта

Было (`content/types.toml`):

```toml
[[objects]]
name = "turret:turret"
version = 1

[objects.replication]
role = "turret"
visibility = "global"

[[objects.state]]
name = "angle"
type = "int"
min = 0
max = 4095
required = true
```

Стало:

```lua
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
```

`role` больше не нужен: роль — это имя слота в режиме. `visibility`
стало `visible_to`, `state` — `properties`.

### Режим

Было (`content/modes.toml`):

```toml
[[game_modes]]
name = "example:control_point"
version = 1
title = "Control Point"
driver = "lua"
authority = "self"

[[game_modes.authority_rules]]
role = "control_point"
create = "host"
update = "host"
delete = "host"

[[game_modes.fields]]
name = "hold_ms"
type = "int"
min = 1000
max = 600000
default = 30000
```

Стало:

```lua
function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("example:control_point_marker", {
		visible_to = "everyone",
		properties = {
			holder_station = { type = "int", min = 0, max = 255 },
		},
	})

	local mode = mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end

function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)
end
```

`title` и `default` ушли в поведение, `driver` исчез, `authority`
стал `access`, `role` стал слотом.

## 10.5. Поведение

| Было | Стало |
| --- | --- |
| `mod.types["turret:turret"] = {...}` | `mod:register_object_type(...)` + сеттеры |
| `mod.modes["example:snake"] = {...}` | `mod:register_multiplayer_mode(...)` + сеттеры |
| `vangers.mode.register(name, handlers)` | `mod:register_multiplayer_mode(name)` + `on_*` |
| `view = { model = "BtrEng" }` | `turret_type:set_model("BtrEng")` |
| `view = { scale = 2.2 }` | `turret_type:set_scale(2.2)` |
| `behavior = "..."` | `on_create` / `on_tick` / ... |
| `config_defaults = {...}` | `multiplayer_mode:set_setting_default(...)` |
| `driver = "checkpoint_race"` | `multiplayer_mode:use_checkpoint_race()` |
| `rules = { pass_radius = 48 }` | `race:set_pass_radius(48)` |

Пример:

```lua
-- было
mod.types["turret:turret"] = {
	view = { model = "BtrEng", scale = 2.2 },
	on_tick = function(ctx, object) end,
}
```

```lua
-- стало
local turret_type = mod:register_object_type("turret:turret")
turret_type:set_model("BtrEng")
turret_type:set_scale(2.2)
turret_type:on_tick(function(ctx, object, dt_ms) end)
```

## 10.6. API-имена

| Было | Стало |
| --- | --- |
| `vangers.game` | `vangers.world` |
| `vangers.sim` | `vangers.world` |
| `vangers.player` | `vangers.input` |
| `vangers.net.create` | `vangers.net.objects.create` |
| `vangers.net.update` | `object:set` / `object:set_view` |
| `vangers.net.delete` | `object:delete()` |
| `vangers.mode.message` | `vangers.multiplayer_mode.show_message` |
| `vangers.game.command.add_item` | `vangers.world.command.inventory.add` |
| `vangers.game.command.buy` | `vangers.world.command.trade.buy` |
| `vangers.game.command.damage` | `vangers.world.command.combat.damage` |
| `vangers.game.command.spawn_object` | `vangers.world.command.spawn.object` |
| `vangers.game.command.enter_town` | `vangers.world.command.travel.enter_town` |
| `vangers.game.command.results` | `vangers.world.command.get_results` |
| `vangers.api_version` | `vangers.api.version` |
| `vangers.version` | `vangers.api.engine_version` |
| `vangers.require` | `vangers.api.require` |

Термины:

| Было | Стало |
| --- | --- |
| `entity` (запись) | `object` |
| `type` (схема) | `object_type` |
| `Object` (schema handle) | `ObjectType` |
| `state` | `properties` |
| `replication` / `network` | `visible_to` |
| `permission` | `access` |
| `config` (режима) | `settings` |
| `self` (доступ) | `owner` |
| `shared` (доступ) | `everyone` |
| `role` | `slot` |
| `presentation` | `view` |
| `scripted` | `lua` |
| `zone` (пример) | `control_point` |
| `owner` (в записи) | `station_id` |
| `world` (число или строка) | `world_id` / `world_name` |
| `create` → `true` | `create` → `ObjectCreation` |
| `request` (переменная) | `marker_creation` / `result_creation` |
| `revision` от пользователя | revision управляет handle |

## 10.7. Пример: `hot_zone` → `control_point`

Старый пример:

```lua
vangers.mode.register("example:hot_zone", {
	on_start = function(ctx) end,
	on_tick = function(ctx, dt_ms) end,
})
```

Новый:

```lua
function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("example:control_point_marker", {
		visible_to = "everyone",
		properties = {
			holder_station = { type = "int", min = 0, max = 255 },
		},
	})

	local mode = mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end

function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)
	mode:on_start(function(ctx) end)
	mode:on_tick(function(ctx, dt_ms) end)
end
```

Имя `zone` уходит: в примере это control point, а `world_id` — мир,
а не зона.

## 10.8. Фазы

Пошаговый план с задачами, файлами и критериями готовности — в
[12-refactoring-checklist.md](12-refactoring-checklist.md).

### P0 — схема и документация

Без ломающих изменений:

- `vangers.api` с `version`, `engine_version`, `features`, `require`;
- `vangers.mods.<name>`;
- `schema = 2` и строгий парсер;
- `mod:init(mod_schema)` и `mod:start(ctx)` как additive API;
- песочница схемы и компилятор;
- `vangers mod schema <path>`;
- request-handle для `net.create` и `net.rejected` как additive;
- lint на новые имена, старые — в allowlist.

### P1 — пространства и алиасы

- `vangers.world` как единый фасад; `game`/`sim` — алиасы;
- `vangers.content.data/types/packs/text/toml`;
- `vangers.net.objects` и `vangers.net.actions`;
- `vangers.input`; `vangers.player` — алиас;
- `vangers.multiplayer_mode`; `vangers.mode` — алиас;
- `vangers.multiplayer_mode.show_message`;
- `vangers.world.command.*`;
- перевод примеров на `mod:init` / `mod:start`;
- переименование `hot_zone` в `control_point`;
- удаление `types.toml` / `modes.toml` из новых модов;
- `requires` enforcement для schema 2.

### P2 — протокол и схема

- `VANGERS-OBJECTS/4`: `object_type`, `properties`, `visible_to`,
  `OBJECT_REJECTED`, creation/handle semantics;
- `VANGERS-GAMECONFIG/4`: slots, access, settings schema,
  `mod_schema_hash` / `behavior_hash`;
- `VANGERS-MODS/2`: minimal manifest, `requires`, `mod:init` /
  `mod:start`;
- один `ModLoader`; failed-моды не попадают в manifest;
- сервер: `NetworkObject`, `object_rejected`, раздельные хеши.

### P3 — удаление старого

- удалить `vangers.api_version`, `vangers.version`, `vangers.require`;
- удалить `vangers.game` / `vangers.sim`;
- удалить `vangers.core`;
- удалить `vangers.player`;
- удалить `vangers.data.content/text/toml` алиасы;
- удалить `net.create/update/delete`;
- удалить `mode.message`;
- удалить `mod.types` / `mod.modes` и `vangers.mode.register`;
- удалить `vangers.mode` (оставить `vangers.multiplayer_mode`);
- удалить `content/types.toml` / `content/modes.toml` и парсер;
- удалить старый `contract`-алиас и `vangers mod contract`;
- запретить запись в `vangers.*` из модов;
- удалить `replication` / `presentation` / `scripted` / `meta` /
  `authority` / `capabilities` / `entry` / `depends` / `fields` из
  schema 2.

Удаление — не раньше чем через два релиза после P1. Релиз перед удалением
обязан включить `deprecated`-предупреждения для каждого удаляемого имени
(один раз на имя); порядок проверки — в
[13-release-checklist.md](13-release-checklist.md).

## 10.9. Совместимость

- после P3 поддерживается только `schema = 2`; schema 1 и legacy-поля
  отклоняются;
- schema 2 мод не читает `types.toml` / `modes.toml`;
- старые алиасы (`entity`, `state`, `network`, `permission`, `config`,
  `vangers.mode`, `contract`, CLI `vangers mod contract`) удалены в P3;
- `vangers.api_version`, `vangers.version`, `vangers.require`,
  `vangers.game`, `vangers.sim`, `vangers.core`, `vangers.player`,
  `vangers.mode` и старые `vangers.data.*` удалены;
- `deprecated`-механизм сохранён для будущих замен: каждое имя логируется
  один раз на имя и сбрасывается `reset()`;
- `create` возвращает `ObjectCreation`, а не `true` (breaking change P2);
- сервер не читает TOML и Lua ни в одной фазе.

## 10.10. Чек-лист миграции мода

- [ ] `mod.toml` переписан на schema 2.
- [ ] `entry`, `content`, `capabilities`, `trusted` удалены.
- [ ] `requires` содержит только реально используемые capability.
- [ ] `content/types.toml` и `content/modes.toml` удалены.
- [ ] Объекты объявлены через `add_object_type`.
- [ ] Режимы объявлены через `add_multiplayer_mode`.
- [ ] `mod.types` / `mod.modes` заменены на `register_*`.
- [ ] `driver` заменён на `use_*` или убран.
- [ ] `rules` заменены на сеттеры.
- [ ] `view` заменён на сеттеры.
- [ ] `config_defaults` заменены на `set_setting_default`.
- [ ] `create` больше не проверяет `true`.
- [ ] `properties` не содержит `role`, `visible_to`, `team`,
  `multiplayer_mode`, `mode`.
- [ ] `vangers mod validate` проходит.
- [ ] `vangers mod schema` диффится без неожиданностей.
