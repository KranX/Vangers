# 04. Live game API: `vangers.world`

`vangers.world` is the Lua face of the live bridge. It exposes snapshots of the
running `uvsVanger` world and a bounded command queue that applies validated
mutations after the script phase.

The bridge is experimental. It is designed for observation, item/mech trade
automation, bunch-stage control, movement orders, device/weapon automation and
lua content; it is not a full gameplay replacement.

## 1. Enabling and lifecycle

### 1.1 Modes

Scripting is on by default. Use the flags to select a different mode:

```sh
./vangers                     # default: on
./vangers --scripting=shadow
./vangers --scripting=off
```

| Mode | Scripts run | Commands applied |
| --- | --- | --- |
| `off` | no | no; no `vangers.world` table |
| `shadow` | yes | commands validated, reported as rejected with a shadow-mode error, never applied |
| `on` | yes | yes |

Environment equivalents:

| Variable | Meaning | Default |
| --- | --- | --- |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | `on` |
| `VANGERS_SCRIPTING_DOMAINS` | comma-separated command/module domains | all |
| `VANGERS_LIVE_SCRIPTING` | legacy switch; any non-empty value means `on` when `VANGERS_SCRIPTING_MODE` is unset | unset |
| `VANGERS_LIVE_SCRIPT_ROOT` | directory containing `live/init.lua` | auto-detected (`scripts`, `../../scripts`, executable directory) |
| `VANGERS_LIVE_DATA_ROOT` | directory containing `.prm` files | auto-detected (working directory, `data`, `vangers/bin`, executable directory) |
| `VANGERS_EXT_TYPES` | `on` publishes types and loads packs; `off` keeps the legacy save shape | `on` |
| `VANGERS_UI_RENDERER` | `on`/`off` layout renderer | `on` |

Command-line flags override the environment.

If a configured or auto-detected data root is non-empty but loading fails,
initialization fails and the bridge is disabled. It never runs with a partial
data set.

### 1.2 Command domains

`--script-domain` (or `VANGERS_SCRIPTING_DOMAINS`) gates command categories and
gameplay modules. An empty list enables every domain.

| Domain | Commands |
| --- | --- |
| `items` | `add_item`, `remove_item`, `drop_item`, `attach_device`, `detach_device`, `use_item`, `fire_weapon`, `reload_weapon`, `set_weapon_mode` |
| `trade` | `buy`, `sell`, `buy_mech`, `sell_mech`, `restock_item`, `assort_item`, `restock_mech`, `set_stage` |
| `movement` | `move`, `enter_town`, `travel`, `teleport` |
| `universe` | `universe_enter_town`, `universe_travel` |
| `resources` | `set_energy`, `set_oxygen` |
| `combat` | `damage` |
| `objects` | `spawn_object`, `despawn_object`, `spawn_lua`, `despawn_lua` |
| `effects` | `spawn_effect`, `despawn_effect` |

A command outside the enabled domains fails at submission with
`script domain is disabled: <name>`; it does not enter the queue.

The same list gates `live/modules.toml`. A module loads when its optional
`domains` list is empty or intersects the enabled list. Module tags can be
broader than command domains (`ai`, `ui`, `dialogs`, `session`, `player`,
`network`).

### 1.3 Entry point and module plan

The bridge loads:

```text
<root>/live/init.lua
<root>/live/modules.toml   (optional)
<root>/mods/*/mod.toml     (optional startup mods)
```

The plan is validated before any module executes. A missing plan keeps the
`live/init.lua`-only behaviour; a malformed plan disables the bridge; a module
that raises is cached as failed and does not stop the remaining modules.

`vangers.world` is registered before `live/init.lua` executes, but the first
actor/shop snapshots are not published until the first live tick. Initialization
code should register events and timers; it should not assume actors already
exist.

`vangers.world.reload()` requests a reload at the next tick boundary; see chapter
01.

### 1.4 Tick source and failure policy

`uvsLiveScriptingTick(frame)` is called from `GameQuantRTO::Quant` while the
game is running and either not deeply paused or in a network session. `frame` is
a frame counter, not milliseconds. A deep pause outside a network session
suspends the call; after resuming, the tick jumps forward. A network game keeps
ticking so read-only scripts still run, but mutation commands are rejected.

- Initialization failure: log once, disable scripting for the process.
- Event/timer failure during `Tick`: log, destroy the session, disable scripting.
- Rejected command: record the result, log at most 20 rejections per process,
  continue.
- Duplicate actor id or other snapshot validation failure: tick failure,
  disable the session.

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
  -> publish command results and typed events
