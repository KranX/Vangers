# Modding and extension guide

Status: current extension surface. The runtime loads trusted Lua modules in
isolated environments and discovers `mods/<name>/mod.toml` manifests; signing
and content definitions are planned and tracked separately in `checklist.md`
(`MOD-04`..`MOD-06`).

Mods can currently add validated item records, rules, events and timers. By
default (`--ext-types=on`), a sealed read-only base type catalog is available
through `vangers.types`, and startup TOML content packs can register new type
metadata. Use `--ext-types=off` (or `VANGERS_EXT_TYPES=off`) for the legacy
catalog-free path and the legacy save byte shape. The C++ driver layer and
bounded Lua behavior hooks are still proposed in
[`extensibility.md`](extensibility.md); rendering, physics, collision, asset
loading and audio playback remain C++.

## 1. What a mod can do today

A mod is a directory of Lua files loaded from the trusted script root through
`vangers.require` or an explicit host manifest. It can:

- add rule modules under `vangers.rules.*` and call them from game or AI code;
- add validated item records through `vangers.data.define_item`;
- query the sealed base catalog through `vangers.types` when ext types are
  enabled (the default);
- subscribe to typed events (`vangers.events`) and register tick timers;
- persist small values through `vangers.save` (only data values, no functions);
- add headless scenarios/tests by extending a harness script;
- use `vangers.api_version` to reject incompatible runtimes.

When ext types are enabled (the default), the sealed base catalog is also
readable:

```lua
assert(vangers.types.sealed() == true)
assert(vangers.types.exists("item", "TEST_GUN"))
local record = vangers.types.get("item", "TEST_GUN")
print(record.name, record.legacy_id, record.runtime_id)
for _, item in ipairs(vangers.types.list("item")) do
    print(item.name, item.source)
end
print(vangers.types.sim_hash(), vangers.types.content_hash())
```

Ext types are on by default. `vangers.types` is a read-only metadata query; it
does not spawn or modify entities.

### Tabutask hooks

The live session exposes the legacy tabutask driver as a bounded Lua hook
registry. Notification handlers observe the base driver; completion conditions
are the only hooks that can resolve a task.

```lua
vangers.tabutask.on("resolve", "base:tabutask/kill", function(task)
	-- task.id, work, work_name, target, status, cycle, luck, param, world
	-- task.real[], task.required[]
	-- task.resolution ("good"/"bad"/nil), task.resolution_value (1/-1/0)
end)

vangers.tabutask.condition("base:tabutask/deliver", function(task)
	return task.real[1] >= task.required[1]
end)

for _, task in ipairs(vangers.tabutask.active()) do
	print(task.id, task.work, task.target)
end
```

Events are `activate`, `resolve`, `erase` and `cycle`; the work may be `*`.
Conditions run for active tasks once per live tick, at most 32 Lua calls per
tick and 64 registered handlers. A `true` condition resolves the task through
the normal GOOD path (item state, luck, town counter). Hook calls are budgeted,
cleared on hot reload, never applied in shadow mode, and registration requires
ext types (on by default; `--ext-types=off` disables them).

It cannot write files, start processes, read wall-clock time, access raw C++
pointers, or draw/play directly. Rendering, input, audio playback, resource IO
and network transport stay in C++.

## 2. Layout

```text
mods/<name>/
  mod.toml          # manifest loaded by ScriptHost::LoadMods
  init.lua          # module entry point (the `entry` field)
  rules/*.lua       # pure decision helpers
  data/*.lua        # read-only content tables
  content/*.toml    # optional startup type packs
  tests/*.lua       # optional authored scenarios
```

`mod.toml` fields:

```toml
name = "example"                 # must match the directory name
entry = "mods/example/init.lua" # path relative to the trusted script root
api = 1                          # optional, defaults to 1
enabled = true                   # optional, defaults to true
depends = ["shared"]             # optional deterministic load order
capabilities = ["content"]       # required to register startup types
content = ["content/types.toml"] # optional startup type packs
```

`capabilities` defaults to the read-only set. The current host grants `content`,
`rules`, `events`, `timers`, `audio`, `object.spawn` and `effect.spawn`;
`object.spawn`/`effect.spawn` are required for a mod object/effect type to be
spawned by live commands. Content packs require the `content` capability.

