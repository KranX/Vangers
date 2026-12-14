# Extensible entity types: implementation plan

Status: **Phase 1-2 implemented; Phase 3-4 partial**. `TypeRegistry`, the base
catalog (items, mechs, worlds, towns, passages, bunches, music, effects, sounds, bullets, tabutask work handlers, `game.lst` models) and read-only
`vangers.content.types` are enabled by default and can be disabled with
`--ext-types=off`. C++ TOML content packs
under `mods/<name>/mod.toml` register startup types with dependency ordering,
`capabilities` validation, per-pack rollback and warnings; Lua
`vangers.content.register` can add type sections through `vangers.content.types.register`
before sealing. A deterministic mutation smoke test covers malformed packs;
full hardening fuzzing belongs to `EXT-11`.

Phase 3 is wired for data-only content: items, main/raffa/constructor mechs,
music, sounds, messages, existing-slot world/town replacements and
existing-world passages are applied to the live `uvs` tables with an existing
model, and `uniVangLoad` reapplies them before saved inventories/counters.
New worlds, template-based towns and cloned bunches are implemented; ActInt
compass generation beyond the 13-world map cap remains.

Phase 4 has started headless: `BehaviorHost` registers behavior modules for
canonical object types from sealed `TypeRecord.behavior` metadata and invokes
bounded `spawn`/`tick`/`touch`/`destroy` hooks with isolated Lua errors.
`LuaObjectStore` owns lua instances, assigns monotonic ids, enforces
limits, validates types against the sealed registry, rolls back failed
spawns and saves/loads a transactional `VSO1` snapshot. `LuaObjectRuntime`
is the startup factory binding a sealed catalog to behaviors and the store;
live sessions create one runtime per lua category (object/effect/sensor/
engine/bullet/device) after sealing, tick them, apply
`spawn_object`/`despawn_object`/`spawn_lua`/`despawn_lua` commands and
append the object `VSO1` plus a `VSM1` multi-category snapshot to the live
script save state (effects remain transient). An object type with a `model`
also creates a rendered legacy `Object` through the bounded physical bridge;
sensor/engine/bullet/device physical drivers remain proposed.
See [ADR 0004](../../adr/0004-extensible-type-registry.md).

This plan covers a new capability: adding new *types* of objects, worlds,
towns, mechs, items, effects, music and tabutasks with Lua/TOML, without
rebuilding the C++ game. Rendering, physics, collision, terrain generation,
asset decoding, audio playback, serialization and network transport remain
C++.

It is deliberately separate from `UI-14`, `LEG-07`, `LEG-08` and `MIG-01`.
Those remove the legacy screen DSL; this plan changes the simulation/content
type boundary.

## 1. Decision summary

Add a startup-built, immutable **type registry** plus a C++ **driver layer**.
Lua/TOML defines types, parameters, asset references and optional behavior
hooks. C++ owns the actual simulation and drawing.

The base game keeps its specialized C++ classes. Existing types are wrapped
by the registry; they are not rewritten. Only new types use the generic
lua drivers.

Hard rules:

- Lua never draws a frame, integrates physics, resolves collision, loads a
  file, plays audio directly, or dereferences a C++ pointer.
- Lua callbacks are bounded, deterministic and run on the game thread.
- Type registration happens during startup and the registry is sealed before
  the first world is opened.
- With no mods, the base game must remain 1:1; no base type may be routed
  through a new lua driver.
- Save files and network messages use stable type names, not runtime numeric
  IDs.
- Unknown or missing types fail safely: log, drop the entity or reject the
  command; never crash.

## 2. Scope delta

The current specification deliberately excludes object lifecycle and
serialization (`OUT-06`), physics (`OUT-03`), rendering (`OUT-01`), resource
IO (`OUT-05`) and audio playback (`OUT-04`).

This plan changes `OUT-06` only in a narrow way:

- C++ still owns object pools, object lifetime, the save-file container and
  the network transport.
- Lua may define type metadata and lifecycle *hooks* for registered lua
  types.
- C++ still owns the actual create/destroy/serialize operations.
- Multiplayer remains blocked on `INT-13`; this plan defines the compatibility
  format but does not add transport.

Everything in `OUT-01`, `OUT-02`, `OUT-03`, `OUT-04`, `OUT-05`, `OUT-07` and
`OUT-08` remains C++.

## 3. Current boundary

The closed sets that motivate this work:

| Area | Data today | Closed C++ boundary |
| --- | --- | --- |
| 3D objects, effects, bullets | `game.lst`, map data, model list | C++ classes, `ID_*`, `EffectDispatcher`/`ItemsDispatcher` switches, `MAX_EFFECT_TYPE`, `MAX_ITEMS_OBJECT`, `BULLET_TYPE_ID` |
| Sensors, engines | `location.lst` | `SensorTypeList`, `EngineTypeList`, factory switches and `default: ErrH.Abort` |
| Worlds | `worlds.prm` | `WORLD_MAX=10`, `MAIN_WORLD_MAX=4`, fixed `WorldTable`, `ChainMap`, `switch (CurrentWorld)` |
| Towns/spots/passages | `escaves.prm`, `spots.prm`, `passages.prm`, `bunches.prm` | `escT[0]`, `Pbunch`, special names, `TELEPORT_ESCAVE_ID` |
| Mechs | `car.prm`, `device.lst` | `UVS_CAR_TYPE`, `CAR_COLOR[24]`, `CAR_DEMO[24]`, `SndMotorFileName[7*2]`, type checks |
| Items/devices | `item.prm`, `device.lst` | `UVS_ITEM_TYPE`, three device classes, item-specific switches |
| Music/sound | `.ogg`/`.wav` files | `ST_*`, `EFF_*`, `getTrackPathName` switch, `SndData` table |
| Tabutasks | `tabutask.prm` | `UVS_TABUTASK_WORK`, `UVS_TARGET`, plan switches |
| Messages | `scripts/data/world_messages.lua` | static catalog applied to `aiMessageData` |

The registry must preserve all existing numeric IDs for the base game. New
types receive runtime IDs only after the base catalog is fixed.

## 4. Architecture

