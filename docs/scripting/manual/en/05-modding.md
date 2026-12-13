# 05. Modding: packs, behaviors and scripted types

This chapter is the complete guide to packaging a mod and adding content. It
covers the current implemented surface, including startup TOML packs, Lua
behavior modules and the C++ scripted drivers.

## 1. What a mod can add

A mod is a directory under `<script-root>/mods/<name>/`. It can:

- add Lua rule modules under `vangers.rules.*` or its own namespace;
- subscribe to events and register timers;
- persist small values through `vangers.save`;
- add data-only items and mechs through TOML `[[items]]`/`[[mechs]]`;
- add worlds, towns, passages, tabutasks, messages, music and sounds;
- add new scripted object/effect/sensor/engine/bullet/device types with Lua
  behavior;
- add shop stock and prices for data-only items;
- add UI text/layouts for ported screens;
- add headless scenarios/tests.

It cannot write files, start processes, read wall-clock time, access raw C++
pointers, or draw/play directly. Rendering, input, audio playback, resource IO
and network transport stay in C++.

## 2. Directory layout

```text
scripts/mods/example/
  mod.toml          # manifest
  init.lua          # entry point (the `entry` field)
  rules/*.lua       # pure decision helpers
  data/*.lua        # read-only content tables
  content/*.toml    # startup type packs
  behaviors/*.lua   # behavior modules returned as tables
  tests/*.lua       # optional authored scenarios
```

The directory name must equal `name` in `mod.toml`.

## 3. `mod.toml`

```toml
name = "example"                 # must match the directory name
entry = "mods/example/init.lua" # path relative to the trusted script root
api = 1                          # optional, defaults to 1
enabled = true                   # optional, defaults to true
trusted = true                   # optional, defaults to false
depends = ["shared"]             # optional deterministic load order
capabilities = ["content", "object.spawn", "effect.spawn"]
content = ["content/types.toml"] # optional startup type packs
```

### 3.1 Field reference

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | must match the directory name |
| `entry` | string | yes for Lua mods | module path relative to the script root |
| `api` | integer | no | minimum host API version; defaults to 1 |
| `enabled` | boolean | no | `false` skips the mod; defaults to true |
| `trusted` | boolean | no | manifest trust flag; enforced only when the host requires trusted mods |
| `depends` | array of strings | no | mod names that must load first |
| `capabilities` | array of strings | no | declared capabilities |
| `content` | array of strings | no | TOML content files relative to the mod directory |

Important: the Lua mod loader requires `entry`. A content-only pack still needs a
minimal `entry` file, otherwise `ScriptHost::LoadMods` rejects the mods
directory before the content loader runs. The content loader itself only needs
`name`, `content`, `capabilities` and optional `depends`/`enabled`/`api`.

### 3.2 Capabilities

Known and currently supported:

| Capability | Meaning |
| --- | --- |
| `content` | may load TOML content packs |
| `rules` | may add gameplay rule modules |
| `events` | may subscribe to events |
| `timers` | may register timers |
| `audio` | may request audio |
| `object.spawn` | may spawn mod object/scripted types |
| `effect.spawn` | may spawn mod effects |

`content` is required if `content` is non-empty. `object.spawn`/`effect.spawn`
are checked when a live command spawns a type whose `source_mod` is not `base`.
`rules`/`events`/`timers`/`audio` are declared policy; the sandbox already
allows the underlying APIs.

Unknown capabilities make the content pack invalid. Unsupported capabilities are
also rejected by the current host.

### 3.3 Trust

`trusted` is a manifest policy flag, not a cryptographic signature. It is only
enforced when the host calls `ScriptHost::SetRequireTrustedMods(true)`. The live
game does not require trusted mods by default. Signing is a separate hardening
feature.

### 3.4 Load order

`ScriptHost::LoadMods`:

1. scans `<root>/mods/*` directories sorted by name;
2. parses every `mod.toml` before executing anything;
3. validates names, entries, API versions, enabled flags and dependencies;
4. loads enabled mods in deterministic dependency order through
   `vangers.require`;
5. caches a module that fails and continues with unrelated mods.

`GameData::LoadContentPacks` independently scans the same directories, validates
content manifests and loads packs in dependency order. A pack whose dependency
is missing/disabled/failed is skipped with a warning; unrelated packs continue.
A failed pack leaves no partial types.

## 4. Content packs: full TOML reference