Packs load in deterministic dependency order: a pack whose dependency is
missing, disabled or failed is skipped with a warning, while unrelated packs
still load.

Startup type packs are loaded by `GameData::LoadContentPacks` before the
registry is sealed. A malformed pack is skipped with a warning and never leaves
partial types behind:

```toml
# content/types.toml
[[objects]]
name = "example:beacon"
version = 1
model = "Bug"              # optional game.lst model; makes the object rendered
driver = "scripted_static"
behavior = "example/beacon"

# Optional replicated state schema. A networked entity of this type declares
# every field it may carry; the relay validates create/update state against the
# sealed schema without interpreting the values as gameplay.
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

# `type` is int, bool or text. `min`/`max` are inclusive limits for int fields
# (the full 64-bit range by default); `max_length` is 1..256 for text fields.
# A `required` field must be present in both create and update state. An
# `opaque` field keeps its declared wire type but its value is not range or
# length checked by the relay. A non-empty schema rejects undeclared state
# fields; types without a schema keep the legacy generic field limits. The
# schema is part of the type content hash and the `VANGERS-ENTITIES/3`
# handshake, so clients must load identical content.

# An object with `model` is rendered through the legacy game.lst object path.
# Without `model` it remains a headless behavior store entry.

[[sensors]]
name = "example:sensor"
radius = 48
height = 96

[[engines]]
name = "example:engine"
radius = 64
height = 128
# Optional rich driver: a data.vot mobile-location name.
model = "vxod10"
mode = "door"              # door | cyclic | elevator
town = "Podish"            # required for elevator: existing escave/spot name
open_time = 2              # seconds
close_time = 2
active_phase = 1           # MobileLocation key phase 0..3
deactive_phase = 0
sound = 4                  # LOCATION_SOUND_* id
lock = 0                   # door lock bits

[[bullets]]
name = "example:rocket"
template = "rocket"        # base bullet family

[[devices]]
name = "example:device"
template = "SomeBaseDevice" # base device.lst name
model = "Bug"               # optional game.lst override for the world proxy
item = "example:tool_item"  # optional data-only [[items]] name
energy = 1                  # energy points spent per active tick
cooldown = 2                # seconds between device_quant hooks
ammo = 20                   # active ticks before device_empty

# `mode = "elevator"` attaches the engine to the existing EnterCenter of
# `town`. The trigger sensor uses the legacy escave/spot touch path, so the
# player teleports through the normal ExternalSensor/ExternalMode transition.
# `close_time` is the teleport/re-enable delay in seconds. The town must belong
# to the current world; other worlds have no loaded EnterCenter.

# A device behavior module may return device_in, device_out, device_active,
# device_deactive, device_quant and device_empty. Each receives the normal
# context plus owner_id, slot, ammo and cooldown. C++ enforces energy/cooldown/
# ammo before device_quant; the module never mutates the inventory directly.

[[effects]]
name = "example:spark"
effect_id = 5              # existing EFF_* particle effect id; optional
behavior = "example/spark" # optional spawn/tick/destroy hooks

[[messages]]
name = "example:warning"
type = 7
lines = [
  { time = 60, color = 175, en = "Example warning", ru = "Пример" },
]

[[passages]]
name = "example:shortcut"
from = "Necross"   # existing or previously declared pack world
to = "Glorx"
x = 1024
y = 1024

[[items]]
name = "example:corn"
type = 500      # stable script/data key
status = 5      # live uvs item status (1..8; 5 = GOODS)
size = 1
count = 2
steeler_full = 4   # reuse an existing actint icon type
steeler_empty = 2
param1 = 7
param2 = 9
shop = "Podish"    # "all", a town name, or omit for not sold
price = 120        # buy price in credits
sell_price = 40    # sell price in credits

[[mechs]]
name = "example:runner"
model = "OxidizeMonk" # existing 3D model reused by the new mech
type = 1              # UVS_CAR_TYPE LIGHT
category = 0          # main; raffa is 1, constructor is 2
price = 1200
sell_price = 400
box = [1, 2, 3, 4]
max_speed = 80
max_armor = 50
max_energy = 60

[[music]]
name = "example:theme"
file = "resource/music/example.ogg"

[[sounds]]
name = "example:beep"
file = "resource/sound/example.wav"

[[worlds]]
name = "example:testworld"
replace = "Necross"   # existing world slot; no new slot is added
x_power = 11
y_power = 14

[[worlds]]
name = "example:newworld"
add = true
template = "Necross"  # copies size and color/light tables
x_power = 9           # optional override
y_power = 12
light = [205, 256, 160]

[[towns]]
name = "example:capital"
replace = "Podish"    # existing escave/spot; position only
x = 1500
y = 15879

[[towns]]
name = "example:newtown"
template = "Podish"   # clone shop/trade/item lists from an existing town
x = 500
y = 600
# world = "Necross"   # optional override; defaults to the template world

[[tabutasks]]
name = "example:visit"
town = "Podish"       # any town with a base tabutask.prm group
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
work = "example:scan" # pack work: example:tabutask_work/scan
cash = 50
items = ["TEST_GUN"]
counts = [1]

[[game_modes]]
name = "example:checkpoint_race"
title = "Checkpoint Race"
version = 1
kind = "checkpoint_race"   # declarative driver kind
checkpoint_role = "checkpoint"
progress_role = "progress"
progress_field = "expected"
win_condition = "chain_complete"
pass_radius = 48
checkpoint_type = "example:checkpoint"
spawn_radius = 400
spawn_ring_slots = 8

[game_modes.compat]
legacy_base = "passembloss" # optional legacy UI/flow adapter

[game_modes.presentation]
checkpoint_model = "Teleport"
label_prefix = ""
checkpoint_scale_percent = 250
start_message = "Grab the checkpoints"

[game_modes.presentation.pass_effect]
sound = "success"       # or "none"
light_radius = 40       # 0 disables the light
light_intensity = 32
deform_count = 5        # 0 disables the deform bursts
deform_radius = 40

[game_modes.presentation.finish]
message = "Race complete"
action = "network_end"  # or "stay"

[[game_modes.fields]]
name = "checkpoints_number"
type = "int"
default = 9

[[game_modes.checkpoints]]
index = 0
x = 0
y = 0

[[game_modes.checkpoints]]
index = 1
x = 300
y = 0

[[game_modes.transitions]]
from = 0
to = 1

[[game_modes.transitions]]
from = 1
to = -1
```

