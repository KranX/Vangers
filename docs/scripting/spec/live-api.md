# Live game API: `vangers.world`

`vangers.world` is the Lua face of the live bridge. It exposes snapshots of the
running `uvsVanger` world and a bounded command queue that applies validated
mutations to the real game state after the script phase.

The bridge is experimental. It is designed for observation, item and mech trade
automation, bunch-stage control and movement orders; it is not yet a full
gameplay replacement.

## 1. Enabling and lifecycle

### 1.1 Modes and environment

Scripting is on by default. The command-line flags select a different mode:

```sh
./vangers                     # default: --scripting=on
./vangers --scripting=shadow
./vangers --scripting=off
```

| Mode | Scripts run | Commands applied |
| --- | --- | --- |
| `off` | no | no; no `vangers.world` table |
| `shadow` | yes, snapshots/events/timers work | no; commands are validated, reported as rejected with a shadow-mode error and never reach the sink |
| `on` | yes | yes |

The equivalent environment variables are:

| Variable | Meaning | Default |
| --- | --- | --- |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow` or `on` | `on` |
| `VANGERS_SCRIPTING_DOMAINS` | comma-separated command/module domains | all |
| `VANGERS_LIVE_SCRIPTING` | legacy switch; any non-empty value means `on` when `VANGERS_SCRIPTING_MODE` is not set | unset |

Command-line flags override the environment. The default mode is `on`; use
`--scripting=off` or `VANGERS_SCRIPTING_MODE=off` when no live session and no
`vangers.world` table are wanted.

#### Command domains

`--script-domain` (or `VANGERS_SCRIPTING_DOMAINS`) gates command categories so
a rollout can enable one domain at a time. An empty list enables every domain.

| Domain | Commands |
| --- | --- |
| `items` | `add_item`, `remove_item`, `drop_item`, `attach_device`, `detach_device`, `use_item`, `fire_weapon`, `reload_weapon`, `set_weapon_mode` |
| `trade` | `buy`, `sell`, `buy_mech`, `sell_mech`, `restock_item`, `assort_item`, `restock_mech`, `set_stage` |
| `movement` | `move`, `enter_town`, `travel`, `teleport` |
| `universe` | `universe_enter_town`, `universe_travel` |
| `resources` | `set_energy`, `set_oxygen` |

A command outside the enabled domains fails at submission with
`script domain is disabled: <name>`; it does not enter the queue.

The same list gates the gameplay modules in `scripts/live/modules.toml`. A
module loads when its optional `domains` list is empty or intersects the
enabled list; an empty list enables every module. Module tags can be broader
than the command table (`ai`, `ui`, `dialogs`, `session`, `player`, `network`),
so `--script-domain=trade` loads only the trade-related module subset while
command validation remains authoritative.

Root variables:

| Variable | Meaning | Default |
| --- | --- | --- |
| `VANGERS_LIVE_SCRIPT_ROOT` | directory containing `live/init.lua` | auto-detected: `scripts` in the working directory, `../../scripts`, or a sibling `scripts` next to the executable |
| `VANGERS_LIVE_DATA_ROOT` | directory containing `.prm` files for `vangers.content.data` | auto-detected from the working directory, `data`, `vangers/bin` or the executable directory |

The explicit environment variables override auto-detection. If a configured or
auto-detected data root is non-empty but loading fails, initialization fails and
the bridge is disabled. It does not run with a partial data set.

### 1.2 Entry point

The bridge loads:

```text
<VANGERS_LIVE_SCRIPT_ROOT>/live/init.lua
<VANGERS_LIVE_SCRIPT_ROOT>/live/modules.toml   (optional)
```

The TOML plan is an ordered list of `vangers.api.require` names with optional
`domains`, `enabled` and a top-level `api_version`. The whole plan is validated
before any module executes. A missing plan keeps the old `live/init.lua`-only
behaviour; a malformed plan disables the bridge; a module that raises is cached
as failed and does not stop the remaining modules.

There is no automatic directory scan. `vangers.api.require` and text manifests are
also available for modules.

If the entry file is missing or fails to load, the bridge logs the error once and disables
itself; gameplay continues unchanged.

`vangers.world.reload()` returns `true` and sets a reload request. At the start
of the next tick the session clears event subscriptions/timers and re-executes
every loaded live file (the entry point plus successfully loaded plan modules).
This boundary avoids re-entering the VM while a script chunk is running. C++
hosts may call `LiveScriptSession::Reload()` directly only when no Lua chunk is
executing. Reloaded modules keep their names/cache from the module loader; new
`require` calls resolve against the same root.

`vangers.world` is registered before `live/init.lua` executes, but the first actor
and shop snapshots are not published until the first live tick. Initialization
code should register events and timers; it should not assume actors already
exist.

The sample entry point is
[`scripts/live/init.lua`](../../../scripts/live/init.lua); the ordered plan is
[`scripts/live/modules.toml`](../../../scripts/live/modules.toml).

### 1.3 Live decisions and intents

`LiveScriptSession::Initialize` installs optional `core::GameplayDecisions`
hooks. The real C++ rule functions call the scalar bridge at
`vangers.live.decisions.*`; a missing function, a Lua error or an unknown
return value falls back to C++ and increments `DecisionFailures()`. The bridge
supports movement/orders, trade prices, AI events, bunch/quests, combat damage,
dialog phrases and the main-menu session decision.

`dgFile::load` consults `core::TextBridge` for legacy `.text` files. The bridge
serves raw blobs from `vangers.content.text` catalogs registered through
`vangers.live.text.add`; a miss uses the original file.

`LiveScriptSession::Tick` drains `vangers.fx`/`vangers.audio` queues into
optional `LiveEffectSink`/`LiveAudioSink` hosts (16 effects and 8 audio
requests per tick; the rest are counted as dropped). Playback remains C++.

At startup the session loads `<script-root>/mods` via `ScriptHost::LoadMods`.
A structural mod error is exposed as `ModError()` and does not abort the game.

### 1.4 Tick source

`uvsLiveScriptingTick(frame)` is called from `GameQuantRTO::Quant` after
`gameQuant()` while the game is running and either not deeply paused or in a
network session. `frame` is used as the script tick. It is a frame counter, not
milliseconds and not a guaranteed fixed rate. A deep pause outside a network
session suspends the call; after resuming, the tick jumps forward. A network
game keeps ticking so read-only scripts still run, but mutation commands are
rejected.

### 1.4 Failure policy

- Initialization failure: log once, disable scripting for the process.
- Event or timer failure during `Tick`: log, destroy the session, disable
  scripting for the process.
- Rejected command: record the result, log at most 20 rejections per process,
  continue the session.
- A duplicate actor id or other snapshot validation failure is a tick failure
  and disables the session.

There is no restart or retry.

## 2. Tick and event model

For each live tick:

```text
collect snapshots from ETail + Gamer
  -> map uvsVanger* to stable uint32 ids
  -> build core::ActorState snapshots
  -> collect the shop snapshot
  -> LiveScriptSession::SetActors / SetShop
  -> UpdateTimers(tick)
  -> pre_tick
  -> entity.tick for each actor id in ascending order
  -> world.tick
  -> post_tick
  -> apply queued commands through the live sink
  -> advance pending multi-world travel routes
  -> publish command results