```text
legacy .prm/.lst ──> BaseAdapter ─────┐
                                      v
mods/<name>/mod.toml ──> ContentLoader ──> TypeRegistry (sealed)
                                              |
                                              |  type record + runtime id
                                              v
                                     C++ driver factory
                                    /          |          \
                         LuaObject   ScriptedWorld   ScriptedMech
                                    \          |          /
                                     BehaviorHost (Lua)
                                              |
                                     bounded intents
                                              v
                              C++ validation -> simulation/render/audio
```

### 4.1 Type registry

Add `src/script/type_registry.h` / `.cpp`.

```cpp
enum class TypeCategory {
    Object, Effect, Bullet, Sensor, Engine,
    World, Town, Passage, Bunch,
    Mech, Item, Device, Tabutask,
    Music, Sound, Message
};

struct TypeRecord {
    TypeCategory category;
    std::string name;          // "base:mech/OxidizeMonk", "mymod:object/beacon"
    std::string source_mod;    // "base" or mod name
    std::uint32_t runtime_id;  // assigned after sealing
    std::int32_t legacy_id;    // -1 for new types
    std::uint32_t version;
    std::uint64_t sim_hash;
    std::uint64_t content_hash;
    // category-specific definition follows
};
```

The registry provides:

- `Find(category, name)`, `Find(category, runtime_id)`, `List(category)`;
- `LegacyId(category, name)` for base compatibility;
- `Seal()` which assigns deterministic runtime IDs and freezes all maps;
- `SimHash()` and `ContentHash()`;
- validation that names, references and asset keys are unique and resolvable.

Naming policy:

- Base names are `base:<category>/<legacy-name>`; the short legacy name is
  accepted as an alias for compatibility.
- Mod names must be `<mod>:<category>/<name>` and use the namespace from
  `mod.toml`.
- Reserved namespaces: `base`, `vangers`, `system`.
- Names are 1..96 bytes, `[A-Za-z0-9_.:/-]`, no NUL, no path traversal.

Numeric policy:

- Base runtime IDs are the existing legacy IDs/array indices. They never
  change.
- New runtime IDs start at `0x10000` and are assigned by sorted full name, so
  load order does not change the result.
- Runtime IDs are never persisted and never sent over the network.
- Save/network records use `name` plus `version`.

### 4.2 Content loader

Extend the existing `GameData`/`vangers.content` path rather than replacing
it. Add a startup-only loader:

```text
base legacy data
  -> base type records (legacy_id preserved)
mods/<name>/mod.toml
  -> ordered content packs (dependencies, api, version, capabilities)
  -> schema validation
  -> cross-reference validation
  -> TypeRegistry::Seal()
  -> asset preload
  -> publish vangers.content.types
```

Pack rules:

- `mod.toml` schema 2 provides `schema`, `name`, `version`, `api`, `requires`
  and `dependencies`; object types and modes are declared in `main.lua`
  (`mod:init(mod_schema)`), while data-only content files live under
  `content/**/*.toml`.
- Type definitions are Lua tables built through `mod_schema` in `mod:init`;
  content TOML is reserved for data-only definitions.
- Registration is allowed only during startup. `vangers.content.register`
  after `Seal()` returns an error.
- A pack that fails validation disables only its own types. A pack whose
  dependency failed also fails; other packs continue.
- Base legacy loaders remain the source of truth for the base catalog. A
  generated `scripts/data/base_types.lua` is a read-only snapshot used by
  tests and Lua queries, not a second source of data.

Schema 2 object declaration and behavior shape:

```lua
-- mods/example/main.lua
local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("example:beacon", {
		visible_to = "everyone",
		properties = {
			active = { type = "bool" },
		},
	})
end

function mod:start(ctx)
	local beacon = mod:register_object_type("example:beacon")
	beacon:set_model("Bug") -- existing game.lst NameID; omit for a headless object
	beacon:set_height(0)
	beacon:set_scale(1.0)
	beacon:set_label("Beacon")
	beacon:on_create(function(callback_ctx, object) end)
	beacon:on_tick(function(callback_ctx, object, dt_ms) end)
	beacon:on_damage(function(callback_ctx, object, amount, source_id) end)
	beacon:on_destroy(function(callback_ctx, object, reason) end)
end

return mod
```

New model assets (`[[models]]`) remain future work; the current object slice
reuses models already loaded from `game.lst`.

### 4.3 C++ drivers

Add generic drivers next to the existing specialized classes. Base types keep
using their current classes.

| Driver | C++ base | Lua role |
| --- | --- | --- |
| `scripted_static` | `StaticObject`/`Object` | no per-tick behavior required |
| `scripted_ground` | `Object`/`VangerUnit` physics | movement/ability intents only |
| `scripted_projectile` | `BulletObject` | targeting/impact decisions |
| `scripted_effect` | effect classes | parameters/lifetime/visual selection |
| `scripted_sensor` | `SensorDataType` | condition/action decisions |
| `scripted_engine` | `LocationEngine` | trigger/action decisions |
| `scripted_device` | `GunDevice`/`StuffObject` | use/fire/hit hooks |
| `scripted_mech` | `VangerUnit` | no custom physics; optional abilities |
| `scripted_world` | `uvsWorld` + `WorldRules` | world hooks, not terrain |
| `scripted_tabutask` | `uvsTabuTaskType` | condition/progress/completion |

Important: `scripted_mech` does not mean custom physics. It uses the existing
`VangerUnit` integration. New physics drivers are C++ work, not Lua.

Implemented driver seams:

- `ScriptedEngine` (`src/units/scripted_world_object.cpp`) subclasses
  `LocationEngine`, owns a `MobileLocation` clone and reuses `TickDoor`/
  `TickCyclic`; it does not add a parallel animation system.
- Lua devices reuse `StuffObject`/`GunDevice`/`ChangerDevice` and add
  bounded `ScriptedType` rule fields. The legacy `DeviceIn`/`DeviceOut`/
  `DeviceQuant`/`Active`/`Deactive` methods remain the only attachment/use
  path; the script layer receives hook events, not raw pointers.

### 4.4 Behavior host