```

Consequences:

- every callback sees the same snapshot for the tick;
- commands from any event are applied only after `post_tick`;
- commands cannot mutate state halfway through event dispatch;
- `vangers.world.tick()` returns the current tick during events;
- `vangers.world.now_ms()` returns the monotonic host time in milliseconds, so
  side mods can run timers without an active game-mode context;
- `vangers.world.command.results()` during a tick returns the previous tick's
  results;
- a travel command is applied once, but its route may continue for several
  ticks;
- actor iteration is ascending id order (`std::map<uint32_t, ActorState>`), not
  `ETail` order.

Live `entity.tick` payloads always have `generation = 1` and
`entity.index == actor id`. Use `vangers.world.get(id)`.

## 3. Actor snapshots

### 3.1 Collection

The bridge collects every `uvsVanger` in `ETail` plus `Gamer` if not already
present. Duplicate pointers are removed. Each pointer receives a monotonic
`uint32` id from a process-local counter:

- ids start at `1`;
- an id is not reused after the object disappears (until counter wrap);
- pointer-to-id and id-to-pointer maps are C++-only;
- ids are process-local and not saved.

Functions:

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.world.get(id)` | table or `nil` | fresh actor snapshot |
| `vangers.world.actors()` | array | all actors in ascending id order |
| `vangers.world.find(filter)` | array | filtered actors, ascending id |
| `vangers.world.player()` | table or `nil` | first actor with `kind == "player"` |
| `vangers.world.neighbors(id, radius)` | array or `nil` | same-world actors within Euclidean distance |
| `vangers.world.tick()` | integer | current tick |
| `vangers.world.now_ms()` | integer | monotonic host time in milliseconds |
| `vangers.world.state_hash()` | 16-char hex string | replay diagnostic hash |
| `vangers.world.reload()` | `true` | request reload at the next tick boundary |

`find` filter fields:

- `kind`, `world`, `town`: exact string match;
- `x`, `y`, `radius`: all three together, Euclidean distance;
- `limit`: non-negative integer.

Unknown keys, incomplete radius filters and negative limits are errors. Results
keep ascending id order.

`neighbors(id, radius)` excludes the source, sorts by distance then id, and adds
a `distance` field (`floor(sqrt(dx*dx + dy*dy))`). Unknown source returns `nil`;
negative radius is an error.

`state_hash()` covers tick, actors, shop, last command results,
`vangers.save` data and RNG stream states. It is a replay diagnostic, not
gameplay input. Call it at checkpoints.

### 3.2 Actor fields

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
| `has_unit` | boolean | whether a live `VangerUnit` exists |
| `energy` | integer | current energy from the active unit |
| `max_energy` | integer | maximum energy from the active unit |
| `oxygen` | integer | current oxygen resource |
| `max_oxygen` | integer | maximum oxygen |
| `volume` | integer | current cargo volume |
| `max_volume` | integer | maximum cargo volume |
| `mech_type` | integer | current mech type, `-1` if unknown |
| `credits` | integer | player credits; `0` for non-player actors |
| `inventory` | table | item name -> instance count |
| `items` | array | `{ name, param1, param2 }` per instance |

Details:

- armor, energy, oxygen and volume come from the `ActionDispatcher`/`VangerUnit`
  that owns the vanger. The bridge scans `ActD` once per tick.
- `has_unit` is `false` when the actor has no active unit (for example while
  parked in a town). Current armor/energy/oxygen/volume are `0`; maxima may still
  come from the mech table.
- `angle` is the live `VangerUnit::Angle` in legacy 1/4096-turn units; it is `0`
  when `has_unit` is false.
- values are raw legacy integers; armor and energy use the game's fixed-point
  scale, not display units.
- if the unit reports a zero maximum and a mech type is known, `max_armor`,
  `max_energy` and `max_oxygen` fall back to `uvsMechosTable[mech_type]`.
- `mech_type` normally comes from `Pmechos`. While the shop screen is open, the
  player's mech comes from `GGamerMechos` with constructor decoding, and
  `lastMechos` is the fallback.
- `credits` is only meaningful for the player.
- inventory counts count **instances**, not rounds, goods units or stack size.
  Ammo and similar stacks carry their batch size in `param2`.
- unknown or malformed item types are skipped rather than crashing the bridge.
- `items` preserves per-instance `param1`/`param2`; `inventory` collapses
  instances to counts.
- while the shop is open, the player's inventory/items come from the prepared
  `GGamer` ActInt list; outside the shop they come from `Pitem`.