Content files are full TOML parsed by the C++ `toml++` library. Sections are
arrays of tables. The root may contain `api_version`.

```toml
api_version = 1

[[objects]]
# ...
```

Every entry requires a non-empty `name` string. `version` is optional, defaults
to 1 and must be `1..0xffffffff`. `legacy_id` is forbidden for mod types.

A name may be short (`example:beacon`) or canonical
(`example:object/beacon`). The category is taken from the section. If the name
contains `:` but no `/`, the loader expands it to
`<namespace>:<category>/<leaf>`.

### 4.1 `[[objects]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | `1..0xffffffff`, default 1 |
| `behavior` | string | no | safe module name 1..96 bytes |
| `model` | string | no | safe `game.lst` model name 1..64 bytes |

A rendered object needs `model`. Without `model` it remains a headless behavior
store entry. A behavior module is required to spawn either kind.

#### Network state schema

An object type may declare the state schema replicated through
`VANGERS-ENTITIES/3`:

```toml
[[objects.state]]
name = "index"
type = "int"
min = 0
max = 63
required = true

[[objects.state]]
name = "label"
type = "text"
max_length = 32
opaque = true
```

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | field name, 1..96 bytes |
| `type` | string | no | `int`, `bool` or `text`; default `int` |
| `min` | integer | no | inclusive lower bound for `int` |
| `max` | integer | no | inclusive upper bound for `int` |
| `max_length` | integer | no | `1..256` for `text`, default 256 |
| `required` | boolean | no | field must be present in create and update |
| `opaque` | boolean | no | wire type is checked, value is not restricted |

The relay validates create/update state against the schema before storing or
relaying it: a missing required field, wrong type, out-of-range value, too long
text or undeclared field is rejected. An empty schema keeps the previous generic
limits. The schema is part of the type `content_hash`, so clients must load
identical content.

The schema only declares the shape. Multiplayer replication, authority,
visibility and host migration are covered in
[chapter 10](10-multiplayer.md) and the
[network mods reference](../../network-mods.md).

### 4.2 `[[effects]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | default 1 |
| `behavior` | string | no | safe module name |
| `effect_id` | integer | no | existing `EFF_*` id `0..255` |

`effect_id` aliases the type to an existing particle effect. `spawn_effect`
requires a behavior module; a type with only `effect_id` can still be used
through `vangers.fx.request("effect", name, { effect_id = ... })`.

### 4.3 `[[bullets]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | default 1 |
| `behavior` | string | no | safe module name |
| `template` | string | no | existing base bullet name |

`template` selects a real legacy projectile family (for example `rocket`). An
unknown base bullet rejects the pack. `spawn_scripted("bullet", ...)` creates a
projectile aimed at the active player.

### 4.4 `[[sensors]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | default 1 |
| `behavior` | string | no | safe module name |
| `radius` | integer | no | `1..512`, default 32 |
| `height` | integer | no | `1..2048`, default 128 |

A sensor creates a legacy touch volume. Entering or leaving it calls the
behavior `touch` hook with the other object's context.

### 4.5 `[[engines]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | default 1 |
| `behavior` | string | no | safe module name |
| `model` | string | no | mobile-location `.vot` name (data.vot), 1..64 |
| `radius` | integer | no | `1..512`, default 32 |
| `height` | integer | no | `1..2048`, default 128 |
| `mode` | string | no | `door`, `cyclic` or `elevator`; default `door` |
| `town` | string | for elevator | existing escave/spot name, 1..96 |
| `open_time` | integer | no | seconds `0..60`, default 1 |
| `close_time` | integer | no | seconds `0..60`, default 1 |
| `active_phase` | integer | no | `0..3`, default 0 |
| `deactive_phase` | integer | no | `0..3`, default 0 |
| `sound` | integer | no | `0..7`, default 0 |
| `lock` | integer | no | `0..3`, default 0 |

Without `model`, an engine is a plain touch volume: the behavior `touch` hook
fires, but no model animation or door state machine runs. With `model`, a rich
`ScriptedEngine: LocationEngine` is created and animated between
`active_phase` and `deactive_phase`.

`mode = "elevator"` requires `town` and attaches to the existing town
`EnterCenter` in the current world. It creates an `ESCAVE` or `SPOT` trigger
sensor and reuses the legacy `ExternalSensor`/`ExternalMode` teleport path.
`close_time` is the teleport/re-enable delay. The town must be in the current
world and have a loaded enter center; otherwise spawn fails.