Add `src/script/behavior_host.h` / `.cpp`.

A behavior module returns a table:

```lua
local beacon = { api = 1 }

function beacon.on_spawn(ctx) end
function beacon.on_tick(ctx) end
function beacon.on_touch(ctx, other) end
function beacon.on_damage(ctx, amount, source) end
function beacon.on_destroy(ctx, reason) end
function beacon.on_save(ctx) return {} end
function beacon.on_load(ctx, state) end

return beacon
```

`ctx` is a capability table, not a game pointer:

- `ctx.self` - read-only snapshot (id, type, position, radius, health, owner);
- `ctx.world` - read-only world/town snapshot;
- `ctx.state` - small persistent table for this instance;
- `ctx.rng` - named deterministic stream;
- `ctx.tick` - integer script tick;
- `ctx.log(message)`;
- `ctx.set_animation(name)`;
- `ctx.emit_effect(name_or_id, x, y, power)`;
- `ctx.play_sound(name, distance)`;
- `ctx.command.move(x, y)`, `fire(slot)`, `destroy(reason)`, `spawn(...)`.

Rules:

- Callbacks run only for `scripted_*` types. Base types never enter Lua.
- Each callback has an instruction budget and a wall-clock guard. Exceeding
  it disables the behavior instance and logs once; the entity stays alive with
  static behavior.
- Lua errors are isolated per instance/type. One broken mod cannot stop the
  world tick or other mods.
- No coroutines/yield across engine frames.
- No direct access to `Pitem`, `Pmechos`, `WorldTable` or any raw pointer.
- Behavior state is serialized through the C++ entity record, not through
  arbitrary Lua globals.

### 4.5 Asset registry

Add an asset-key layer separate from type definitions:

- model keys (`ModelD`/`Object::load`), animation clip names, scale;
- item/mech sprite keys;
- music tracks (`.ogg`);
- sound effects (`.wav`);
- palettes and sky/terrain references.

`ContentLoader` validates that every referenced key exists and resolves to a
path under the allowed resource roots. Lua never receives a filesystem path
that it can open.

New asset *formats* remain C++ work. This plan only adds data-driven
references to formats the engine already loads.

### 4.6 Persistence and network

Save records must be self-describing:

```text
save header:
  registry_version
  sim_hash
  mods = [{name, version, sim_hash}]
entity record:
  type_name
  type_version
  state
  position/velocity/owner...
```

Rules:

- `sim_hash` covers only fields that affect simulation (physics, stats,
  damage, world topology, spawn rules). UI-only fields are excluded.
- `content_hash` covers the full registry and is used for diagnostics.
- On load, resolve `type_name`. If missing, drop the entity/record with a
  warning; do not crash.
- If `type_version` differs, run the type's migration callback or use
  defaults.
- Network handshake sends `sim_hash` and the mod list. A server without the
  mod rejects the client; a client without the mod rejects the server.
- Game configuration and game-mode parameters are registry records too: typed,
  versioned and hashed like object types, not the fixed `ServerData` union.
  See the [multiplayer network plan, item 8](../../../multiplayer-network-refactor-plan.md).
- Transport and server authority remain `INT-13`; this plan only defines the
  registry/hash contract and tests it locally.

### 4.7 Legacy width and capacity limits

The registry must not hide existing narrow fields. Audit and fix them before
allowing large dynamic counts:

- `ModelDispatcher::ActiveModel(char id)` currently limits model indices to a
  signed byte. Widen it to `std::uint32_t` and keep the base 0..91 values
  unchanged.
- Several legacy network/save paths write item/effect IDs as `uchar` or
  `short` (for example `NETWORK_OUT_STREAM < (uchar)ActIntBuffer.type`).
  Either keep new type IDs inside those widths or bump the save/network format
  with an explicit version. Do not silently truncate.
- `CAR_COLOR[24]`, `CAR_DEMO[24]`, `SndMotorFileName[7*2]` and similar arrays
  become definition fields; base values are copied, not recomputed.
- `MAX_*` storage arrays become dynamic only for new types. Base storage
  sizes and iteration order stay unchanged.
- Any `char`/`short` type identifier in a save or packet is a compatibility
  audit item; add it to the Phase 0 inventory.

## 5. Type model by category

### 5.1 Objects, effects, bullets, sensors, engines

`ObjectDefinition`:

```text
name, driver, model, behavior,
collision (none|sphere|box), radius/box,
physics (static|ground|air|projectile),
mass, drag, bounce, lifetime,
render (animation, scale, shadow, palette),
network (replicated, owner-only, local),
spawn/despawn rules, sound/effect refs
```

`EffectDefinition`:

```text
name, driver (explosion|particle|deform|fireball|lua),
frames, palette, sound, lifetime, scale, behavior
```

`BulletDefinition`:

```text
name, driver (ballistic|laser|homing|lua),
show_id/show_type, power, speed, lifetime, radius,
crater, target mode, behavior
```

`SensorDefinition` / `EngineDefinition`:

```text
name, driver, shape/radius, active/deactive times,
target refs, condition, action, links, sound, behavior
```

Base adapters:

- `ObjectDefinition` entries wrap `game.lst` models and `location.lst`
  engines/sensors; legacy IDs are preserved.
- `EffectDispatcher`/`ItemsDispatcher` keep existing cases. Add a `default`
  path that resolves a dynamic type and creates `ScriptedEffect`/
  `LuaObject`/`ScriptedBullet`.
- `SensorTypeList`/`EngineTypeList` keep base values. New values resolve
  through the registry and the generic driver.
- A lua object type with a `model` is instantiated as a legacy `Object`
  in the current world; the model name resolves through `game.lst`/`ModelD`.
  A model-less object keeps the headless behavior store only. Save/load
  respawns physical objects in the current world.
- Sensor types spawn a legacy `SensorDataType` touch volume with
  `radius`/`height`; touch is routed to the headless behavior store.