- snapshots are copies. Mutating `actor.inventory` or `actor.items` does not
  change the game.

## 4. World graph: `vangers.worlds`

`vangers.worlds` is a read-only view of the validated base/pack world catalog.

| Function | Returns | Description |
| --- | --- | --- |
| `list()` | array | `{ name, x_power, y_power, main_town? }` in catalog order |
| `main_town(world)` | string or `nil` | first escave in the world |
| `passages(from?)` | array | `{ name, from, to, x, y }` sorted by name; optional source filter |
| `route(from, to)` | array or `nil` | breadth-first world path, or `nil` if unknown/disconnected |

The graph is derived from `worlds.prm`, `passages.prm` and validated pack
replacements/additions. It does not mutate `WorldTable`, the legacy compass or
the save format.

## 5. Shop snapshot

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
--   },
--   mechs = {
--     { name = "Sandoll", type = 19, price = 82251, sell_price = 9139,
--       variant = 0, param1 = 0, param2 = 0, current = false,
--       slot = 0, stock = 2 },
--   },
--   owned_mechs = {
--     { name = "OxidizeMonk", type = 0, price = 1, sell_price = 1,
--       variant = 0, param1 = 0, param2 = 0, current = true,
--       slot = 0, stock = 1 },
--   },
-- }
```

The shop is open when all hold:

- `Gamer` exists;
- `Gamer->Pitem` is null;
- `GGamerMechos` is non-null;
- the current escave/spot has a `Pshop` with `locked != 0`.

When closed, `open = false`, `town` is empty and all three lists are empty.

When open:

- `town` is the current escave/spot name;
- `stage` is the current bunch cycle stage (0 when unavailable);
- `items` mirrors the prepared `GItem` ActInt list;
- `mechs` mirrors the prepared shop `GMechos` list;
- `owned_mechs` mirrors the prepared player `GGamerMechos` list; the head entry
  is current and has `current = true`;
- `price`/`sell_price` are final per-instance/per-mech values already computed
  by the legacy shop, not base `.prm` values;
- `param1`/`param2` are prepared parameters;
- `stock` is the number of prepared entries with that name; the list stays
  per-instance, so the value repeats on each matching entry;
- `slot` is the 0-based position in `items`, `mechs` or `owned_mechs`;
- `revision` is a stable 32-bit hash of the stage, item and mech lists. It
  changes whenever a script trade or a manual drag changes the prepared lists;
- `type` is the raw prepared ActInt mech type. Constructor variants are packed as
  `first_constr + (base << 2) + variant`; `variant` exposes the low two bits and
  the name is the base `car.prm` name.

The prepared list is the transaction source for `buy`, `sell`, `restock_item`,
`assort_item`, `buy_mech`, `sell_mech` and `restock_mech`. Every command
revalidates the current lists at apply time and never uses prices captured in
the snapshot. Re-read the snapshot or compare `revision` before queueing; treat a
rejected command as authoritative.

## 6. Command API

### 6.1 Functions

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

All return either:

- `true` — queued;
- `false, error` — rejected immediately and not queued.

A queued command is not yet applied. Its result appears in the next tick's
`vangers.world.command.results()`.

### 6.2 Queue-time validation

At most **64 pending commands per tick**.

| Check | Rule |
| --- | --- |
| actor id | integer `0..2^32-1`, present in the current snapshot |
| item name | non-empty, at most 64 bytes |
| item count | integer `1..100` |
| mech name | non-empty, at most 64 bytes |
| stage | integer `0..15` |
| move x/y | integer `-1,000,000..1,000,000` |
| destination | non-empty town/world name, at most 64 bytes |
| queue size | fewer than 64 pending commands |
| script domain | command category enabled |
| lua type | non-empty, at most 96 bytes |
| lua coordinates | `-1,000,000..1,000,000` |

Queue-time validation does not know whether the item, mech, town or world
exists, whether the actor has a unit, whether stock/credits suffice, or whether
the shop is open. Those checks run at apply time.

### 6.3 Apply order

Commands apply in submission order after `post_tick`. Each is validated and
applied atomically by the live sink. A rejected command does not roll back
earlier commands and does not stop later commands.

### 6.4 Results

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
		slot = 0,
		category = "",
		target = "",
		applied = true,
		error = "",
	},
}
```