```

Consequences:

- every callback sees the same snapshot for the tick;
- commands from `pre_tick`, entity events, `world.tick` and `post_tick` are all
  applied only after `post_tick`;
- commands cannot mutate state halfway through event dispatch;
- `vangers.world.tick()` returns the current tick during events;
- `vangers.world.command.results()` during a tick returns the results of the
  previous tick's command application;
- a travel command is applied once, but its route may continue for several
  ticks after the apply phase;
- actor iteration is ascending id order (`std::map<uint32_t, ActorState>`),
  not `ETail` order.

`entity.tick` payloads in the live bridge always have `generation = 1` and
`entity.index` equal to the live actor id. Use `vangers.world.get(id)`.

After the command phase, the live bridge emits `command.result` for each
command and a typed domain event for accepted commands: `trade.bought`,
`trade.sold`, `mech.bought`, `mech.sold`, `shop.item_restocked` or
`shop.mech_restocked`; rejected commands emit `command.rejected`. These carry
the validated command fields plus `applied` and `error`. Payload schemas live
in `scripts/core/events.lua` (`vangers.events.validate`). Events are emitted in
submission order after all commands have applied; callbacks may queue commands,
which run on the next tick.

## 3. Actor snapshots

### 3.1 Collection

The bridge collects every `uvsVanger` in the `ETail` list plus `Gamer` if it is
not already present. Duplicate pointers are removed. Each pointer receives a
monotonic `uint32` id from a process-local counter:

- ids start at `1`;
- an id is not reused after the object disappears (until counter wrap);
- the pointer-to-id and id-to-pointer maps are C++-only;
- ids are process-local and not saved.

`vangers.world.get(id)` returns a fresh table or `nil`.
`vangers.world.actors()` returns a 1-based array in ascending id order.
`vangers.world.find(filter)` filters that array. Supported filter fields are
`kind`, `world`, `town`, `x`/`y`/`radius` (all three together) and `limit`.
Unknown keys, incomplete radius filters and negative limits are errors; results
keep ascending id order. `vangers.world.player()` returns the first actor with
`kind == "player"`, or `nil`.
`vangers.world.neighbors(id, radius)` returns a 1-based array of actor tables in
the same world at Euclidean distance `<= radius`, ordered by distance then id.
The source actor is excluded, and each row carries an extra `distance` field
(`floor(sqrt(dx*dx + dy*dy))`). Unknown sources return `nil`; a negative radius
is an error. This mirrors `vangers.world.neighbors` in the headless harness.
`vangers.world.tick()` returns the current tick.
`vangers.world.state_hash()` returns a 16-character lowercase hex FNV-1a hash of
the tick, actor snapshots, shop snapshot, last command results and the script
engine's saved data and RNG stream states. It is a replay diagnostic, not
gameplay input, and is stable for identical states on every platform. It walks
all actors and serializes `vangers.save`, so call it at checkpoints rather than
from every `entity.tick`.

### 3.2 World graph

`vangers.worlds` is a read-only view of the validated base/pack world catalog:

- `vangers.worlds.list()` returns a 1-based array of `{name, x_power, y_power,
  main_town?}` in catalog order. `main_town` is the first escave in that world.
- `vangers.worlds.main_town(world)` returns the town name or `nil`.
- `vangers.worlds.passages(from?)` returns `{name, from, to, x, y}` rows sorted
  by name; `from` filters by source world.
- `vangers.worlds.route(from, to)` runs a deterministic breadth-first search
  over the passage graph and returns the world-name path, or `nil` when the
  worlds are unknown or disconnected.

The graph is derived from `worlds.prm`, `passages.prm` and the validated pack
replacements/additions. It does not mutate `WorldTable`, the legacy compass or
the save format.

### 3.3 Fields

```lua
local actor = vangers.world.actors()[1] -- or vangers.world.get(id)
-- {
--   id, name, kind, world, town, x, y, angle,
--   armor, max_armor, has_unit,
--   energy, max_energy, oxygen, max_oxygen, volume, max_volume,
--   mech_type, credits, inventory, items
-- }
```

| Field | Type | Source |
| --- | --- | --- |
| `id` | integer | stable live actor id |
| `name` | string | mech type name, or `"vanger"` when no mech is known |
| `kind` | string | `"player"` for `Gamer`, otherwise `"vanger"` |
| `world` | string | current `uvsWorld` name, empty if none |
| `town` | string | current escave/spot name, empty if none |
| `x` | integer | `uvsVanger::pos_x` |
| `y` | integer | `uvsVanger::pos_y` |
| `angle` | integer | live unit facing, `0..4095` (1/4096 turn); `0` without a unit |
| `armor` | integer | current armor from the active unit |
| `max_armor` | integer | maximum armor from the active unit |
| `has_unit` | boolean | whether a live `VangerUnit` exists for this actor |
| `energy` | integer | current energy from the active unit |
| `max_energy` | integer | maximum energy from the active unit |
| `oxygen` | integer | current oxygen resource from the active unit |
| `max_oxygen` | integer | maximum oxygen resource from the active unit |
| `volume` | integer | current cargo volume from the active unit |
| `max_volume` | integer | maximum cargo volume from the active unit |
| `mech_type` | integer | current mech type, `-1` if unknown |
| `credits` | integer | player credits assembled from the ActInt packed counters; `0` for non-player actors |
| `inventory` | table | item name -> instance count |
| `items` | array | `{ name, param1, param2 }` per live item instance |

Details:

- `armor`, energy, oxygen and volume fields come from the
  `ActionDispatcher`/`VangerUnit` that owns the vanger. The bridge scans
  `ActD` once per tick and looks up each actor, rather than scanning it once
  per actor.
- `has_unit` is `false` when the actor has no active unit (for example while
  parked in a town). Current armor/energy/oxygen/volume are `0` in that case;
  maxima may still come from the mech table fallback below.
- `angle` is the live `VangerUnit::Angle` in legacy 1/4096-turn units; it is `0`
  when `has_unit` is false.
- Values are raw legacy integers; armor and energy use the game's fixed-point
  scale, not display units.
- If the unit reports `max_armor == 0`, `max_energy == 0` or `max_oxygen == 0`
  and a mech type is known, those maxima fall back to
  `uvsMechosTable[mech_type]->MaxArmor`, `MaxEnergy` and `MaxOxigen`.
- `mech_type` normally comes from `Pmechos`. While the shop screen is open, the
  player's mech comes from `GGamerMechos` with constructor-type decoding, and
  `lastMechos` is the fallback.
- `credits` is only meaningful for the player. Non-player credits are not part
  of the current bridge.
- Inventory counts count **instances**, not rounds, goods units or stack size.
  Ammo and similar stacks carry their batch size in `param2`.
- Unknown or malformed item types are skipped rather than crashing the bridge.
- `items` preserves per-instance `param1`/`param2`; `inventory` intentionally
  collapses instances to counts.
- While the shop screen is open, the player's inventory and items come from the
  prepared `GGamer` ActInt list, not from `Pitem`. Outside the shop they come
  from `Pitem`.
- Snapshot tables are copies. Mutating `actor.inventory` or `actor.items` does
  not change the game.

## 4. Shop snapshot

```lua
local shop = vangers.world.shop()
-- {
--   open = true,
--   town = "Podish",
--   stage = 2,
--   revision = 3141592653,
--   items = {
--     { name = "RUBBOX", price = 120, sell_price = 45, param1 = 0, param2 = 1,
--       stock = 3 },
--     ...
--   },
--   mechs = {
--     { name = "Sandoll", type = 19, price = 82251, sell_price = 9139,
--       variant = 0, param1 = 0, param2 = 0, current = false,
--       slot = 0, stock = 2 },
--     ...
--   },
--   owned_mechs = {
--     { name = "OxidizeMonk", type = 0, price = 1, sell_price = 1,
--       variant = 0, param1 = 0, param2 = 0, current = true,
--       slot = 0, stock = 1 },
--   },
-- }
```

The shop is considered open when all of the following hold:

- `Gamer` exists;
- `Gamer->Pitem` is null;
- `GGamerMechos` is non-null;
- the current escave/spot has a `Pshop` with `locked != 0`.

When closed, `open` is `false`, `town` is empty and `items`, `mechs` and
`owned_mechs` are empty arrays.

When open:

- `town` is the current escave or spot name;
- `stage` is the current bunch cycle stage for that town (0 when unavailable);
- `items` mirrors the prepared `GItem` ActInt list;
- `mechs` mirrors the prepared shop `GMechos` list;
- `owned_mechs` mirrors the prepared player `GGamerMechos` list; the head entry
  is the current mech and has `current = true`;
- `price` and `sell_price` are the final per-instance/per-mech values already
  computed by the legacy shop (`prepare_list_for_ActInt`), not base `price.prm`
  or `car.prm` values;
- `param1` and `param2` are the prepared instance/mech parameters;
- `stock` on an item or mech entry is the number of prepared entries with that
  name; the list stays per-instance, so the value repeats on each matching entry;
- `slot` is the 0-based position in `items`, `mechs` or `owned_mechs`;
- the list itself remains the transaction source; stock is a read-only count.
- `revision` is a stable 32-bit hash of the stage, item and mech lists. It
  changes whenever a script trade or a manual drag changes the prepared lists,
  so a
  cached snapshot can be checked against it;
- `type` is the raw prepared ActInt mech type. Constructor variants are packed
  as `first_constr + (base << 2) + variant`; `variant` exposes the low two bits
  and the name is the base `car.prm` name;

The shop list is the transaction source for `buy`, `sell`, `restock_item`,
`assort_item`, `buy_mech`, `sell_mech` and `restock_mech`. Every command revalidates the
current prepared lists at apply time
and never uses prices captured in the snapshot, so mixing script trades with
manual dragging cannot duplicate or lose an instance. The exact instance moved
may differ from what the script last saw; re-read the snapshot or compare
`revision` before queueing, and treat a rejected command as authoritative.

## 5. Command API

### 5.1 Functions

```lua
local ok, err = vangers.world.command.add_item(actor_id, item, count)
local ok, err = vangers.world.command.remove_item(actor_id, item, count)
local ok, err = vangers.world.command.drop_item(actor_id, item, count)
local ok, err = vangers.world.command.attach_device(actor_id, item, slot)
local ok, err = vangers.world.command.detach_device(actor_id, item)
local ok, err = vangers.world.command.use_item(actor_id, item)
local ok, err = vangers.world.command.fire_weapon(actor_id, slot)
local ok, err = vangers.world.command.reload_weapon(actor_id, slot)
local ok, err = vangers.world.command.set_weapon_mode(actor_id, slot, mode)
local ok, err = vangers.world.command.buy(actor_id, item, count)
local ok, err = vangers.world.command.sell(actor_id, item, count)
local ok, err = vangers.world.command.restock_item(actor_id, item, count)
local ok, err = vangers.world.command.assort_item(actor_id, item, count)
local ok, err = vangers.world.command.buy_mech(actor_id, mech)
local ok, err = vangers.world.command.sell_mech(actor_id, mech)
local ok, err = vangers.world.command.restock_mech(actor_id, mech, count)
local ok, err = vangers.world.command.set_stage(actor_id, stage)
local ok, err = vangers.world.command.set_energy(actor_id, value)
local ok, err = vangers.world.command.set_oxygen(actor_id, value)
local ok, err = vangers.world.command.move(actor_id, x, y)
local ok, err = vangers.world.command.enter_town(actor_id, town)
local ok, err = vangers.world.command.travel(actor_id, world)
local ok, err = vangers.world.command.universe_enter_town(actor_id, town)
local ok, err = vangers.world.command.universe_travel(actor_id, world)
local ok, err = vangers.world.command.spawn_object(type, x, y, z)
local ok, err = vangers.world.command.despawn_object(id)
local ok, err = vangers.world.command.spawn_effect(type, x, y, z)
local ok, err = vangers.world.command.despawn_effect(id)
local ok, err = vangers.world.command.spawn_lua(category, type, x, y, z)
local ok, err = vangers.world.command.despawn_lua(category, id)
```

All coordinates, ids and counts are Lua integers. The command wrappers use
`luaL_checkinteger`, so a fractional number raises a Lua error instead of
returning `false`; use `math.floor` for computed positions.

The spawn/despawn commands do not take an actor id; they are applied by the
live lua runtimes after the type registry is sealed and the behavior
module is registered. `spawn_object`/`despawn_object` use the object store and
require `object.spawn`; `spawn_effect`/`despawn_effect` use the effect store and
require `effect.spawn`. `spawn_lua`/`despawn_lua` take a category of
`sensor`, `engine`, `bullet` or `device` and use the same `object.spawn`
capability. A lua effect also plays its `[[effects]]` `effect_id` particle
at the spawn position when a live effect sink is present. Lua effects are
transient and are not included in the saved live state; object/sensor/engine/
bullet/device stores are saved in the type-aware live state. The next command
result carries `id` for a successful spawn.

An object type whose TOML record has a `model` (a `game.lst` name) also creates
a rendered legacy object in the current world. The legacy object uses the same
sort/draw path as dropped items and is removed on `despawn_object`, save load or
world close. Physical objects are remembered per world during the session and
reappear when the player returns; a save load places saved objects in the world
that is current at load time.

`spawn_lua` has the same physical layer for the other categories:

- `sensor` creates a legacy touch volume from `radius`/`height`; entering or
  leaving it calls the lua store's `touch` hook.
- `engine` without `model` uses the same touch-volume driver. With `model` (a
  mobile-location `.vot` name) it creates a real `ScriptedEngine: LocationEngine`
  in `LocationData`, animates the model between `active_phase` and
  `deactive_phase`, and drives it with the legacy door/cyclic state machines.
  `mode = "door"` opens on touch and closes when clear; `mode = "cyclic"` loops
  with `open_time`/`close_time` seconds. `mode = "elevator"` with `town` attaches
  the engine to an existing town `EnterCenter`; its trigger sensor uses the
  legacy escave/spot touch path and the normal `ExternalSensor`/`ExternalMode`
  teleport transition. Engine and elevator mode/timer/touch state is saved in
  the physical `VSE1` section and restored after a load.
- `bullet` with a `template` (a base bullet name such as `rocket`) creates a
  real legacy projectile aimed at the active player; the headless store still
  owns its lifecycle.
- `device` with a `template` (a base device name) creates a dropped legacy
  device object. With `item` (a data-only `[[items]]` name) the device also gets
  a lua item prototype, so its inventory save keeps the lua type.
  `energy`, `cooldown` and `ammo` are enforced by the C++ driver before the
  `device_quant` hook. `device_in`, `device_out`, `device_active`,
  `device_deactive` and `device_empty` are called on the matching legacy
  `StuffObject` lifecycle events.
- Data-only `[[items]]` records may set `shop` (`"all"` or a town name),
  `price` and `sell_price`. The legacy shop UI renders the item through the
  existing `Pitem` list; `steeler_full`/`steeler_empty` should reuse an existing
  actint icon type.

Types without the relevant field remain headless behavior stores. Item-adding
mods require a save created with the same content packs: a legacy save without
the type-aware footer is rejected before `uniVangLoad` when item mods are
loaded.

All return either:

- `true` — the command was queued; or
- `false, error` — the command was rejected immediately and was not queued.

A queued command is not yet applied. Its result appears in the next tick's
`vangers.world.command.results()`.

### 5.2 Queue-time validation

The session accepts at most **64 pending commands per tick**. The following
checks happen immediately:

| Check | Rule |
| --- | --- |
| actor id | integer in `0 .. 2^32-1`, and present in the current snapshot |
| item name | non-empty, at most 64 bytes |
| item count | integer in `1 .. 100` |
| mech name | non-empty, at most 64 bytes |
| stage | integer in `0 .. 15` |
| move x/y | integer in `-1,000,000 .. 1,000,000` |
| destination | non-empty town/world name, at most 64 bytes |
| queue size | fewer than 64 pending commands |

Queue-time validation does not know whether the item, mech, town or world
exists, whether the actor has a mech/unit, whether stock/credits are sufficient,
or whether the shop is open. Those checks run at apply time.

### 5.3 Apply order

Commands are applied in submission order after `world.tick`. Each command is
validated and applied atomically by the live sink. A rejected command does not
roll back earlier commands and does not stop later commands in the queue.

### 5.4 Result lifecycle

`vangers.world.command.results()` returns a fresh 1-based array of the previous
tick's results:

```lua
{
	{
		type = "buy",
		actor_id = 1,
		item = "RUBBOX",
		mech = "",
		count = 1,
		x = 0,
		y = 0,
		target = "",
		applied = true,
		error = "",
	},
	...
}
```

Fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `type` | string | `add_item`, `remove_item`, `buy`, `sell`, `restock_item`, `assort_item`, `buy_mech`, `sell_mech`, `restock_mech`, `set_stage`, `set_energy`, `set_oxygen`, `move`, `enter_town`, `travel`, `teleport`, `universe_enter_town` or `universe_travel` |
| `actor_id` | integer | target actor id |
| `item` | string | item name; empty for non-item commands |
| `mech` | string | mech name; empty for non-mech commands |
| `count` | integer | item count (including `restock_item`/`assort_item`/`restock_mech`); stage value for `set_stage`; resource value for `set_energy`/`set_oxygen` |
| `x` | integer | move target x; `0` for non-move commands |
| `y` | integer | move target y; `0` for non-move commands |
| `target` | string | town/world name for `enter_town`/`travel`/`teleport`; empty otherwise |
| `applied` | boolean | whether the sink accepted the command |
| `error` | string | empty on success, diagnostic text on failure |

The result array is replaced at the start of every apply phase. It is empty
before the first tick. Scripts can read it during the next tick's events.

## 6. Command reference

### 6.1 `add_item`

```lua
vangers.world.command.add_item(actor_id, item, count)
```

Queue checks: actor exists, item name `1..64` bytes, count `1..100`.

Apply checks:

- mutations are allowed (not a network game);
- the actor still exists and was present in the snapshot;
- if the actor is the player and the shop screen is open, reject: the live
  inventory lives in the prepared `GGamer` list;
- `uvsItemTable` is loaded and the item name maps to a valid item type;
- the actor has a valid mech;
- the item slot size is `0..3`;
- the legacy mech box capacity accepts `count` more instances. Capacity is
  checked across all four slot classes, with free space in smaller slots
  spilling into larger slots.

On success, `count` new `uvsItem` instances are created and added to the
actor's item list. Each instance has default parameters.

### 6.2 `remove_item`

```lua
vangers.world.command.remove_item(actor_id, item, count)
```

Queue checks are the same as `add_item`.

Apply checks:

- mutations are allowed;
- the actor still exists;
- if the actor is the player and the shop screen is open, reject;
- the item name is known;
- the actor owns at least `count` matching instances.

On success, the first `count` matching instances in list order are unlinked and
deleted. Per-instance parameters are not selectable; the command removes by
item type/name only.

### 6.3 `buy`

```lua
vangers.world.command.buy(actor_id, item, count)
```

Queue checks are the same as `add_item`.

Apply checks:

- mutations are allowed;
- the actor is the player (`Gamer`); other actors cannot trade;
- the shop screen is open;
- the item name is known;
- the player has a valid mech (from `GGamerMechos`/`lastMechos` with
  constructor decoding);
- the prepared `GItem` list contains at least `count` matching entries;
- the player's prepared `GGamer` list has room for `count` instances in the
  mech box;
- every matched entry has `price > 0`;
- the total price is at most 2,000,000,000;
- the player has enough credits in the ActInt credit counters.

On success, matching entries move from `GItem` to `GGamer`, credits are debited
through the ActInt credit helpers, and the final price/params of the moved
instances are preserved.

### 6.4 `sell`

```lua
vangers.world.command.sell(actor_id, item, count)
```

Queue checks are the same as `add_item`.

Apply checks:

- mutations are allowed;
- the actor is the player;
- the shop screen is open;
- the item name is known;
- the prepared `GGamer` list contains at least `count` matching entries;
- every matched entry has `sell_price >= 0`;
- the total sale is at most 2,000,000,000;
- the resulting credits are in `0 .. 2,000,000,000`.

On success, matching entries move from `GGamer` to `GItem`, and credits are
increased through the ActInt credit helpers. There is no capacity check for a
sale; the shop list accepts the returned instances.

### 6.5 `restock_item`

```lua
vangers.world.command.restock_item(actor_id, item, count)
```

Queue checks: actor exists, item name `1..64` bytes, count `1..100`.

Apply checks:

- mutations are allowed;
- the actor is the player (`Gamer`);
- the shop screen is open;
- the item name is known;
- the prepared `GItem` list already contains at least one matching entry; this
  command never invents a new assortment entry;
- total matching stock after the command is at most 1000.

On success, `count` new prepared entries are appended to `GItem`. Each copy
keeps the existing entry's type, final price, sell price and `param1`/`param2`,
so later `buy` commands see the same prices as the original stock. The next
shop snapshot reflects the new `stock` count and revision.

### 6.6 `assort_item`

```lua
vangers.world.command.assort_item(actor_id, item, count)
```

Queue checks: actor exists, item name `1..64` bytes, count `1..100`.

Apply checks:

- mutations are allowed;
- the actor is the player (`Gamer`);
- the shop screen is open;
- the item name is known and the shop price table has a positive buy and sell
  price for it;
- total stock of this item after the command is at most 1000.

On success, `count` new prepared entries are appended to `GItem` for an item
type that the prepared assortment may not currently offer. Prices use the same
per-status formula as the legacy prepare pass, including `cq`/`mq` from the
current bunch stage, the goods coefficient and the single-player dominance
adjustment. Item parameters come from `item.prm` defaults.

GOODS entries are session-local: the legacy close path regenerates them through
`add_goods_to_shop` and does not persist them as shop items. Other statuses are
written back to the shop's persistent `Pitem` list when the shop closes, so the
next visit offers the new item through the normal prepare pass.

### 6.7 `restock_mech`

```lua
vangers.world.command.restock_mech(actor_id, mech, count)
```

Queue checks: actor exists, mech name `1..64` bytes, count `1..100`.

Apply checks:

- mutations are allowed;
- the actor is the player (`Gamer`);
- the shop screen is open;
- a prepared `GMechos` entry has the requested decoded base name;
- total matching mech stock after the command is at most 1000.

On success, `count` new prepared entries are appended to `GMechos` with the same
prepared ActInt type, price, sell price and parameters as the source entry. The
next shop snapshot exposes the updated `slot`/`stock` fields and revision.

### 6.8 `buy_mech`

```lua
vangers.world.command.buy_mech(actor_id, mech)
```

Queue checks: actor exists and the mech name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor is the player (`Gamer`);
- the shop screen is open;
- the prepared `GMechos` list contains an entry whose decoded base name matches
  `mech`;
- the player's prepared `GGamerMechos` list contains at most one entry;
- the shop entry has `price > 0`;
- the player has enough credits.

On success, the shop entry moves from `GMechos` to `GGamerMechos` and becomes the
current mech. If a current mech already exists, it is moved back to `GMechos`
without a credit refund, matching the legacy `aciBuyItem` trade-in flow.
Credits are debited through the ActInt credit helpers. The actual `Pmechos`
swap happens when the shop closes, through the normal `get_list_from_ActInt`
path.

### 6.9 `sell_mech`

```lua
vangers.world.command.sell_mech(actor_id, mech)
```

Queue checks: actor exists and the mech name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor is the player;
- the shop screen is open;
- the player's prepared `GGamerMechos` list contains exactly one entry and its
  decoded base name matches `mech`;
- the entry has `sell_price >= 0`;
- the resulting credits are in `0 .. 2,000,000,000`;
- a valid free raffa type exists for the replacement mech.

On success, the current mech moves from `GGamerMechos` to `GMechos`, the player
is credited `sell_price`, and a free raffa entry (`price = sell_price = 1`) is
installed as the new current mech. The raffa keeps the sold entry's `param1` and
`param2`. This keeps the prepared list valid for the shop-close path; there is
no "player without a mech" state.

### 6.10 `set_stage`

```lua
vangers.world.command.set_stage(actor_id, stage)
```

Queue checks: actor exists and stage is `0..15`.

Apply checks:

- mutations are allowed;
- the shop screen is closed globally (not just for this actor);
- the actor is in an escave or spot with a valid bunch;
- the bunch has `cycleN > 0`;
- `0 <= stage < cycleN`.

On success, `uvsBunch::currentStage` is changed. If the bunch is the first
escave bunch of the player's current world, `uvsCurrentCycle` is updated too.

`set_stage` is rejected while the shop is open because the prepared shop lists
were built with the old stage and would be stale.

### 6.11 `move`

```lua
vangers.world.command.move(actor_id, x, y)
```

Queue checks: actor exists and both coordinates are in
`-1,000,000 .. 1,000,000`.

Apply checks:

- mutations are allowed (not a network game);
- the actor still exists in the current snapshot;
- the player's shop screen is closed;
- the actor has a live `VangerUnit` in the current world (`ExternalMode` normal);
- the unit is not disconnecting.

On success, the command cancels any pending `travel`/cross-world `enter_town`
route for the actor and replaces its AI find resolves with a
`UNIT_ORDER_VECTOR` target. The unit navigates there; `pos_x`/`pos_y` are not
written by the script layer. For the player, the pilot flag is enabled for the
duration of the order and restored when the vector resolve completes.

### 6.12 `enter_town`

```lua
vangers.world.command.enter_town(actor_id, town)
```

Queue checks: actor exists and the town name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor still exists;
- the player's shop screen is closed;
- the town name is known;
- if the town is already the actor's docked town, the command succeeds as a
  no-op;
- if the town is in the actor's current world, the actor must have a live unit;
- if the town is in another world, the actor must have a live unit and a live
  passage route. The command starts a travel request and enters the town after
  arrival.

Same-world entry adds a `UNIT_ORDER_ENTER` target for the town's live entry
center. The normal game sensor transition performs the actual docking. A
cross-world request is advanced once per live tick. For the player, the pilot
flag is enabled until the actor is docked in the town, then the previous flag
is restored.

### 6.13 `travel`

```lua
vangers.world.command.travel(actor_id, world)
```

Queue checks: actor exists and the world name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor still exists;
- the player's shop screen is closed;
- the world name is known;
- the actor is not currently docked in a town;
- the actor has a live `VangerUnit`;
- a live passage route exists from the current world.

On success, the command adds a `UNIT_ORDER_PASSAGE` target for the next leg of
the route. If the target world is the current world, the command succeeds as a
no-op. If the route crosses several worlds, `LiveOrderController::Advance()`
issues the next passage after each world change. `applied` means the first leg
was accepted, not that the actor has arrived; observe `world` in the snapshot
to detect arrival. For the player, the pilot flag stays enabled until the
target world is reached, then the previous flag is restored.

### 6.14 `universe_enter_town`

```lua
vangers.world.command.universe_enter_town(actor_id, town)
```

Queue checks: actor exists and the town name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor is not the player;
- the actor has no live `VangerUnit`;
- the actor has a world, mech and order list;
- the actor is sleeping or docked in a town;
- the town is known;
- a directed passage route exists from the actor's current world.

On success, the legacy `uvsVanger` order list receives the same movement orders
that `goNewEscave`/`go_from_spot` use. The route is driven by the normal
universe movement code (`uvsVanger::Quant`/`emuQuant`) one world at a time; the
final order targets the specific escave or spot. If the town is already
current, the command succeeds as a no-op. No position or world pointer is
written directly by the script layer.

### 6.15 `universe_travel`

```lua
vangers.world.command.universe_travel(actor_id, world)
```

Queue checks: actor exists and the world name is `1..64` bytes.

Apply checks:

- mutations are allowed;
- the actor is not the player;
- the actor has no live `VangerUnit`;
- the actor has a world, mech and order list;
- the actor is sleeping or docked in a town;
- the target world is known and has a live escave;
- a directed passage route exists.

On success, the actor's legacy order list receives passage orders and a final
`GO_ESCAVE` order. The normal universe movement code advances the route and
docks at the target world's first escave. The script does not write `Pworld`,
`pos_x`/`pos_y` or `status`. A world that is already current is a no-op.

These universe commands are for NPCs. The player must use the unit-level
`enter_town`/`travel` commands so normal control and sensors stay authoritative.

### 6.16 `set_energy` / `set_oxygen`

```lua
vangers.world.command.set_energy(actor_id, value)
vangers.world.command.set_oxygen(actor_id, value)
```

Queue checks: actor exists and `value` is `0..1,000,000`.

Apply checks:

- mutations are allowed (not a network game);
- the actor currently has a live, connected `VangerUnit`.

On success, `VangerUnit::Energy` or `VangerUnit::OxigenResource` is set to
`value`, clamped to the unit maximum. Sending a value above the maximum is not
an error; the unit receives its maximum. The next live snapshot and the normal
`ItemQuant` HUD update publish the clamped value. Actors parked in a town or
simulated off-screen have no live unit and are rejected.

### 6.17 `teleport`

```lua
vangers.world.command.teleport(actor_id, town)
```

- Player-only. The actor must have a live, connected `VangerUnit` in normal
  external mode.
- Teleports directly into a loaded escave or spot. A target in another world
  uses the legacy `GO_NEW_WORLD` transition: the universe quant calls
  `ChangeWorld`, recreates the live unit from the vanger's mech and preserves
  armor/energy.
- The target must be a loaded escave/spot with a loaded shop.
- Same-world targets set `Pescave`/`Pspot` and call the normal
  `ESCAVE_ARRIVAL`/`SPOT_ARRIVAL` event immediately. Cross-world targets queue
  the arrival; the UI opens once the new world is ready.
- Rejected in network games, while the shop is open, or while the unit is
  already entering a town/passage.
- `results()` reports `applied` when the transition is accepted; the UI appears
  after the world is ready.

## 7. Movement and travel orders

`move`, `enter_town` and `travel` use the same AI find resolves and sensors as
the normal compass/town/passage interactions. `teleport` is the explicit
exception: a direct player-only transition that may change the current world
through `GO_NEW_WORLD`. The other movement commands never teleport an actor or
assign a position.

| Command | Resolve | Arrival |
| --- | --- | --- |
| `move` | `UNIT_ORDER_VECTOR` | AI reaches the point; no game transition |
| `enter_town` | `UNIT_ORDER_ENTER` | escave/spot sensor performs the docking transition |
| `travel` | `UNIT_ORDER_PASSAGE` | passage sensor performs the jump; the next leg is issued after the world change |
| `teleport` | direct player transition | normal escave/spot arrival UI; cross-world uses `GO_NEW_WORLD` |
| `universe_enter_town` | `uvsVanger::orderT` | normal universe movement/docking code |
| `universe_travel` | `uvsVanger::orderT` | normal universe movement/passage code |

Consequences:

- only actors with a live `VangerUnit` can receive `move`/`enter_town`/`travel`/
  `teleport`; an actor parked in a town or simulated off-screen is rejected with
  an error result. `teleport` is player-only and may change the current world.
  `universe_enter_town`/`universe_travel` are the NPC fallback and require the
  opposite state: no live unit, sleeping/docked, not the player;
- for the player, an order temporarily sets the pilot flag (`SOBJ_AUTOMAT`) so
  `VangerUnit::TargetAnalysis` processes the AI resolve; the previous flag is
  restored when the order completes, is replaced or is cancelled. Manual
  driving or the pilot device clears the flag, which cancels the pending script
  order and returns control to the player;
- `move` and same-world `enter_town` cancel a pending travel route; a new
  `travel` replaces the previous one;
- travel, cross-world `enter_town` and cross-world `teleport` keep a small
  route/arrival record keyed by live actor id; it is transient and is not
  persisted;
- while a script order is active for the player, the bridge installs a private
  compass vector target. This prevents `GamerOrderInit()` from resuming a stale
  compass target when the script resolve list becomes empty;
- the route record is dropped when the actor disappears, the session is
  restarted, a network game starts, or a new movement command replaces it;
- universe NPC orders are not tracked by `LiveOrderController`; they live in
  the legacy `uvsVanger::orderT` list and are advanced by the game itself;
- automated travel uses the legacy passage graph (`GetPassage`), including
  special worlds whose output is a main world.

## 8. Networking

Every mutation command is rejected when the game reports `NetworkON`. This
prevents local-state desync in a network game. Read-only snapshots, events,
timers, RNG and `vangers.save` remain available.

The check is at apply time. A command can be queued while the game is local and
then rejected if a network session starts before the apply phase; the result
reports the network rejection.

## 9. Persistence and data

- The game save appends an optional `VLS1` version-1 blob at the end of the save
  stream. It contains the serialized `vangers.save` table (`VSS1`), modern and
  legacy RNG stream states (`VRS1`), named runtime schedules/subscriptions
  (`VTS1`) and replay metadata (`VRM1`: format version, API version, source
  hash, tick and engine version in v2). Old saves without the optional
  runtime/metadata sections load normally; v1 replay metadata still loads.
- On load, the bridge drops the current VM, pointer/id maps and pending orders;
  the next live tick creates a fresh session, reloads `live/init.lua` and the
  enabled `live/modules.toml` plan, then applies the saved registry, RNG and
  named runtime states. This avoids stale Lua closures while restoring named
  timer schedules.
- Pending commands, command results, actor ids, shop lists and movement/travel
  route records are transient and are not persisted.
- Event subscriptions and timers are recreated by `live/init.lua` and other
  loaded modules. Named timers (`vangers.timer.after`/`every` with a name) keep
  their remaining delay/interval across load; named subscriptions keep their
  event/id metadata. Anonymous callbacks are not persisted.
- `vangers.content.data` is registered when a data root is configured or auto-detected.
  It is the same read-only `.prm` bridge described in
  [`data-api.md`](data-api.md).
- `vangers.world` is never registered in a live session.

## 10. Limits and performance

- 64 pending commands per tick.
- Item names up to 64 bytes.
- Mech names up to 64 bytes.
- Counts `1..100` per item command and for `restock_mech`; restock and
  assortment commands keep total matching shop stock at or below 1000.
- Stage `0..15` at queue time.
- Resource values `0..1,000,000` at queue time; the sink clamps to the unit
  maximum.
- Move coordinates in `-1,000,000 .. 1,000,000`.
- Travel route records are advanced once per live tick; a route that crosses
  several worlds therefore takes several ticks plus the normal passage time.
- Movement commands require a live `VangerUnit`; off-screen NPCs use
  `universe_enter_town`/`universe_travel`, which start legacy universe routes
  and are advanced by the normal game loop.
- Universe NPC orders do not support `move`, arbitrary waypoints or AI decisions;
  the legacy sleeping-NPC order queue stores town/spot/world targets, so these
  are post-migration features, not missing 1:1 behaviour (ADR-0002).
- Actor/inventory iteration runs on the game thread and is not optimized for
  thousands of actors.
- Each command is one queue entry. `scripts/core/commands.lua` provides a
  generic batch wrapper, but it forwards one host command per entry.
- The bridge logs at most 20 rejected commands per process.
- Snapshot tables are rebuilt every tick; do not retain them as live state.

## 11. Example

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.world.actors()) do
		if actor.kind == "player" then
			vangers.log("tick", ev.tick, actor.world, actor.credits)
		end
	end

	local shop = vangers.world.shop()
	if shop.open then
		vangers.log("shop", shop.town, #shop.items)
	end

	-- Read the previous tick's results.
	for _, result in ipairs(vangers.world.command.results()) do
		if not result.applied then
			vangers.log("rejected", result.type, result.actor_id, result.error)
		end
	end
end)

vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	if not actor or actor.kind ~= "player" then
		return
	end

	-- Only valid while the shop screen is open and prepared lists exist.
	if vangers.world.shop().open then
		local ok, err = vangers.world.command.buy(actor.id, "RUBBOX", 1)
		if not ok then
			vangers.log("buy queue failed", err)
		end
	end

	-- Movement uses the unit/order layer; it does not teleport the actor.
	-- local moved, move_err = vangers.world.command.move(actor.id, 1024, 1024)
end)
```