- Engine types without a `model` keep the same touch-volume driver. An engine
  with `model` (a mobile-location `.vot` name) creates a `ScriptedEngine:
  LocationEngine` in `LocationData`: the model is cloned/loaded into `MLTable`,
  animated between `active_phase`/`deactive_phase`, and driven by the legacy
  `TickDoor`/`TickCyclic` state machines. `mode` is `door` (open on touch) or
  `cyclic` (timed loop); `open_time`/`close_time` are seconds; `sound`/`lock`
  map to the legacy location sound and door lock bits. Engine mode/timer/touch
  state is stored in the live save (`VPH1`/`VSE1`) and re-applied after the
  physical driver is recreated. An elevator engine with `town` attaches to the
  existing town `EnterCenter` and reuses the legacy escave/spot
  `ExternalSensor`/`ExternalMode` teleport path instead of a parallel one.
- Bullet types with `template` spawn a legacy `BulletObject` using that base
  bullet family.
- Device types with `template` spawn a dropped legacy `StuffObject` from that
  base device. A device with `item` (a data-only `[[items]]` name) also gets a
  lua item prototype: `uvsDeviceType` is the appended item index, so the
  inventory save keeps the lua identity. `energy`/`cooldown`/`ammo` are
  enforced per active tick before the `device_quant` hook. Attach/detach
  (`device_in`/`device_out`), slot active/deactive
  (`device_active`/`device_deactive`) and `device_empty` are routed to the
  behavior module; the legacy `DeviceIn`/`DeviceOut`/`DeviceQuant`/`Active`/
  `Deactive` calls remain the C++ seams. Data-only items may also enter the
  legacy shop `Pitem` list with `shop`, `price` and `sell_price`, so the
  existing shop UI/price arrays remain the presentation layer.
- `MAX_EFFECT_TYPE`/`MAX_ITEMS_OBJECT` become dynamic counts for new types;
  base storage sizes remain unchanged for the base catalog.

### 5.2 Worlds, towns, passages, bunches

`WorldDefinition`:

```text
name, size_power_x, size_power_y,
terrain_generator (base|cpp-plugin-id), terrain_params,
palette, sky, music, ambient_music,
main_town, compass targets,
passages, side_world flag,
world_rules (base|lua),
spawn rules, hazard flags
```

`TownDefinition`:

```text
name, world, kind (escave|spot), x, y,
main (exactly one per world), bunch,
shop/trade refs, quest refs, music, palette,
teleport/special flags
```

`PassageDefinition`:

```text
name, from_world, to_world, x, y, output, locked, rules
```

`BunchDefinition`:

```text
name, town, bios, cycles, stage data, output world
```

Base adapters:

- `worlds.prm`, `escaves.prm`, `spots.prm`, `passages.prm`, `bunches.prm`
  populate the base records. Numeric indices stay stable.
- `WorldTable` becomes a dynamic vector/map; `CurrentWorld` remains an index
  for base compatibility. `WORLD_MAX`/`MAIN_WORLD_MAX` become data fields for
  the base pack, not compile-time limits.
- `escT[0]` is replaced by `world.main_town`; base data sets it to the current
  first town, preserving behavior.
- `ChainMap` becomes a passage graph derived from data. The base graph must
  reproduce the current 4x4 topology exactly.
- Preserve separate counts for "random main worlds" (currently `RND(3)`) and
  "chain array size" (`MAIN_WORLD_MAX=4`). Do not change base RNG call order.
- `switch (CurrentWorld)` blocks in `hobj.cpp`, `moveland.cpp`, `sensor.cpp`,
  `items.cpp`, `mechos.cpp` and `sound.cpp` move to `WorldRules` handlers/data.
  Base handlers are C++ and replicate the exact current branches.
- Terrain generation stays C++. A new world may select the base generator and
  parameters; a custom generator needs a C++ driver.

### 5.3 Mechs

`MechDefinition` extension:

```text
name, category (main|raffa|constructor),
driver (base only for now),
model, color, demo, motor_sound,
price, sell_price, box, stats,
default devices, shop weight, unique flag,
optional ability behavior
```

Base adapters:

- `car.prm` remains the base source; `MAX_MECHOS_*` become counts, not array
  caps.
- `CAR_COLOR[24]`/`CAR_DEMO[24]` become `color`/`demo` fields. Base values
  are copied exactly.
- `SndMotorFileName[7*2]` becomes a `motor_sound` key; base values are copied
  exactly.
- `SetMotorFile` resolves a sound key, not a hard-coded array index.
- New mech types must reuse an existing `UVS_CAR_TYPE` physics driver unless a
  C++ driver is added. Lua may add abilities/quest hooks, not a new integrator.

### 5.4 Items, devices, bullets

`ItemDefinition` extension:

```text
name, legacy_type, class (gun|changer|other|lua),
model, size, count, steeler_full, steeler_empty,
param1/param2, bullet, behavior, shop weight
```

`DeviceDefinition`:

```text
uvs_name, class, model, size, gun_id, behavior
```

Base adapters:

- `item.prm` and `device.lst` populate base records; `UVS_ITEM_TYPE` values
  become `legacy_type` aliases.
- `ItemsDispatcher::Init` keeps the three base classes. Dynamic items resolve
  to `ScriptedDevice`/`LuaObject`.
- `GetItem_as_name` resolves the registry, so mod item names work without
  recompiling.
- `BULLET_TYPE_ID`/`MAX_BULLET_ID` become a `BulletDefinition` registry. Base
  IDs stay stable; new bullet drivers are C++ or `scripted_projectile`.
- Shop/trade/price code uses names and definitions, not enum-only switches.

### 5.5 Tabutasks

`TabutaskDefinition`:

```text
name, target kind/name, work handler,
items/counts, world, priority, reward,
activate/erase/cycle behavior refs
```

Base adapters:

- `tabutask.prm` populates base records; `UVS_TABUTASK_WORK`/`UVS_TARGET`
  remain legacy aliases.
- `PrmTargetWorkName` becomes a work-name registry; `core/tabutask_names.h`
  publishes the base work and target names used by hook contexts.
- Live hooks: `vangers.tabutask.on(event, work, fn)` receives activate,
  resolve, erase and cycle notifications from the legacy driver through a
  bounded next-tick queue. `vangers.tabutask.condition(work, fn)` is evaluated
  for active tasks once per live tick with a fixed call cap; a true result
  routes through the same GOOD path (`uvsChangeTabuTask`, town counter, OK
  status). Hook calls use `ScriptEngine::CallWithBudget`, are cleared on hot
  reload and never apply in shadow mode.