### 4.6 `[[devices]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `version` | integer | no | default 1 |
| `behavior` | string | no | safe module name |
| `template` | string | no | existing base device name |
| `model` | string | no | optional `game.lst` model override for the dropped proxy |
| `item` | string | no | data-only `[[items]]` name |
| `energy` | integer | no | `0..1000` per active tick, default 0 |
| `cooldown` | integer | no | seconds `0..60`, default 0 |
| `ammo` | integer | no | `0..1,000,000` active ticks, default 0 |

`template` selects a base device object (`device.lst`). Without `template` the
type is headless. `model` optionally overrides the dropped world proxy with a
`game.lst` model while the base template still supplies the item class, size and
rules. `item` links the device to a data-only item prototype so the inventory
save keeps the scripted identity. Without `item`, the device is physical-only
and may lose its scripted identity after an inventory reload.

`energy` is spent per active tick (`energy << 16` legacy units). `cooldown` is
the minimum delay between `device_quant` hooks. `ammo` is the number of active
ticks before `device_empty`. C++ enforces all three before calling the hook.

### 4.7 `[[items]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | item name, 1..64 bytes |
| `type` | integer | yes | script/data key `0..1,000,000` |
| `status` | integer | yes for live | `1..8` (see below) |
| `size` | integer | no | `0..3`, default 0 |
| `count` | integer | no | `0..1,000,000`, default 0 |
| `steeler_full` | integer | no | `0..1,000,000`; 0 means allocate unused |
| `steeler_empty` | integer | no | `0..1,000,000`; 0 means allocate unused |
| `param1` | integer | no | `-1,000,000..1,000,000` |
| `param2` | integer | no | `-1,000,000..1,000,000` |
| `shop` | string | no | `"all"`, a town name, or omitted |
| `price` | integer | no | buy price in credits, `0..1,000,000` |
| `sell_price` | integer | no | sell price in credits, `0..1,000,000` |

Item status values:

| Value | Meaning |
| --- | --- |
| 1 | artifact |
| 2 | weapon |
| 3 | device |
| 4 | ammo |
| 5 | goods |
| 6 | thing |
| 7 | treasure |
| 8 | mech part |

`type` is a stable script/data key; `status` is the live `uvs` item class. A
TOML item without `status` is rejected by the C++ pack loader. A Lua
`vangers.data.define_item` without `status` remains headless-only.

`steeler_full`/`steeler_empty` reuse existing ActInt icon types. Zero means the
live adapter allocates an unused steler value so it cannot alias a base icon.

`shop = "all"` inserts the item into every shop; a town name inserts it into
that town's shop; omitted means it is not sold. `price`/`sell_price` are written
into the legacy `Price`/`ItemHere` arrays, and the item enters the legacy
`Pitem` list, so the existing shop UI renders it.

GOODS entries are session-local in the live shop and are regenerated on close.
Other statuses persist in the shop's `Pitem` list.

### 4.8 `[[mechs]]`

| Field | Type | Required | Range/meaning |
| --- | --- | --- | --- |
| `name` | string | yes | mech name, 1..64 |
| `model` | string | yes | existing `game.lst` model, 1..64 |
| `type` | integer | yes | `0..5` (legacy car type) |
| `category` | integer | no | `0` main, `1` raffa, `2` constructor; default 0 |
| `price` | integer | no | `0..1,000,000` |
| `sell_price` | integer | no | `0..1,000,000` |
| `box` | array of 4 integers | no | each `0..1,000,000` |
| `max_speed` | integer | no | `-1,000,000..1,000,000` |
| `max_armor` | integer | no | `-1,000,000..1,000,000` |
| `max_energy` | integer | no | `-1,000,000..1,000,000` |
| `delta_energy` | integer | no | `-1,000,000..1,000,000` |
| `drop_energy` | integer | no | `-1,000,000..1,000,000` |
| `drop_time` | integer | no | `-1,000,000..1,000,000` |
| `max_fire` | integer | no | `-1,000,000..1,000,000` |
| `max_water` | integer | no | `-1,000,000..1,000,000` |
| `max_oxigen` | integer | no | `-1,000,000..1,000,000` |
| `max_fly` | integer | no | `-1,000,000..1,000,000` |
| `max_damage` | integer | no | `-1,000,000..1,000,000` |
| `max_teleport` | integer | no | `-1,000,000..1,000,000` |