## 12. C++ integration

The live bridge is assembled by `src/uvs/live_bridge.cpp`; the reusable interface
is:

```cpp
namespace vangers::script {

enum class LiveCommandType {
    AddItem,
    RemoveItem,
    Buy,
    Sell,
    BuyMech,
    SellMech,
    SetStage,
    Move,
    EnterTown,
    Travel,
    UniverseEnterTown,
    UniverseTravel,
};

struct LiveCommand {
    LiveCommandType type = LiveCommandType::AddItem;
    std::uint32_t actor_id = 0;
    std::string item;
    std::string mech;
    int count = 0;
    int x = 0;
    int y = 0;
    std::string target;
};

struct LiveCommandResult {
    LiveCommand command;
    bool applied = false;
    std::string error;
};

struct LiveShopItem {
    std::string name;
    int price = 0;
    int sell_price = 0;
    int param1 = 0;
    int param2 = 0;
};

struct LiveShopMech {
    std::string name;
    int type = -1;
    int price = 0;
    int sell_price = 0;
    int variant = 0;
    int param1 = 0;
    int param2 = 0;
    bool current = false;
};

struct LiveShop {
    bool open = false;
    std::string town;
    std::vector<LiveShopItem> items;
    std::vector<LiveShopMech> mechs;
    std::vector<LiveShopMech> owned_mechs;
};

class LiveCommandSink {
  public:
    virtual ~LiveCommandSink() = default;
    virtual bool Apply(const LiveCommand &command, std::string *error) = 0;
};

class LiveScriptSession {
  public:
    explicit LiveScriptSession(std::string scripts_root = "scripts",
                               std::string data_root = {});
    ~LiveScriptSession();

    bool Initialize(std::string *error = nullptr);
    void Shutdown();
    bool IsInitialized() const noexcept;

    bool SetActors(std::vector<core::ActorState> actors,
                   std::string *error = nullptr);
    bool Tick(std::uint64_t tick, std::string *error = nullptr);
    void SetShop(LiveShop shop);

    bool SubmitLiveCommand(const LiveCommand &command,
                           std::string *error = nullptr);
    void SetCommandSink(LiveCommandSink *sink) noexcept;

    const std::map<std::uint32_t, core::ActorState> &Actors() const noexcept;
    const LiveShop &Shop() const noexcept;
    const std::vector<LiveCommandResult> &CommandResults() const noexcept;
    std::uint64_t CurrentTick() const noexcept;
    ScriptEngine &Engine() noexcept;
    GameData &Data() noexcept;
};

}
```