- `activateVANGER`, `Erase`, `checkCycleEvent` keep the current C++ resolution
  and notify the registry instead of switching behavior.
- `[[tabutasks]]` concrete offers are inserted directly after the matching
  base `tabutask.prm` town group before `TabuTable` is built. Later towns shift
  their ids by the inserted count, so base task ids never move and any existing
  task town can receive offers. Town, world, target/work, item/flag and race
  fields are validated. A pack may define custom works as
  `<pack>:tabutask_work/<name>`; they receive deterministic ids after the base
  range and are driven by Lua notification/condition hooks.
- RNG call order in base handlers must remain identical.

### 5.6 Music, sound, messages

`MusicDefinition`:

```text
name, file, loop, default_volume, duration, base_alias
```

`SoundDefinition`:

```text
name, file, channel, priority, flags, base_alias
```

- Base `ST_*` and `EFF_*` values become aliases in the base pack.
- `getTrackPathName` becomes a registry lookup; `StartWTRACK` uses
  `world.music`/`world.ambient_music` instead of `ST_FOSTRAL + w_id`.
- `SndData` becomes a registry-backed table; `LivePlayEffect` resolves names
  from the registry instead of a nine-name chain.
- `vangers.audio.play_music(name)` and `vangers.audio.play(name, distance)`
  become validated intents; playback remains C++.
- World messages keep the static catalog; an optional `MessageDefinition`
  registry can be added later. Arbitrary `world_message.show` remains out of
  scope until explicitly requested.

## 6. Lua/TOML API

### 6.1 Read-only type queries

```lua
local beacon = vangers.content.types.get("object", "example:beacon")
local objects = vangers.content.types.list("object")
local ok = vangers.content.types.exists("music", "example:theme")
local hash = vangers.content.types.sim_hash()
```

`vangers.content.types` is read-only. Records are copies, not live C++ structures.

### 6.2 Registration

Registration is startup-only and goes through content packs:

```lua
local pack = {
    objects = {
        {
            name = "example:beacon",
            driver = "scripted_static",
            model = "Bug",
            behavior = "example/beacon",
            radius = 24,
            collision = "sphere",
        },
    },
}
assert(vangers.content.register(pack))
```

`vangers.content.register` validates, checks references, and registers into
the pending registry. It fails after `Seal()`. `vangers.content.data.define_item`
remains as a compatibility alias for item-only mods.

### 6.3 Behavior callbacks

```lua
local beacon = { api = 1 }

function beacon.on_spawn(ctx)
    ctx.state.phase = 0
end

function beacon.on_tick(ctx)
    ctx.state.phase = (ctx.state.phase + 1) % 4
    ctx.set_animation("idle_" .. ctx.state.phase)
    if ctx.self.distance_to_player < 100 then
        ctx.play_sound("example:beep", 64)
    end
end

function beacon.on_touch(ctx, other)
    ctx.command.destroy("touched")
end

return beacon
```

### 6.4 Commands and capabilities

New commands are validated against the sealed registry:

```lua
local handle, err = vangers.world.command.spawn("example:beacon", {
    x = 1024, y = 2048, z = 0,
    owner = actor_id,
    params = { mode = "patrol" },
})

vangers.world.command.despawn(handle)
vangers.world.command.play_music("example:theme")
vangers.world.command.play_sound("example:beep", x, y)
```

Schema 2 `mod.toml` capabilities (`requires`):

```toml
requires = ["content", "spawn", "audio"]
```

- `content` allows content/type loading.
- `spawn` allows spawn/despawn commands (schema 2 `ctx` uses `net.*`,
  `world.*` and other host namespaces gated by `requires`).
- `audio` allows music/sound intents.
- Default is read-only: inspect types, do not register or spawn.
- A server may grant fewer capabilities than a local game.

## 7. Runtime integration

### 7.1 Startup order

1. Load base legacy data and build base records.
2. Load `mods/*/mod.toml` in dependency order.
3. Load/validate content packs.
4. Resolve cross-references and asset keys.
5. Seal the registry and compute hashes.
6. Preload models, palettes, music and sounds.
7. Publish `vangers.content.types`.
8. Load behavior modules.
9. Open the base or selected world.
10. Start gameplay scripts; no more type registration.

### 7.2 Live bridge

`LiveScriptSession` owns the registry and passes it to the live adapters.
`src/uvs/live_bridge.cpp` resolves spawn/despawn/music/sound commands and
maps lua handles to `GeneralObject` instances.

`src/uvs/live_commands.cpp` gains only validated high-level commands. It must
not expose raw object pointers or arbitrary memory writes.

### 7.3 Headless

`HeadlessWorld` uses the same registry and definitions. It creates
`LuaObject`/`ScriptedWorld` equivalents and runs the same behavior host
with the same deterministic RNG. This is the primary test bed before live
integration.

### 7.4 Base fallback

Every dispatcher keeps its base cases and adds a dynamic fallback:

```cpp
switch (legacy_id) {
case EFF_EXPLOSION01: ... break;
// existing cases unchanged
default:
    return CreateDynamicEffect(type_record, params);
}
```

If the registry is off or the type is base, behavior is byte-identical to the
current code.

### 7.5 Hot reload

- Behavior modules may hot reload if their `api` and callback signature match.
- Type definitions are sealed; changing a definition requires a world restart
  or a new session.
- On behavior reload failure, existing instances keep their last valid
  behavior or fall back to static behavior; log once.
- Registry reload must not renumber base IDs or change `sim_hash` silently.

### 7.6 Error policy

- Invalid pack: reject the pack, keep base and other packs.
- Invalid type reference: reject the pack at validation.
- Missing behavior module: type loads as static, log a warning.
- Runtime Lua error: disable that behavior instance, log once, keep entity.
- Missing type on load: drop entity/record, log; no crash.
- Hash mismatch: reject network join or warn on local save load.

## 8. Compatibility and migration

### 8.1 Base catalog