Main/raffa mechs are inserted at the group boundary before shop distribution;
constructor mechs append to the constructor group. Base indices below the
insertion point stay unchanged. `model` is reused by the legacy renderer; it is
not a new 3D asset.

### 4.9 `[[worlds]]`

There are two forms: replace an existing world or add a new one.

**Replace:**

```toml
[[worlds]]
name = "example:bigger"
replace = "Necross"
x_power = 11
y_power = 14
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `replace` | string | yes | existing world name |
| `x_power` | integer | yes | `1..16` |
| `y_power` | integer | yes | `1..16` |

A replacement patches the existing `worlds.prm` slot. A world replacement that
would make an existing town fall outside the new bounds is rejected.

**Add:**

```toml
[[worlds]]
name = "example:newworld"
add = true
template = "Necross"
x_power = 9
y_power = 12
light = [205, 256, 160]
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name; must use the mod namespace |
| `add` | boolean | yes | `true` |
| `template` | string | no | existing world to copy size/light from |
| `x_power` | integer | without template | `1..16` |
| `y_power` | integer | without template | `1..16` |
| `light` | array of 3 integers | no | each `0..256` |

New worlds append before towns/passages are linked. They copy the template's
color/light tables and start with empty crypt/location data. Extra-world saves
use the wider version-15 arrays. `add` and `replace` are mutually exclusive.

### 4.10 `[[towns]]`

**Replace position:**

```toml
[[towns]]
name = "example:capital"
replace = "Podish"
x = 1500
y = 15879
```

**Add by cloning a template:**

```toml
[[towns]]
name = "example:newtown"
template = "Podish"
x = 500
y = 600
world = "Necross" # optional override
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | type name |
| `replace` | string | one of | existing town name |
| `template` | string | one of | existing town to clone |
| `world` | string | no | existing world; defaults to template world |
| `x` | integer | yes | `0..1,000,000` |
| `y` | integer | yes | `0..1,000,000` |

`replace` only repositions an existing escave/spot; world, kind and trade lists
stay owned by the base definition. `template` adds a new escave/spot by cloning
the template's shop, trade and item lists; escaves clone the template bunch.
New towns have no task offers of their own yet. A save that already contains the
pack town is not duplicated on load.

`replace` and `template` are mutually exclusive. Positions must be inside the
world bounds.

### 4.11 `[[passages]]`

```toml
[[passages]]
name = "example:shortcut"
from = "Necross"
to = "Glorx"
x = 1024
y = 1024
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | passage name |
| `from` | string | yes | source world |
| `to` | string | yes | destination world |
| `x` | integer | yes | `0..1,000,000`, inside the `from` world |
| `y` | integer | yes | `0..1,000,000`, inside the `from` world |

Passages are directed. `replace` is forbidden. The route must not already exist
and the name must be unique. The loader checks the source position against the
`from` world size.

### 4.12 `[[tabutasks]]`

```toml
[[tabutasks]]
name = "example:visit"
town = "Podish"
target = "escave"
target_town = "Podish"
work = "go_out"
cash = 300
luck = 5
cycle = 60
priority = 1

[[tabutasks]]
name = "example:scan"
town = "Podish"
target = "item"
work = "example:scan" # -> example:tabutask_work/scan
cash = 50
items = ["TEST_GUN"]
counts = [1]
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | offer name |
| `town` | string | yes | existing town with a base task group |
| `target` | string | yes | target name |
| `target_town` | string | for `escave`/`spot` | existing town |
| `work` | string | yes | base work name or `mod:tabutask_work/<name>` |
| `world` | string | no | existing world; defaults to the town's world |
| `race_mech` | string | no | existing mech |
| `cash` | integer | no | `0..1,000,000` |
| `luck` | integer | no | `-1000..1000` |
| `cycle` | integer | no | `0..1,000,000` |
| `priority` | integer | no | `0..100` |
| `param` | integer | no | `-1..1,000,000` |
| `race_start` | integer | no | `0..1,000,000` |
| `items` | array of strings | no | up to 16 existing item names |
| `counts` | array of integers | no | up to 16, `0..1,000,000` |
| `flags` | array of integers | no | up to 16, `0..0x7fffffff` |

Target names: `escave`, `spot`, `passage`, `dolly`, `vanger`, `item`,
`fly_farmer`, `beeb`, `grib`, `raffa`, `hive`, `crypt`, `vangers`, `race`,
`whirlpool`, `swamp`, `shield`, `none`.

Base work names: `kill`, `defense`, `go_out`, `deliver`, `deliver_one`,
`go_without_damage`, `go_without_grib`, `go_fly`, `change_cycle`, `shot_any`,
`end_race_raffa`, `end_race`, `end_race_weapon`, `kill_beeb`,
`kill_gold_beeb`, `deliver_or`, `deliver_bad_cirt`, `ark_noy`,
`end_cycle_in_water`, `none`.

For target `vangers`, use `flags`/`counts` instead of `items`/`counts`. For other
targets, `items`/`counts` must have the same length. Offers are inserted after
the matching base `tabutask.prm` town group before `TabuTable` is built, so base
task ids never move. Offers for towns without a base task group are skipped with
a warning. Task items must exist at pack-load time.

### 4.13 `[[music]]`

```toml
[[music]]
name = "example:theme"
file = "resource/music/example.ogg"
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | music name |
| `file` | string | no | relative `.ogg` path |