| Field | Type | Meaning |
| --- | --- | --- |
| `type` | string | command name |
| `actor_id` | integer | target actor id |
| `item` | string | item name; empty for non-item commands |
| `mech` | string | mech name; empty for non-mech commands |
| `count` | integer | item count, stage or resource value |
| `x`, `y` | integer | coordinates for move/spawn |
| `slot` | integer | device/weapon slot |
| `category` | string | lua category |
| `target` | string | town/world/type target |
| `applied` | boolean | whether the sink accepted the command |
| `error` | string | empty on success, diagnostic text on failure |

`results()` does **not** include `z` or the spawned object `id`. The
`command.result` event carries the full payload, including `z` and `id` for a
successful lua spawn. Subscribe to `command.result` if you need the id.

The result array is replaced at the start of every apply phase. It is empty
before the first tick.

## 7. Command reference

### 7.1 `add_item`

```lua
vangers.world.command.add_item(actor_id, item, count)
```

Apply checks:

- mutations allowed (not a network game);
- actor exists;
- if the actor is the player and the shop is open, reject (the live inventory
  lives in the prepared `GGamer` list);
- `uvsItemTable` is loaded and the item name maps to a valid type;
- actor has a valid mech;
- item slot size is `0..3`;
- mech box capacity accepts `count` more instances. Capacity is checked across
  all four slot classes, with free space in smaller slots spilling into larger
  slots.

On success, `count` new `uvsItem` instances with default parameters are created
and added.

### 7.2 `remove_item`

```lua
vangers.world.command.remove_item(actor_id, item, count)
```

Same queue checks as `add_item`. Apply checks: mutations allowed, actor exists,
player shop closed, item known, actor owns at least `count` matching instances.
On success, the first `count` matching instances in list order are removed.
Per-instance parameters are not selectable.

### 7.3 `drop_item`

```lua
vangers.world.command.drop_item(actor_id, item, count)
```

Apply checks: mutations allowed, player shop closed, item known, actor owns
`count`, and the actor has a live `VangerUnit` (not parked in a town/off-screen).
On success, `count` world devices are created at the unit position with the
item's `param1`/`param2`, and the inventory instances are removed.

### 7.4 `attach_device`

```lua
vangers.world.command.attach_device(actor_id, item, slot)
```

Queue checks: actor exists, item name `1..64`, slot `0..15`.

Apply checks: mutations allowed, player shop closed, item known, live unit
exists, actor owns the item, `addDevice` accepts it as a device. On success, the
item is attached to the unit and removed from the inventory. The physical
lua device clears its store id; the inventory item becomes the save
authority.

### 7.5 `detach_device`

```lua
vangers.world.command.detach_device(actor_id, item)
```

Apply checks: mutations allowed, player shop closed, live unit exists, the unit
has the device attached. On success, `CheckOutDevice`/`DeviceOut` run and the
device returns to the world at the unit position.

### 7.6 `use_item`

```lua
vangers.world.command.use_item(actor_id, item)
```

Currently only `GLUEK` is usable from the inventory. Apply checks: mutations
allowed, player shop closed, item known, live unit exists, actor owns it. On
success, `RestoreGluekArmor()` runs and one instance is consumed.

### 7.7 `fire_weapon` / `reload_weapon` / `set_weapon_mode`

```lua
vangers.world.command.fire_weapon(actor_id, slot)
vangers.world.command.reload_weapon(actor_id, slot)
vangers.world.command.set_weapon_mode(actor_id, slot, mode)
```

Queue checks: actor exists, slot `0..15`, mode `0` or `1`.

Apply checks: mutations allowed, player shop closed, live unit exists, weapon
slot is occupied. `fire_weapon` calls `GunSlot::Fire()`. `reload_weapon` is
accepted only when the magazine is empty (`data1 == 0`) and calls `Fire()` to
trigger the reload path. `set_weapon_mode` sets `ControlFlag` to `0`/`1`.

### 7.8 `buy`

```lua
vangers.world.command.buy(actor_id, item, count)
```

Apply checks: mutations allowed; actor is the player; shop open; item known;
player has a valid mech; prepared `GItem` has at least `count` matching entries;
prepared `GGamer` has room in the mech box; every matched entry has `price > 0`;
total price at most 2,000,000,000; enough credits.

On success, matching entries move from `GItem` to `GGamer`, credits are debited,
and final price/params are preserved.

### 7.9 `sell`

```lua
vangers.world.command.sell(actor_id, item, count)
```

Apply checks: mutations allowed; player; shop open; item known; prepared
`GGamer` has at least `count` matching entries; every entry has
`sell_price >= 0`; total sale at most 2,000,000,000; resulting credits in
`0..2,000,000,000`.