- Wrap legacy data first. Do not rewrite `.prm`/`game.lst` in the same phase.
- Preserve all base numeric IDs and array order.
- Generate a read-only `scripts/data/base_types.lua` snapshot from the C++
  registry for tests and Lua queries.
- Add a test that compares the snapshot to the legacy arrays and fails on any
  drift.

### 8.2 Feature flags

Add `--ext-types=off|shadow|on` (or equivalent config):

- `off`: base only; current behavior; no content registration.
- `shadow`: load/validate types, record spawn/command intents, do not mutate
  the world; useful for mod validation and network checks.
- `on`: apply.

Default is `off` until Phase 9 acceptance; then `on` for single-player.

### 8.3 Save migration

- Add a save header with `registry_version`, `sim_hash` and mod list.
- Keep old saves loadable with the base registry.
- A save with a missing mod drops lua objects with warnings, not the
  whole save.
- A save with a changed `sim_hash` attempts type-version migrations; if that
  fails, refuse to load in strict mode.
- Implementation: `VSO2` lua rows carry the type version; `VSO1` rows
  load as version 0. Full-game loads enable recovery mode: a catalog or
  pack-list mismatch is reported, unknown lua objects are dropped, and a
  type-version change is accepted with a warning. `LoadScriptState` stays
  strict by default for tests and explicit callers. The network handshake is
  still deferred with the transport work.

### 8.4 Network

- Base protocol remains unchanged.
- `sim_hash` and mod names/versions are exchanged at join time when `INT-13`
  is unblocked.
- A server must have the same simulation types; UI-only mods may differ.
- Server-side behavior must run the same deterministic Lua; `mlua` binding is
  part of `INT-13`, not this plan.
- Local tests simulate the handshake; no transport work here.

## 9. Performance, security and determinism

### 9.1 Performance

- Base types never run Lua callbacks.
- Lua types are enabled by default and capped (start with 128 lua
  entities per world; tune after profiling).
- Per-callback instruction budget and a per-tick global budget (for example
  2% of frame time). Over-budget behavior is disabled with a log.
- `on_tick` may be throttled by definition (`tick_every = N`), but the tick
  sequence must be deterministic.
- Avoid per-tick table allocations in the behavior host; cache snapshots.
- Benchmark scenes: 1000 objects, 100 lua; compare p99 and memory before
  enabling by default.
- Existing `script_perf_gate` remains mandatory.

### 9.2 Security

- Mods do not carry a `trusted` manifest field (trust is host/server policy); signing remains
  `MOD-06`.
- Registration only at startup; no runtime type injection.
- Asset paths are resolved by C++ and restricted to resource roots.
- No `io`, `os`, `package`, `debug` or native modules in the sandbox.
- TOML/Lua pack size/depth limits.
- Fuzz malformed packs, duplicate names, cyclic dependencies, bad references
  and oversized values.
- Spawn/despawn commands require the `object.spawn` capability and, in
  multiplayer, server approval.

### 9.3 Determinism

- Base numeric IDs fixed; dynamic runtime IDs assigned by sorted name.
- Names in save/network; runtime IDs only in memory.
- Behavior callbacks ordered by stable entity handle, not hash-map order.
- Named RNG streams per type/entity; `math.random` remains disabled.
- Tick-based timers; no wall clock.
- `sim_hash` in replay metadata and desync checks.

## 10. Testing and acceptance

### 10.1 Unit and integration tests

- `script_type_registry`: base IDs, names, duplicate rejection, sealing,
  deterministic IDs, hashes.
- `script_content_schema`: every category, missing/extra fields, bad refs,
  cyclic dependencies, path traversal, oversized packs.
- `script_lua_object`: spawn/tick/touch/damage/destroy, save/load,
  behavior error isolation, instruction budget.
- `script_scripted_world`: new world, main town, passages, compass, music,
  palette, travel.
- `script_scripted_mech`: new mech stats/model/motor sound/shop entry.
- `script_scripted_item`: new gun/device, fire/use, bullet.
- `script_scripted_effect`: new effect/deform/crater.
- `script_scripted_sensor_engine`: trigger/door/passage.
- `script_tabutask_types`: custom work handler, accept/progress/complete/fail.
- `script_music_sound_registry`: new track, new sound, volume, world music.
- `script_type_save`: missing mod, changed version, hash mismatch.
- `script_type_network`: local handshake validation, unknown type rejection.
- `script_perf_types`: 1000 objects/100 lua p99 budget.

### 10.2 Base parity gates

- Existing MSYS2 and MSVC CTest suites stay green.
- Base type snapshot matches legacy arrays.
- Base screenshots/goldens and live UI comparisons unchanged.
- Base replay/state hashes unchanged with `--ext-types=off`.
- No base type is routed through a lua driver.
- `migration_gates` allowlist remains valid.

### 10.3 Mod fixture

Add `tests/mods/types_example/` or `mods_types/example` with:

- one model reference;
- one lua static object with behavior;
- one world with palette/music/main town/passage;
- one mech using an existing `UVS_CAR_TYPE`;
- one gun/item with an existing bullet;
- one music track;
- one tabutask with a custom work handler.

The fixture must load in headless and live modes, save/load, and be rejected
by a server registry without it.

## 11. Phases

Estimates are rough for one experienced developer. Parallel work is possible
where dependencies allow.

| Phase | Scope | Depends on | Estimate | Exit gate |
| --- | --- | --- | --- | --- |
| 0 | Audit, ADR, schemas, baseline metrics | - | 1 week | design approved; no code |
| 1 | Type registry + base catalog | 0 | 2 weeks | base snapshot and IDs stable |
| 2 | Content packs, validation, hashing | 1 | 3 weeks | invalid packs fail safely |
| 3 | Data-only types: music/sound/messages, item/mech/world/town/bunch/passage | 2 | 4 weeks | new data works without rebuild; base 1:1 |
| 4 | Lua object core: behavior host, static/ground drivers, spawn/despawn, save | 2 | 5 weeks | mod object spawns/ticks/saves; render/physics C++ |
| 5 | Lua effects, sensors, engines, items, bullets | 4 | 4 weeks | new trigger/door/projectile/device works |
| 6 | Dynamic worlds/topology/compass/main town | 2, 3 | 6 weeks | 11th/new world playable; base parity |
| 7 | Tabutask work/condition registry | 3, 6 | 3 weeks | custom tabutask completes |
| 8 | Save/network type compatibility | 3, 4 | 3 weeks | missing mod/hash mismatch handled |
| 9 | Hardening, docs, mod fixture, perf/security gates | all | 2 weeks | full acceptance |