`[[game_modes]]` declares a networked checkpoint race. `kind` selects the C++
driver (`checkpoint_race` and `timed_race` are shipped; `scripted` delegates to
a Lua module), `checkpoint_role` and
`progress_role` become the replicated entity `role` values, `progress_field`
is the state field that stores the expected checkpoint and must be declared in
the checkpoint type's state schema, and `pass_radius` is the world-space pass
distance. `win_condition = "chain_complete"` finishes when the route ends with
`-1`. The optional `[game_modes.compat] legacy_base` adapter selects the
legacy engine flow; it no longer implies the rules.

`[[game_modes.transitions]]` replaces the per-checkpoint `next` chain with an
explicit route. Every declared checkpoint has exactly one `from` edge; `to` is
another checkpoint or `-1` to finish. A route may end before every checkpoint,
and checkpoints outside the route from index 0 stay as world objects but never
become expected. Content without transitions keeps the legacy `next` chain.
Routes are validated for missing targets, duplicate sources and cycles, and
participate in `mode.schema_hash`.

`[game_modes.presentation]` owns the player-facing model, label, scale, start
prompt, pass effect and finish presentation. The pass effect declares the
success sound, a stationary light and the deform burst around the passed
checkpoint; zero counts or radii disable an element. The finish block declares
an optional message and the client transition: `network_end` keeps the
historical network game-over/loading flow, while `stay` leaves the player in
the world. `GameModeRuntime::PollFinish` reports completion once, so the world
layer applies the descriptor without owning race state. All rule and
presentation fields participate in `mode.schema_hash`. Schema 2 mods are
gated on join by the aggregate `mod_schema_hash` instead.

A multi-world mode declares stages instead of top-level checkpoints:

```toml
[[game_modes.stages]]
name = "stage_1"
world = 3

[[game_modes.stages.checkpoints]]
index = 0
x = 0
y = 0

[[game_modes.stages.checkpoints]]
index = 1
x = 300
y = 0

[[game_modes.stages.transitions]]
from = 0
to = 1

[[game_modes.stages.transitions]]
from = 1
to = -1

[[game_modes.stages]]
name = "stage_2"
world = 4

[[game_modes.stages.checkpoints]]
index = 0
x = 0
y = 0

[[game_modes.stages.transitions]]
from = 0
to = -1

[[game_modes.stage_transitions]]
from = "stage_1"
to = "stage_2"
on = "route_complete"
```

Every stage world is explicit. The host creates all stage checkpoints, the
progress entity stores the current `stage`, and a completed route advances to
the next stage. The compass returns the target world; the legacy layer routes
the player through a passage until they arrive. Progress uses owner visibility,
which is cross-world; shared timers use `visibility = "global"`.

`kind = "timed_race"` is a second driver kind. It requires
`time_limit_seconds`, a sealed `timer_type`, `timer_role` and `timer_field`:

```toml
[[game_modes]]
name = "example:timed_race"
kind = "timed_race"
win_condition = "time_expired"
time_limit_seconds = 180
timer_type = "example:race_timer"
timer_role = "timer"
timer_field = "remaining_ms"
checkpoint_type = "example:snake_checkpoint"
```

The host creates one timer entity with `visibility = "global"` and updates its
remaining milliseconds; the mode finishes when the relayed value reaches zero.
The relay stores and forwards the timer but never runs the clock.

`kind = "scripted"` does not add a C++ driver. The mode declares
`win_condition = "scripted"`, owns no checkpoint chain and registers its rules
from Lua:

```lua
vangers.mode.register("example:hot_zone", {
	on_start = function(ctx) end,
	on_host_start = function(ctx) end,
	on_tick = function(ctx) end,
	on_finish = function(ctx) end,
})
```