Rules:

- `LiveScriptSession` owns its `ScriptEngine`, `GameData`, hooks and queue.
- Snapshots are set before `Tick`; commands are submitted during `Tick` and
  applied through the registered sink at the end of `Tick`.
- The sink MUST outlive the session or be cleared before destruction.
- Live translation units that include `univang.h` MUST include `global.h`
  first (directly or through another header), so `_ROAD_` is defined and the
  `uvsTarget`/`uvsVanger` layout matches `univang.cpp` and `mechos.cpp`.
- `SetActors` rejects duplicate ids and replaces the previous snapshot.
- `Tick` returns `false` on event/timer failure; the host decides whether to
  disable the session (the game bridge does).
- Command rejection is reported through `CommandResults()`, not through
  `Tick()` failure.
- The session does not save or load script state.

The uvs bridge implements movement commands with
`vangers::uvs::LiveOrderController` in `src/uvs/live_orders.*`. The controller
owns transient per-actor travel requests and `Advance()` must be called after
each live tick with the current id-to-`uvsVanger*` map. Its
`UniverseEnterTown()`/`UniverseTravel()` methods bypass the unit layer and
write legacy `uvsVanger::orderT` routes for sleeping NPCs.

## 13. Not implemented

- off-screen `move` orders and full NPC route/AI decisions;
- live equipment changes, weapon selection or non-movement unit orders;
- live mech assortment generation (restock only clones existing entries);
- transaction support across multiple commands;
- safe mixing of script trades and manual shop dragging;
- actor ids persisted across sessions;
- per-module reload.

The next planned live steps are tracked in
[`../live.md`](../live.md#next-steps).