Total: roughly 33 developer-weeks (about 8 months for one developer; less with
parallel work). The estimates are for planning, not a commitment.

### 11.1 Phase details

**Phase 0 - audit and contract**

- Inventory every closed type list and switch site.
- Decide category names and definition fields.
- Write ADR 0004 (proposed) and this plan.
- Capture baseline: counts, frame time, save size, replay hashes.
- No runtime changes.

**Phase 1 - registry and base catalog**

- Add `src/script/type_registry.*`.
- Add base adapters for items, mechs, worlds, towns, passages, bunches,
  tabutasks, bullets, effects, models, music, sounds.
- Add read-only `vangers.content.types`.
- Generate `scripts/data/base_types.lua`.
- Tests: base snapshot, lookup, duplicate, seal, hash.
- Gate: `--ext-types=off` behavior identical.

**Phase 2 - content pipeline**

- Extend `mod.toml` with capabilities/content packs.
- Add TOML/Lua schema validators and cross-reference checks.
- Add content/`sim` hashes and dependency ordering.
- Add `vangers.content.register` startup-only semantics.
- Fuzz invalid packs.
- Gate: no partial registry on failure; base unaffected.

**Phase 3 - data-only types**

- Music/sound catalogs, world message definitions. Music catalog and live track
  playback are implemented, pack sound effects play live, pack messages are
  appended to the world-message catalog, and base effect names double as the
  base sound catalog.
- Item/mech/world/town/bunch/passage definitions using existing drivers. Items,
  main/raffa/constructor mechs and existing-slot world/town replacements are
  wired live; existing-world passages are wired; bunch and new-world/new-town
  live wiring remains.
- Wire definitions into the live `uvs` loaders, not only the headless
  `GameData`; items, mechs, worlds, towns and passages are applied to the live
  game on both startup and save load.
- Replace base hard-coded catalogs with registry lookups where safe; keep
  legacy fallback for base.
- Add `vangers.audio.play_music`/`play`. `play_music` is implemented; the
  positional `play` alias remains.
- Gate: a mod adds a track, a mech and an item, and replaces a world inside the
  existing slot limit, without a rebuild. Adding an 11th world is Phase 6.

**Phase 4 - lua object core**

- Add `BehaviorHost`. Headless hook registry implemented.
- Add `LuaObject` (static/ground) and factory registration.
- Add spawn/despawn commands and `object.spawn` capability.
- Add save/load and behavior error isolation.
- Headless first, then live.
- Gate: vertical slice with model, tick, touch, destroy, save, sound.

**Phase 5 - lua effects/sensors/engines/items/bullets**

- Add generic drivers and dispatcher `default` branches. Data-only `[[effects]]`
  aliases map sealed names to existing particle ids in the live sink, and a
  category-aware lua store runs effect spawn/tick/destroy hooks under
  `effect.spawn`. Object types with a `model` create a rendered legacy `Object`
  in the current world, project it through the normal sort/draw path, restore it
  on load and remove it on despawn/world close. Sensor/engine types create a
  legacy touch volume, bullet types with `template` create a legacy projectile,
  and device types with `template` create a dropped legacy device.
- Keep base classes and numeric IDs unchanged.
- Add Lua hook tests for trigger, door, projectile, device.
- Gate: new behavior types work; base cases untouched. Rendered objects and
  physical touch/projectile/device proxies are covered; richer engine state
  machines and attachment rules remain.

**Phase 6 - dynamic worlds/towns**

- Replace fixed `WorldTable`/`escT[0]` assumptions with registry-backed
  dynamic structures. Pack passages between existing worlds are inserted before
  the per-world arrays are linked, and `[[towns]] template` additions clone a
  base town before those arrays are linked. `[[worlds]] add` appends pack worlds
  before towns/passages; `WORLD_MAX` is 32 and extra-world saves use version 15
  with the wider town/crypt arrays, while base saves keep version 14 and their
  original byte shape. New worlds copy the template color/light tables and start
  with empty crypt/location data. New towns clone the template bunch with
  independent cycle tables; ActInt compass-map generation beyond the 13-world
  map cap remains.
- Preserve `RND(3)`/`MAIN_WORLD_MAX` base semantics with separate counts.
- Move world-specific `switch` blocks to base rules/data.
- Gate: new world with own towns/passages and cloned bunches works; per-world
  compass beyond the 13-world map cap and per-world music remain.

**Phase 7 - tabutasks**

- Add work-handler registry.
- Publish base work/target names and add bounded Lua notification/condition
  hooks around the legacy driver (`EXT-08` partial).
- Wrap base handlers around existing C++ logic.
- Add Lua custom handler hooks.
- Gate: custom task offer/progress/complete/fail; base tabutasks parity.

**Phase 8 - save/network**

- Add save header/hashes/mod list. Live ext-type saves now append a `VSH1`
  header with catalog hashes and the content-pack list, and a fixed `VSP1`
  footer after the live blob lets the full-game loader reject a mismatch before
  `uniVangLoad`; base saves keep the legacy shape.
- Add unknown-type/missing-mod policy and migrations. A header/footer mismatch
  or missing content pack is rejected before applying script state; legacy
  saves without a footer still use the `VSH1` check. Migrations remain.
- Add local handshake tests; leave transport to `INT-13`.
- Gate: save/load with mods, missing mod, hash mismatch, replay.

**Phase 9 - hardening**

- Fuzz, perf, security review, docs, mod fixture, migration gates. Behavior
  host calls now run under the engine instruction budget; a runaway hook is
  rejected with an error instead of blocking the tick, and an optional
  wall-clock budget covers expensive C-level work. Type-pack startup enforces
  manifest/content file size, pack-directory count, content-list length and
  per-pack definition caps, and the deterministic mutation smoke covers the
  current pack sections and those limits. A seeded manifest/content fuzzer
  checks that rejected packs leave no definitions or types.