The file path must be relative, without `..`, backslash or drive prefix, and
must end in `.ogg`. The live sink resolves the name through the sealed catalog
and plays the file. `vangers.audio.play_music("example:theme")`.

### 4.14 `[[sounds]]`

```toml
[[sounds]]
name = "example:beep"
file = "resource/sound/example.wav"
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | sound name (short key) |
| `file` | string | yes | relative `.wav` path |

The file path must be relative and end in `.wav`. `vangers.audio.request(name)`
resolves it through the catalog and plays it on the live effect sink. Legacy
effect names keep their built-in playback.

### 4.15 `[[messages]]`

```toml
[[messages]]
name = "example:warning"
type = 7
lines = [
  { time = 60, color = 175, en = "Example warning", ru = "Пример" },
]
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `name` | string | yes | message name (short key) |
| `type` | integer | yes | `0..1000` |
| `lines` | array of 1..8 tables | yes | message lines |
| `lines[].time` | integer | yes | `0..100000` |
| `lines[].color` | integer | yes | `0..255` |
| `lines[].en` | string | yes | 1..512 bytes |
| `lines[].ru` | string | no | 1..512 bytes |

Messages are appended lazily to `ui/panels/world_messages` after the registry is
sealed, so pack messages use the same type/time/color/en/ru path as the legacy
`game.lst` catalog.

### 4.16 `[[bunches]]`

The loader accepts the `bunches` section as a type category, but there is no
dedicated bunch data parser yet. A `[[bunches]]` entry only registers metadata;
use `[[towns]] template` to clone an existing bunch. Do not expect custom cycle
tables from a `[[bunches]]` entry.

## 5. Lua content registration

Before the registry is sealed, a Lua module may register types and items:

```lua
vangers.require("data/content")

local ok, err = vangers.content.register({
	items = {
		{
			name = "example:corn",
			type = 500,
			status = 5,
			size = 1,
			count = 2,
			steeler_full = 4,
			steeler_empty = 2,
			param1 = 7,
			param2 = 9,
		},
	},
	objects = {
		{ name = "example:beacon", version = 1 },
	},
})
assert(ok, err)
```

Limitations:

- type sections require `vangers.types.register`, so ext types must be enabled
  (the default; `--ext-types=off` disables them);
- `items` also call `vangers.data.define_item`;
- Lua content does not support the full TOML world/town/passage/shop pipeline;
- a failed Lua registration does not roll back earlier entries automatically.

For anything that must participate in shops, worlds, towns, passages or saves,
use a TOML pack.

## 6. Behavior modules

A behavior module is loaded through `vangers.require` and must return a table.
It is registered for one canonical type.

```lua
local behavior = {}

function behavior.spawn(ctx)
	vangers.log("spawn", ctx.id, ctx.type, ctx.name)
end

function behavior.tick(ctx)
	-- runs once per live tick for every instance of this type
end

function behavior.touch(ctx, other)
	-- other.id, other.type, other.name, other.x, other.y, other.z
end

function behavior.destroy(ctx)
	-- called before the instance is removed
end

return behavior
```

### 6.1 Hooks