On success, entries move from `GGamer` to `GItem` and credits increase. No
capacity check for a sale.

### 7.10 `restock_item`

```lua
vangers.world.command.restock_item(actor_id, item, count)
```

Apply checks: mutations allowed; player; shop open; item known; prepared `GItem`
already contains at least one matching entry (this never invents a new
assortment entry); total matching stock after the command at most 1000.

On success, `count` prepared entries are appended with the source entry's type,
price, sell price and `param1`/`param2`.

### 7.11 `assort_item`

```lua
vangers.world.command.assort_item(actor_id, item, count)
```

Apply checks: mutations allowed; player; shop open; item known and the shop
price table has positive buy and sell prices; total stock after the command at
most 1000.

On success, `count` prepared entries are appended even if the prepared
assortment did not offer the item. Prices use the same per-status formula as the
legacy prepare pass, including `cq`/`mq` from the current bunch stage, the goods
coefficient and the single-player dominance adjustment. Parameters come from
`item.prm` defaults.

GOODS entries are session-local: the legacy close path regenerates them through
`add_goods_to_shop` and does not persist them. Other statuses are written back to
the shop's persistent `Pitem` list when the shop closes.

### 7.12 `restock_mech`

```lua
vangers.world.command.restock_mech(actor_id, mech, count)
```

Apply checks: mutations allowed; player; shop open; a prepared `GMechos` entry
has the requested decoded base name; total matching stock after the command at
most 1000.

On success, `count` entries are appended with the same ActInt type, price, sell
price and parameters.

### 7.13 `buy_mech`

```lua
vangers.world.command.buy_mech(actor_id, mech)
```

Apply checks: mutations allowed; player; shop open; `GMechos` has an entry whose
decoded base name matches; `GGamerMechos` has at most one entry; shop entry has
`price > 0`; enough credits.

On success, the shop entry moves to `GGamerMechos` and becomes current. An
existing current mech moves back to `GMechos` without a refund, matching the
legacy `aciBuyItem` trade-in. The actual `Pmechos` swap happens when the shop
closes.

### 7.14 `sell_mech`

```lua
vangers.world.command.sell_mech(actor_id, mech)
```

Apply checks: mutations allowed; player; shop open; `GGamerMechos` has exactly
one entry whose decoded base name matches; entry has `sell_price >= 0`;
resulting credits in `0..2,000,000,000`; a free raffa replacement exists.

On success, the current mech moves to `GMechos`, the player is credited, and a
free raffa entry (`price = sell_price = 1`) becomes current, keeping the sold
entry's `param1`/`param2`.

### 7.15 `set_stage`

```lua
vangers.world.command.set_stage(actor_id, stage)
```

Queue checks: actor exists, stage `0..15`.

Apply checks: mutations allowed; shop closed globally; actor is in an escave/spot
with a valid bunch; bunch has `cycleN > 0`; `0 <= stage < cycleN`.

On success, `uvsBunch::currentStage` changes. If the bunch is the first escave
bunch of the player's current world, `uvsCurrentCycle` updates too.

`set_stage` is rejected while the shop is open because prepared lists would be
stale.

### 7.16 `set_energy` / `set_oxygen`

```lua
vangers.world.command.set_energy(actor_id, value)
vangers.world.command.set_oxygen(actor_id, value)
```

Queue checks: actor exists, value `0..1,000,000`.

Apply checks: mutations allowed; actor has a live, connected `VangerUnit`.

On success, `VangerUnit::Energy` or `VangerUnit::OxigenResource` is set and
clamped to the unit maximum. Sending a value above the maximum is not an error.
The next snapshot and normal HUD update publish the clamped value. Actors parked
in a town or off-screen are rejected.

`vangers.world.command.damage(actor_id, amount)` is the `combat`-domain chip
damage primitive. Amount is `1..100,000,000` raw armor units; the actor needs a
live unit. It subtracts directly from armor, bypassing the energy shield, so a
hazard hit is visible on the armor bar. In a network game only the local player
may be damaged: the affected client owns its armor and replicates the shell
update. Reaching zero armor enters the normal `VangerUnit::ItemQuant` ->
`Destroy()` death/respawn path; the command does not assign kill credit.

### 7.17 `move`

```lua
vangers.world.command.move(actor_id, x, y)
```

Queue checks: actor exists, coordinates in `-1,000,000..1,000,000`.

Apply checks: mutations allowed; actor exists; player shop closed; actor has a
live `VangerUnit` in the current world (normal `ExternalMode`); unit is not
disconnecting.