Durable state belongs in replicated entities created through `vangers.net`;
`vangers.mode.finish`, `set_compass` and `set_spawn` only feed local
presentation. The host runs the hooks; the relay validates and forwards the
entities. See [live.md](../live.md#scripted-game-modes-vangersmode) for the
context fields and host-migration contract.

Data-only item definitions are appended to the live `uvsItemTable` after the
base `.prm` load, so base indices never move. Data-only main/raffa mechs are
inserted at the group boundary before shop distribution and reuse an existing
model through `model`; constructor mechs append to the constructor group so
base constructor ids stay in place. The same definitions are reapplied during
`uniVangLoad` before saved inventories and counters are read, so an ext save
loads with the same pack indices when the pack set is unchanged. The item
`status` field is required for live items; legacy Lua `define_item` records
without `status` remain headless only. Omitted or zero steler fields receive
unused live steler values so they cannot alias base ActInt entries. Music names
resolve through the sealed catalog, and
`vangers.audio.play_music("example:theme")` starts the Ogg file in a live
session. `[[sounds]]` entries add data-only `.wav` effects:
`vangers.audio.play("example:beep")` resolves the name through the sealed
catalog, loads the file once and plays it on the live effect sink, while legacy
effect names keep their built-in playback. `[[effects]]` entries alias a name to
an existing particle effect id and may carry a behavior module;
`vangers.effects.create("effect", "example:spark", ...)` resolves the alias in
the live sink, while `vangers.game.command.spawn_effect` runs the spawn/tick/
destroy hooks for the effect's lifetime. Unknown names keep the explicit
`effect_id` path. `[[messages]]` entries are appended lazily to
`ui/panels/world_messages` after the registry is sealed, so pack messages use
the same type/time/color/en/ru path as the legacy `game.lst` catalog.
`[[worlds]] replace` entries patch the size powers of an existing `worlds.prm`
slot; `[[worlds]] add` entries append a new slot before towns and passages are
linked. New worlds copy the template's color/light tables and start with empty
crypt/location data. Extra-world saves use the wider version-15 town/crypt
arrays; saves without pack worlds keep the version-14 byte shape. New towns in
pack worlds clone the template bunch with independent cycle tables.
`[[towns]]` entries reposition an existing escave or spot by name
without changing its world, kind or trade lists. The live adapter patches the
existing `uvsWorld` slot before towns validate their positions and repositions
the linked town arrays afterwards, so base indices and the legacy fallback stay
unchanged. A world replacement that would make an existing town fall outside
the new bounds is rejected as a pack error. `[[towns]] template` entries add a
new escave/spot before the per-world arrays are linked by cloning the template
shop, trade and item lists; escaves clone the template bunch and new towns have
no task offers of their own yet. A save that already contains the pack town is
not duplicated on load. `[[passages]]` entries add a
passage between two existing or previously declared pack worlds before the
per-world passage arrays are linked; the source position must be inside the
`from` world. `[[tabutasks]]` entries add concrete task offers with town,
target, work, item/flag counts, cash/luck/cycle and priority fields. Offers are
inserted after the matching base `tabutask.prm` town group before `TabuTable` is
built, so base task ids never
move; offers for other towns are currently skipped with a warning. Task items
must exist in the base item table at pack-load time.

The current Phase 2 loader validates names, versions, sections, path traversal,
manifest dependencies/capabilities and duplicate/legacy-id claims. Lua content
packs can use the same pending registry before sealing:

```lua
assert(vangers.content.register({
    objects = { { name = "example:beacon", version = 1 } },
}))
```

The actual scripted drivers and behavior hooks are Phase 4/5 work;
`vangers.types` exposes only metadata.

`ScriptHost::LoadMods("mods")` validates every manifest before executing
anything, then loads enabled mods in dependency order through
`vangers.require`. A module that fails at runtime is cached and reported, while
the remaining mods keep loading.

Set `trusted = true` in `mod.toml` and call
`ScriptHost::SetRequireTrustedMods(true)` to reject untrusted enabled mods.
Cryptographic signing is a separate hardening step; this policy is the
manifest trust gate used during the migration. The multiplayer mod manifest
hashes the actual mod directory (relative file names, sizes and bytes) in
addition to the declared metadata, so changing `init.lua`, a content pack or a
Lua module changes the manifest hash even when the mod name/version stays the
same. Entity type entries also carry their `content_hash` and declared state
schema; the relay validates networked entity state against it. See
`docs/network-mod-architecture-plan.md` for the remaining trust, runtime and Lua
API work.

Until the content pipeline lands, modules are still addressed by dotted name
or the explicit `entry` path from the manifest. Dotted module names map to
rooted `.lua` paths unless a host manifest registered an explicit path.

## 3. Entry point

```lua
local mod = {}

function mod.install()
	if vangers.api_version < 1 then
		return false, "requires API v1"
	end
	vangers.events.on("world.tick", function()
		-- keep callbacks small and deterministic
	end)
	return true
end

return mod
```

Rules should be pure functions with explicit inputs and outputs, not hidden
global state. A mod MUST be safe to execute twice: reloads clear subscriptions
and timers, then re-run files.

## 4. Naming and compatibility

- Prefix every global table with the mod name: `vangers.mods.example`.
- Persist namespaced keys such as `mod.example.enabled`.
- Treat `vangers.data` records as immutable copies.
- Check `vangers.api_version` before using newer helpers.
- Do not replace host modules or write into `vangers.data`.

`ScriptHost::DisableModule` safely removes a loaded module's event
subscriptions and timers, then rejects future requires until `EnableModule`.
A module that fails while loading has its partial registrations removed the
same way, so a broken mod cannot keep firing callbacks. Other modules are not
affected and keep their own subscriptions.

Each module runs in a fresh environment that reads through to the global
table. Assigning a global inside a module stores it in that module's
environment, so modules must share state through `vangers.*` tables or the
value returned by `require`.

## 5. Testing

Run the rule module through the same shadow pattern as built-in code:

1. a pure Lua implementation;
2. a C++ core reference when the rule replaces engine behavior;
3. deterministic inputs covering boundaries and error paths;
4. save/replay tests when the module persists state;
5. `ctest` on both MSYS2 and MSVC/Ninja builds.

## 6. Safety rules

- No `io`, `os`, `package`, `debug`, `require` of arbitrary files or C modules.
- No unbounded loops; the VM has an instruction budget.
- No direct audio/render calls; request effects through the host.
- Keep per-mod data small; `vangers.save` rejects functions and userdata.
- Type packs are startup content: manifests are capped at 256 KiB, content
  files at 16 MiB, packs at 4096 definitions and 64 content/dependency paths.
  Packs over a limit are skipped with a warning and leave no partial types.
- A mod that fails to load must not prevent other modules from loading.