| Hook | Arguments | When |
| --- | --- | --- |
| `spawn` | `ctx` | after the store accepts a spawn, before it returns an id |
| `tick` | `ctx` | once per live tick for each instance |
| `touch` | `ctx, other` | sensor/engine touch volume enter/leave |
| `destroy` | `ctx` | before removal; errors are reported but removal continues |
| `device_in` | `ctx` | device attached/created |
| `device_out` | `ctx` | device detached/returned to world |
| `device_active` | `ctx` | device activated |
| `device_deactive` | `ctx` | device deactivated |
| `device_quant` | `ctx` | active device tick, after energy/cooldown/ammo checks |
| `device_empty` | `ctx` | device ran out of ammo/energy |

All hooks are optional. A non-function hook value rejects the behavior module at
registration.

### 6.2 Context fields

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | integer | scripted store id |
| `type` | string | canonical type name |
| `name` | string | instance name (currently the type name) |
| `x`, `y`, `z` | integer | world position |
| `tick` | integer | current tick |
| `owner_id` | integer | device owner actor/unit id, otherwise 0 |
| `slot` | integer | device slot, otherwise -1 |
| `ammo` | integer | remaining device ammo |
| `cooldown` | integer | remaining cooldown ticks |

`touch` receives a second context for the other object. The context is a fresh
plain table per call; mutating it does not change the store.

### 6.3 Errors and budgets

- A behavior module must return a table; otherwise registration fails.
- Every hook call is a protected call with the normal instruction budget.
- A hook error is reported to the caller; `destroy` still removes the instance.
- A missing hook is a no-op.
- One invalid/missing behavior module makes the whole category runtime fail to
  initialize, so fix all behavior modules in a category before expecting any
  scripted type of that category to spawn.
- The behavior registry is capped at 64 behaviors.

### 6.4 Behavior module paths

The `behavior` field is a safe module name 1..96 bytes:

- no `..`, leading `/`, backslash or colon;
- resolved through the trusted script root;
- example: `example/beacon` -> `<root>/example/beacon.lua` or
  `<root>/mods/example/behaviors/beacon.lua` if the module path is registered
  that way.

In practice, put behaviors under `mods/<name>/behaviors/` and use a module name
that matches the manifest/`vangers.require` resolution. The simplest layout is
`behavior = "mods/example/behaviors/beacon"` or a dotted name registered by the
mod.

## 7. Scripted drivers in detail

### 7.1 Object

- Type category: `object`.
- Requires a behavior module.
- `model` (optional) is a `game.lst` model name.
- With `model`: a rendered legacy object is created in the current world, using
  the same sort/draw path as dropped items. It is remembered per world and
  reappears when the player returns. A save load places saved objects in the
  world current at load time.
- Without `model`: headless store entry only.
- `spawn_object(type, x, y, z)` creates the store entry and, if possible, the
  physical object. A physical spawn failure rolls back the store entry.
- `despawn_object(id)` removes both.

### 7.2 Effect

- Type category: `effect`.
- Requires a behavior module to use `spawn_effect`.
- `effect_id` (optional) is an existing particle effect id.
- `spawn_effect` creates a transient store entry and, if `effect_id` is set,
  plays the particle at the spawn position.
- Scripted effects are not saved in the live state.
- For a one-shot particle without behavior, use
  `vangers.fx.request("effect", name, { effect_id = ... })`.

### 7.3 Sensor

- Type category: `sensor`.
- Requires a behavior module.
- Creates a legacy `SensorDataType` touch volume with `radius`/`height`.
- Entering/leaving calls `touch(ctx, other)`.
- `spawn_scripted("sensor", type, x, y, z)`.
- Max 64 scripted volumes (sensors + engines) per world/session.

### 7.4 Engine

- Type category: `engine`.
- Requires a behavior module.
- Without `model`: plain touch volume; `touch` fires but no door animation.
- With `model` (a `data.vot` mobile-location name): a real
  `ScriptedEngine: LocationEngine` is created and added to `LocationData`.
  The model is cloned/loaded, placed at the spawn point and animated between
  `active_phase` and `deactive_phase`.
- `mode = "door"`: opens on touch, closes when clear.
- `mode = "cyclic"`: loops with `open_time`/`close_time` seconds.
- `mode = "elevator"`: attaches to the existing town `EnterCenter` in the
  current world, creates an `ESCAVE`/`SPOT` trigger sensor, and uses the legacy
  `ExternalSensor`/`ExternalMode` teleport. `close_time` is the
  teleport/re-enable delay. The town must be in the current world and have a
  loaded enter center.