On success, the command cancels any pending travel/cross-world enter route and
replaces AI find resolves with a `UNIT_ORDER_VECTOR` target. The unit navigates;
`pos_x`/`pos_y` are not written by the script layer. For the player, the pilot
flag is enabled for the order and restored when the vector resolve completes.

### 7.18 `enter_town`

```lua
vangers.world.command.enter_town(actor_id, town)
```

Apply checks: mutations allowed; actor exists; player shop closed; town known; if
already docked there, success as no-op; same-world town requires a live unit;
another-world town requires a live unit and a live passage route, and starts a
travel request that enters the town after arrival.

Same-world entry adds a `UNIT_ORDER_ENTER` target for the town's live entry
center. The normal sensor transition performs docking. A cross-world request is
advanced once per live tick. For the player, the pilot flag is enabled until
docked, then restored.

### 7.19 `travel`

```lua
vangers.world.command.travel(actor_id, world)
```

Apply checks: mutations allowed; actor exists; player shop closed; world known;
actor is not docked in a town; actor has a live `VangerUnit`; a live passage
route exists from the current world.

On success, the command adds a `UNIT_ORDER_PASSAGE` target for the next leg. If
the target world is current, it is a no-op. Multi-world routes are advanced by
`LiveOrderController::Advance()` after each world change. `applied` means the
first leg was accepted, not that the actor arrived.

### 7.20 `universe_enter_town`

```lua
vangers.world.command.universe_enter_town(actor_id, town)
```

Off-screen NPC fallback. Apply checks: mutations allowed; actor is not the
player; actor has no live unit; actor has a world, mech and order list; actor is
sleeping or docked; town known; a directed passage route exists.

On success, the legacy `uvsVanger` order list receives the same movement orders
used by `goNewEscave`/`go_from_spot`. The normal universe movement code advances
the route one world at a time and docks at the specific escave/spot. If the town
is already current, it is a no-op.

### 7.21 `universe_travel`

```lua
vangers.world.command.universe_travel(actor_id, world)
```

Apply checks: mutations allowed; actor is not the player; no live unit; actor has
a world, mech and order list; actor is sleeping or docked; target world known and
has a live escave; a directed passage route exists.

On success, the legacy order list receives passage orders and a final
`GO_ESCAVE` order. The normal universe movement code advances the route and docks
at the target world's first escave. The script does not write `Pworld`,
`pos_x`/`pos_y` or `status`.

### 7.22 `spawn_object` / `despawn_object`

```lua
vangers.world.command.spawn_object(type, x, y, z)
vangers.world.command.despawn_object(id)
```

- Requires the sealed type registry and the object lua runtime.
- The type must exist in the `object` category and have a registered behavior.
- `x`/`y`/`z` are Lua integers in `-1,000,000..1,000,000`; `z` defaults to 0.
  Use `math.floor` for computed positions.
- A type with a `model` (a `game.lst` name) also creates a rendered legacy
  object in the current world. Without `model` it stays a headless store entry.
- The `command.result` event carries `id` on success; `results()` does not
  include it.
- Despawn accepts an unknown physical id so a save load can clear stale state.

### 7.23 `spawn_effect` / `despawn_effect`

```lua
vangers.world.command.spawn_effect(type, x, y, z)
vangers.world.command.despawn_effect(id)
```

- Requires the effect lua runtime and a registered behavior.
- The type must exist in the `effect` category.
- If the `[[effects]]` record has `effect_id`, the live effect sink plays the
  particle at the spawn position.
- Lua effects are transient and are not saved in the live state.
- Despawn removes the store entry; the particle is not retroactively stopped.

### 7.24 `spawn_lua` / `despawn_lua`

```lua
vangers.world.command.spawn_lua(category, type, x, y, z)
vangers.world.command.despawn_lua(category, id)
```

- `category` must be `sensor`, `engine`, `bullet` or `device`.
- Requires the corresponding lua runtime and `object.spawn` capability for
  mod-defined types.
- Coordinates are Lua integers in `-1,000,000..1,000,000`; use `math.floor`
  for computed positions.
- The `command.result` event carries `id` on success; `results()` does not
  include it.
- See chapter 05 for the physical behavior of each category.

### 7.25 `teleport`

```lua
vangers.world.command.teleport(actor_id, town)
```

- Player-only. The actor must have a live `VangerUnit` in normal external mode.
- Teleports directly into a loaded escave or spot. A target in another world is
  reached through the legacy `GO_NEW_WORLD` transition; armor and energy are
  preserved and the arrival UI opens once the new world is ready.