- Ext types are on by default for single-player; use `--ext-types=off` to
  restore the legacy catalog-free path.
- Gate: full test suite, p99, base 1:1, docs.

## 12. Risks

| Risk | Impact | Mitigation |
| --- | --- | --- |
| World refactor is invasive (`escT[0]`, fixed arrays, save format) | high | do it after registry/data-only phases; base rules in C++; parity tests per switch |
| Lua behavior hurts frame time | high | bounded lua types, caps, budgets, shadow profiling, C++ fast paths |
| Base behavior drift during switch removal | high | keep base cases and legacy fallback; replay/golden gates; feature flag |
| Save/network compatibility | high | names in persistence, hashes, unknown-type policy, mod list |
| Type name collisions/load order | medium | namespaced names, sorted IDs, seal, duplicate rejection |
| Narrow legacy IDs (`char`/`uchar`/`short`) truncate new types | high | Phase 0 width audit; widen model IDs; version save/network formats; reject out-of-range types |
| Asset path traversal | medium | C++ resolver, allowed roots, validation, fuzz |
| Mod code is untrusted | medium | trusted policy first, signing later, sandbox, capabilities |
| Multiplayer authority | high | design now, implement with `INT-13`; no transport claims |
| New physics/render requests | medium | explicitly C++ drivers; no Lua integrator/draw |

## 13. Definition of done

A mod can add, without rebuilding:

- a new 3D object type with lua behavior, rendered by existing model
  loaders and simulated by C++ physics/collision;
- a new effect, bullet, sensor or engine driver;
- a new world with palette, music, main town, passages and compass;
- a new mech with stats, model, color and motor sound;
- a new item/device/weapon using an existing or lua driver;
- a new music track and sound effect;
- a new tabutask with a custom work handler.

And:

- the base game with no mods passes all existing tests, goldens and replays;
- `--ext-types=off` is byte-identical to current behavior;
- save/load handles missing mods and type version changes;
- a server without a simulation mod rejects the client;
- lua types stay within the performance budget;
- docs (`modding.md`, `host-api.md`, `live-api.md`, `checklist.md`) describe
  the final API.

## 14. Open decisions

Recommended defaults:

1. **Registration timing:** startup only; sealed before world open.
2. **Trust:** trusted mods first; signing later via `MOD-06`.
3. **Base data:** wrap legacy `.prm`/`game.lst` first; migrate to TOML later.
4. **Persistence:** type names and versions, not runtime numeric IDs.
5. **Worlds:** side worlds first; new main-chain worlds after base parity.
6. **Mech behavior:** data-only mechs; abilities via devices/behavior hooks,
   no custom physics.
7. **Missing mod on load:** drop lua records with warnings; strict mode
   for network/server.
8. **Default flag:** `off` until Phase 9; then `on` for single-player.

## 15. Touch map

New code:

| Path | Purpose |
| --- | --- |
| `src/script/type_registry.h/.cpp` | sealed registry, names, IDs, hashes |
| `src/script/content_loader.h/.cpp` | pack/manifest validation and registration |
| `src/script/behavior_host.h/.cpp` | Lua behavior instances, budgets, intents |
| `src/units/scripted_world_object.h/.cpp` | shared Lua object driver |
| `src/units/scripted_effect.h/.cpp` | generic effect driver |
| `src/units/scripted_sensor.h/.cpp` | generic sensor/engine driver |
| `src/units/scripted_item.h/.cpp` | generic item/device/projectile driver |
| `src/uvs/world_rules.h/.cpp` | base and lua world rules |
| `src/uvs/type_runtime.h/.cpp` | live `uvs` adapters for dynamic types |

Modified code:

| Path | Change |
| --- | --- |
| `src/script/game_data.*`, `live_session.*`, `script_host.*` | registry ownership, startup order, capabilities |
| `src/uvs/univang.*` | dynamic world/town/mech/item tables; main-town and passage graph |
| `src/uvs/live_commands.*`, `live_bridge.cpp` | spawn/despawn/music/sound commands and handles |
| `src/units/hobj.*`, `items.*`, `effect.*`, `sensor.*`, `mechos.*` | dynamic dispatcher fallbacks; base cases unchanged |
| `src/sound/music.cpp`, `sound.cpp`, `hsound.h` | music/sound registries and world music |
| `src/road.cpp` | world selection and dynamic world entry |
| `src/CMakeLists.txt`, `tests/CMakeLists.txt` | new sources/tests |
| `tests/migration_gates.cmake` | no new hard-coded type counts / old catalogs |
| `scripts/data/content.lua`, `scripts/live/modules.toml` | pack schema, type modules |
| `docs/scripting/spec/*.md` | API, modding, status |

## 16. Tracking IDs

Tracking rows now live in `checklist.md` section U. `EXT-01` is partial
through the current base catalog; `EXT-02` covers the C++ TOML pack loader;
`EXT-03` covers the read-only query surface. The remaining rows are planned:

| ID | Check | Phase |
| --- | --- | --- |
| EXT-01 | Type registry, stable names/IDs, base catalog | 1 |
| EXT-02 | Content pack schema, validation, hashing | 2 |
| EXT-03 | Read-only `vangers.content.types` in live/headless | 1 |
| EXT-04 | Data-only music/sound/message/item/mech/world/town definitions | 3 |
| EXT-05 | Lua object core and behavior host | 4 |
| EXT-06 | Lua effect/sensor/engine/bullet/device drivers | 5 |
| EXT-07 | Dynamic world/town/passage/bunch runtime | 6 |
| EXT-08 | Tabutask work/condition registry | 7 |
| EXT-09 | Spawn/despawn commands and mod capabilities | 4 |
| EXT-10 | Save/network type hashes, migrations, unknown-type policy | 8 |
| EXT-11 | Performance, determinism and security gates | 9 |
| EXT-12 | Mod fixture, docs and base-parity acceptance | 9 |