- `active_phase`/`deactive_phase` are mobile-location key phases `0..3`.
- `sound` is a legacy `LOCATION_SOUND_*` id `0..7`.
- `lock` is door lock bits `0..3`.
- Engine mode/timer/touch state is saved in `VSE1` version 2 and restored after
  a load. Version 1 engine-only saves still load.
- `open_time`/`close_time` are converted to ticks as
  `round(seconds * 30 * GAME_TIME_COEFF)`; 0 becomes 1 tick.
- Elevators are detached before `EnterCenterData`/`MLTable` are released.

### 7.5 Bullet

- Type category: `bullet`.
- Requires a behavior module.
- `template` selects a base bullet family. Without it, the type is headless.
- `spawn_scripted("bullet", type, x, y, z)` creates a real legacy projectile
  aimed at the active player; the headless store owns its lifecycle.
- The physical projectile is removed on despawn/save reset.

### 7.6 Device

- Type category: `device`.
- Requires a behavior module.
- `template` selects a base device object. Without it, headless only.
- `item` links a data-only `[[items]]` record. With it, the device gets a
  scripted item prototype and keeps its scripted type through inventory save/load.
  Without it, the device is physical-only and may lose identity on reload.
- `energy`, `cooldown`, `ammo` are enforced by C++ before `device_quant`.
- Lifecycle:
  - `device_in`: attached/created; clears the store id; resets cooldown/empty;
  - `device_out`: detached/returned; resets cooldown;
  - `device_active`/`device_deactive`: activation toggles;
  - `device_quant`: active tick after cooldown/ammo/energy checks;
  - `device_empty`: ammo exhausted or energy insufficient.
- `drop_item` creates a world device; `attach_device` attaches it; `detach_device`
  returns it; `use_item` consumes supported consumables.

## 8. Save compatibility

### 8.1 Type-aware saves

- Base saves with `--ext-types=off` keep the legacy byte shape.
- Ext saves append `VSH1` with catalog hashes and the loaded content-pack list.
- A fixed `VSP1` footer is appended after the live blob.
- The full-game loader rejects a different catalog or pack set before
  `uniVangLoad` mutates tables.
- Item-adding mods require a save created with the same content packs; a legacy
  save without the type-aware footer is rejected when item mods are loaded.
- Scripted rows use `VSO2` with the type version; `VSO1` is accepted.
- Full-game loads recover unknown entities: unknown types are dropped and type
  version changes are accepted with warnings instead of failing the whole save.
- Physical engine state uses `VPH1` wrapping `VSE1` version 2. Version 1
  engine-only saves remain loadable.

### 8.2 Pack set changes

- A different pack list changes `VSH1`/`VSP1` and is rejected by the preflight.
- A changed type version is accepted in recovery mode with a warning.
- A removed type causes saved scripted entities to be dropped in recovery mode.
- Do not add item types to an existing save and expect old saves to load; create
  a new save with the same pack set.

### 8.3 What is not persisted

- pending commands and results;
- actor ids;
- shop lists;
- movement/travel route records;
- anonymous timers/subscriptions;
- module-local upvalues.

Persist only small values through `vangers.save`; named timers/subscriptions keep
their schedules/metadata.

## 9. Limits and safety

| Limit | Value |
| --- | --- |
| Mod manifest size | 256 KiB |
| Content file size | 16 MiB |
| Definitions per pack | 4096 |
| Content/dependency paths | 64 |
| Mod directories scanned | 256 |
| Manifest string | 64 bytes |
| Behavior registry | 64 types |
| Scripted store per category | 256 objects |
| Scripted volumes | 64 |
| Type name | 96 bytes |
| Type version | 32-bit, at least 1 |
| Mod type `legacy_id` | forbidden |
| Model/template name | 64 bytes, safe characters |
| `behavior` module | 96 bytes, safe relative path |
| Item/mech name | 64 bytes |
| Message lines | 8 per message |
| Tabutask arrays | 16 entries |

Security rules:

- no `io`, `os`, `package`, `debug`, `dofile`, `loadfile`, `load`;
- no arbitrary C modules or bytecode;
- no filesystem/network access from Lua;
- content paths are relative, no `..`, no absolute paths, no backslash/drive;
- a bad pack is skipped with warnings and leaves no partial types;
- a bad mod is cached and does not stop other mods;
- a bad behavior module disables its category runtime;
- validate all names and ranges before shipping;
- test with a fresh save and with the exact pack set.

## 10. Complete example mod