- The target must be a loaded escave/spot with a loaded shop.
- Same-world teleports open the normal arrival UI (`ESCAVE_ARRIVAL`/
  `SPOT_ARRIVAL`) immediately, so the player ends up inside the town rather than
  on the world map.
- Cross-world teleports are asynchronous: `results()` reports `applied` when the
  transition is accepted, and the UI appears after the world change.
- Rejected in network games, while the shop is open, or while the unit is
  already entering a town/passage.

## 8. Movement and travel orders

`move`, `enter_town` and `travel` use the same AI find resolves and sensors as
normal compass/town/passage interactions. `teleport` is the explicit exception:
it is a direct player-only transition that may change the current world through
`GO_NEW_WORLD`. The other movement commands never teleport an actor or assign a
position.

| Command | Resolve | Arrival |
| --- | --- | --- |
| `move` | `UNIT_ORDER_VECTOR` | AI reaches the point; no game transition |
| `enter_town` | `UNIT_ORDER_ENTER` | escave/spot sensor performs docking |
| `travel` | `UNIT_ORDER_PASSAGE` | passage sensor performs the jump; next leg after the world change |
| `teleport` | direct player transition | normal escave/spot arrival UI; cross-world uses `GO_NEW_WORLD` |
| `universe_enter_town` | `uvsVanger::orderT` | normal universe movement/docking |
| `universe_travel` | `uvsVanger::orderT` | normal universe movement/passage |

Consequences:

- only actors with a live `VangerUnit` can receive `move`/`enter_town`/`travel`;
  `teleport` additionally requires the player and a loaded target shop;
- `universe_enter_town`/`universe_travel` require the opposite state: no live
  unit, sleeping/docked, not the player;
- for the player, an order temporarily sets the pilot flag (`SOBJ_AUTOMAT`) so
  `VangerUnit::TargetAnalysis` processes the AI resolve; the previous flag is
  restored when the order completes, is replaced or is cancelled;
- manual driving or the pilot device clears the flag, cancelling the pending
  script order and returning control to the player;
- `move` and same-world `enter_town` cancel a pending travel route; a new
  `travel` replaces the previous one;
- travel, cross-world `enter_town` and cross-world `teleport` keep a small
  transient route/arrival record keyed by live actor id; it is not persisted;
- while a script order is active for the player, the bridge installs a private
  compass vector target to prevent `GamerOrderInit()` from resuming a stale
  target;
- the route record is dropped when the actor disappears, the session restarts, a
  network game starts, or a new movement command replaces it;
- universe NPC orders live in the legacy `uvsVanger::orderT` list and are
  advanced by the game itself.

## 9. Networking

Every mutation command is rejected when the game reports `NetworkON`. This
prevents local-state desync. Read-only snapshots, events, timers, RNG and
`vangers.save` remain available.

This rule applies to the local `vangers.world.command` queue. Multiplayer mods
use the separate replicated entity channel (`vangers.net`) and the mode hooks
described in [chapter 10](10-multiplayer.md); those are the supported way to
mutate network gameplay state.

The check is at apply time. A command can be queued while the game is local and
then rejected if a network session starts before the apply phase.

## 10. Persistence

The game save appends an optional `VLS1` version-1/2 blob at the end of the save
stream. It contains:

- serialized `vangers.save` (`VSS1`);
- modern and legacy RNG stream states (`VRS1`);
- named runtime schedules/subscriptions (`VTS1`);
- replay metadata (`VRM1`: API version, source hash, tick);
- shop snapshot (`VSHP`-style internal section);
- lua object stores (`VSO1`/`VSO2` plus `VSM1` for all categories);
- optional physical driver state (`VPH1` wrapping `VSE1` for engines);
- optional type-aware header (`VSH1`) with catalog hashes and content-pack list.

A fixed `VSP1` footer with catalog/pack hashes is appended after the live blob.
Old saves without optional sections load normally.

On load, the bridge drops the current VM, pointer/id maps and pending orders; the
next live tick creates a fresh session, reloads `live/init.lua` and the enabled
plan, then applies the saved registry, RNG and named runtime states. This avoids
stale Lua closures while restoring named timer schedules.

Pending commands, results, actor ids, shop lists and route records are transient
and not persisted. Event subscriptions and timers are recreated by modules.
`vangers.content.data` is registered only when a data root is detected or configured.
`vangers.world` is never registered in a live session.

## 11. Tabutask hooks

`vangers.tabutask` is available when ext types are enabled (the default). It
exposes the legacy tabutask driver as a bounded Lua hook registry.