```text
scripts/mods/example/
  mod.toml
  init.lua
  content/types.toml
  behaviors/beacon.lua
  behaviors/door.lua
  behaviors/lift.lua
  behaviors/tool.lua
```

`mod.toml`:

```toml
name = "example"
entry = "mods/example/init.lua"
api = 1
enabled = true
trusted = true
capabilities = ["content", "rules", "events", "timers", "object.spawn", "effect.spawn"]
content = ["content/types.toml"]
```

`init.lua`:

```lua
local mod = {}

function mod.install()
	vangers.events.on("world.tick", function(ev)
		-- cheap observation only
	end)
	return true
end

return mod
```

`content/types.toml`:

```toml
[[objects]]
name = "example:beacon"
version = 1
model = "Bug"
behavior = "mods/example/behaviors/beacon"

[[sensors]]
name = "example:tripwire"
version = 1
radius = 48
height = 96
behavior = "mods/example/behaviors/beacon"

[[engines]]
name = "example:door"
version = 1
model = "vxod10"
mode = "door"
open_time = 2
close_time = 2
active_phase = 1
deactive_phase = 0
behavior = "mods/example/behaviors/door"

[[engines]]
name = "example:lift"
version = 1
mode = "elevator"
town = "Podish"
close_time = 2
behavior = "mods/example/behaviors/lift"

[[items]]
name = "example:tool_item"
type = 700
status = 3
size = 1
count = 1
steeler_full = 4
steeler_empty = 2
shop = "Podish"
price = 250
sell_price = 80

[[devices]]
name = "example:tool"
version = 1
template = "SomeBaseDevice"
item = "example:tool_item"
energy = 1
cooldown = 2
ammo = 20
behavior = "mods/example/behaviors/tool"
```

`behaviors/beacon.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("beacon spawn", ctx.id) end,
	tick = function(ctx) end,
	touch = function(ctx, other)
		vangers.log("beacon touch", ctx.id, other.id)
	end,
	destroy = function(ctx) vangers.log("beacon destroy", ctx.id) end,
}
```

`behaviors/door.lua`:

```lua
return {
	touch = function(ctx, other)
		vangers.log("door touched", ctx.id, other.id)
	end,
	tick = function(ctx) end,
}
```

`behaviors/lift.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("lift spawn", ctx.id) end,
	touch = function(ctx, other) vangers.log("lift trigger", other.id) end,
}
```

`behaviors/tool.lua`:

```lua
return {
	device_in = function(ctx) vangers.log("tool in", ctx.owner_id, ctx.slot) end,
	device_active = function(ctx) vangers.log("tool active") end,
	device_quant = function(ctx)
		vangers.log("tool tick", ctx.ammo, ctx.cooldown)
	end,
	device_empty = function(ctx) vangers.log("tool empty") end,
	device_deactive = function(ctx) vangers.log("tool off") end,
	device_out = function(ctx) vangers.log("tool out") end,
}
```

Spawn the content from a live script:

```lua
local player = vangers.game.player()
assert(player)

vangers.events.on("command.result", function(ev)
	if ev.type == "spawn_object" and ev.applied then
		vangers.log("object id", ev.id)
	end
end)

vangers.game.command.spawn_object("example:beacon", player.x + 100, player.y, 0)
vangers.game.command.spawn_scripted("sensor", "example:tripwire",
	player.x + 200, player.y, 0)
vangers.game.command.spawn_scripted("engine", "example:door",
	player.x + 300, player.y, 0)
vangers.game.command.spawn_scripted("engine", "example:lift",
	player.x, player.y, 0)
vangers.game.command.add_item(player.id, "example:tool_item", 1)
```

Check `vangers.game.command.results()` on the next tick for `applied` and
`error`; the spawned id is in the `command.result` event.

## 11. Testing checklist

1. Launch the game. Scripting and ext types are on by default; make sure a data
   root is detected or configured.
2. Check the log for pack warnings and behavior registration errors.
3. Verify `vangers.types.exists("item", "example:tool_item")`.
4. Spawn each type and read the `id` from the `command.result` event.
5. Walk into the sensor/engine and verify `touch`.
6. Open the shop and verify the item appears with the intended price.
7. Attach/detach/use the device and verify `device_*` logs.
8. Save and load; verify scripted entities, engine state and inventory.
9. Run with `--scripting=shadow` to confirm commands are validated but not
   applied.
10. Remove the pack and confirm the type-aware save is rejected cleanly rather
    than loading a corrupted world.