```lua
vangers.tabutask.on("resolve", "base:tabutask/kill", function(task)
	-- task.id, work, work_name, work_id, target, target_id,
	-- status, cycle, luck, param, world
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

Events: `activate`, `resolve`, `erase`, `cycle`. Work may be `*` or a canonical
`base:tabutask/<name>` / pack work `mod:tabutask_work/<name>`. Conditions run for
active tasks once per live tick, at most 32 Lua calls per tick and 64 registered
handlers. A `true` condition resolves the task through the normal GOOD path.
Hook calls are budgeted, cleared on hot reload, never applied in shadow mode,
and registration requires ext types enabled (the default; `--ext-types=off`
disables them).

## 12. Text bridge

`dgFile::load` asks `core::CurrentTextBridge()` for `.text` blobs. The live
bridge serves them from `vangers.content.text` catalogs registered through
`vangers.live.text.add(catalog)`; a missing key or a broken catalog falls back to
the original `data/*.text` file. This keeps legacy CP866 files valid while
content packs can supply UTF-8/room-level text.

## 13. Limits and performance

- 64 pending commands per tick.
- Item/mech names up to 64 bytes.
- Counts `1..100` per item command and `restock_mech`; restock/assortment keeps
  total matching shop stock at or below 1000.
- Stage `0..15` at queue time.
- Resource values `0..1,000,000` at queue time; the sink clamps to the unit
  maximum.
- Move coordinates `-1,000,000..1,000,000`.
- Travel routes advance once per live tick; multi-world travel takes several
  ticks plus passage time.
- Movement commands require a live `VangerUnit`; off-screen NPCs use universe
  commands.
- Universe NPC orders do not support `move`, arbitrary waypoints or AI
  decisions; the legacy sleeping-NPC order queue stores town/spot/world targets.
- Actor/inventory iteration runs on the game thread and is not optimized for
  thousands of actors.
- Each command is one queue entry; `core/commands` forwards one host command per
  entry.
- The bridge logs at most 20 rejected commands per process.
- Snapshots are rebuilt every tick; do not retain them as live state.

## 14. Common patterns

### Player snapshot each tick

```lua
vangers.events.on("world.tick", function(ev)
	local player = vangers.world.player()
	if player then
		vangers.log("tick", ev.tick, player.world, player.town,
			player.credits, player.armor, player.energy)
	end
end)
```

### Buy only when the shop is open

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.world.shop()
	if not shop.open then
		return
	end
	local player = vangers.world.player()
	if not player then
		return
	end
	local ok, err = vangers.world.command.buy(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("buy queue failed", err)
	end
end)
```

### Read previous results

```lua
vangers.events.on("world.tick", function()
	for _, result in ipairs(vangers.world.command.results()) do
		if not result.applied then
			vangers.log("rejected", result.type, result.actor_id, result.error)
		end
	end
end)
```

### Spawn a lua object

```lua
local player = vangers.world.player()
if player then
	local ok, err = vangers.world.command.spawn_object(
		"example:beacon", player.x + 100, player.y, 0)
	vangers.log("spawn", ok, err)
end
```

The id appears in the next `command.result` event (not in `results()`):

```lua
vangers.events.on("command.result", function(ev)
	if ev.type == "spawn_object" and ev.applied then
		vangers.log("object id", ev.id)
	end
end)
```

## 15. Limitations

- the scalar decision bridge covers the listed rule functions, not every C++
  branch in those domains;
- the game FX sink supports the `effect` kind with `effect_id`; deform/crater
  requests and unknown audio names are dropped;
- live commands cover item add/remove/drop, item/mech trade, bunch stage,
  movement/travel, devices, weapons and resources; unit movement works only for
  actors with a live `VangerUnit`;
- universe NPC orders support travel and town entry only;
- a travel command reports `applied` when the first passage leg is accepted;
- trade commands require the shop screen to be open because that is where the
  legacy code computes final prices and prepares the ActInt lists;
- `buy_mech` trades the current mech back without a credit refund; `sell_mech`
  sells the current mech and installs a free raffa replacement;
- mech purchase/sale changes prepared lists; the actual `Pmechos` swap happens
  through the normal shop-close path;
- actors without an active unit report `has_unit = false` and zero current
  values;
- `state_hash` covers the live scripting bridge, not physics, terrain, AI units
  or network state;
- pending commands, routes and timer next-fire times are not persisted;
- the live bridge is gated by command-line/environment settings, not exposed in
  the options menu.
