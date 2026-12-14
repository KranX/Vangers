# Live game bridge

Status: live snapshots, validated item/device/weapon commands, shop item/mech
trade commands, bunch stage changes and movement/travel orders. The bridge
mirrors the real `uvsVanger` list into `core::ActorState`, emits the normal
`GameplayHooks` events, then applies a bounded command queue to the live `uvs`
state at the end of the script tick.

Runtime note: the engine loads `scripts/live/init.lua` and the gameplay module
plan in `scripts/live/modules.toml` (`INT-01`). The boot script records
snapshots/save values and leaves commands commented out; loaded modules define
their Lua decision APIs, but the live tick does not call most of them yet. The
remaining per-domain wiring is tracked by `INT-02..INT-14` in
[`spec/checklist.md`](spec/checklist.md#s-lua-runtime-integration).

## Enabling

Live scripting is on by default:

```sh
./vangers
```

Modes: `--scripting=on` (default), `--scripting=shadow` (scripts run, commands
are validated but not applied) and `--scripting=off` (legacy no-script runtime).
The legacy `VANGERS_LIVE_SCRIPTING=1` switch still means `on`;
`VANGERS_SCRIPTING_MODE=off` disables scripting.

The bridge auto-detects the script root: `scripts` in the current working
directory, `../../scripts`, or a `scripts` directory next to the executable. A
non-standard root can be set explicitly:

```sh
VANGERS_LIVE_SCRIPT_ROOT=/path/to/scripts ./vangers --scripting=shadow
```

The gameplay data root for `vangers.data` (`.prm` files) is auto-detected from
the current directory, `data`, `vangers/bin` and the executable directory.
Override it for a non-standard layout:

```sh
VANGERS_LIVE_DATA_ROOT=/path/to/game/data ./vangers
```

`--script-domain=items,trade` (or `VANGERS_SCRIPTING_DOMAINS`) gates command
categories and the gameplay modules declared in `live/modules.toml`; see
`spec/live-api.md` for the command domain table.

If no data root is found, `vangers.data` is not registered and script
listeners still receive snapshots. The data bridge is read-only and keyed by
name; it never exposes `uvs*` pointers.

`--ext-types=off` (or `VANGERS_EXT_TYPES=off`) disables the sealed base type
catalog and startup content packs. By default the bridge publishes the sealed
base type catalog as read-only `vangers.types`. It currently covers
items, mechs, worlds, towns, passages and bunches; startup TOML packs under
`mods/<name>/mod.toml` `content` entries and Lua `vangers.content.register`
type sections are loaded before `SealTypes`. Packs load in `depends` order and
must declare the `content` capability; a bad pack is skipped with warnings while
unrelated packs continue. The remaining EXT categories and scripted
drivers are planned. The registry is metadata only and never changes the legacy
loaders or simulation.

The bridge loads `scripts/live/init.lua` and then `scripts/live/modules.toml`.
If initialization fails or the module plan has a structural error, it logs the
error once and disables itself; gameplay continues unchanged. A module that
raises during load is isolated: it is cached as failed, reported through
`LiveScriptSession::Modules()` / `FailedModules()`, and the remaining modules
and the normal game tick keep running.

## Module plan

`scripts/live/modules.toml` is the ordered bootstrap list:

```toml
api_version = 1

[[modules]]
name = "rules/energy"
domains = ["resources", "combat"]

[[modules]]
name = "ai/profile"
domains = ["ai"]

[[modules]]
name = "core/events"          # no domains: always load
```

- `name` is passed to `vangers.require`; dotted names and rooted slash paths
  are both accepted (`rules.energy` resolves to `rules/energy.lua`).
- `domains` is optional. An empty/missing list always loads. Otherwise the
  module loads when at least one listed domain is enabled by
  `--script-domain`; an empty domain filter enables everything.
- `enabled = false` keeps the entry visible but skips it.
- `api_version`, when present, must not exceed `ScriptEngine::kApiVersion`.
- The whole file is validated before any module executes; duplicate names,
  malformed entries and unsupported API versions fail initialization.
- Per-module failures are cached by `ScriptHost`; `Reload()` re-executes the
  modules that were loaded successfully.

The default plan loads the shared `core/*` hosts, content/text helpers,
combat/item/trade/resource rules, universe and AI decision layers, dialog,
session, UI and player modules, `net/actions`, and the `live/decisions` /
`live/text` bridges. Headless/test-only modules under `scripts/headless` and
`scripts/tests` are not part of the live plan. Rendering, input, physics,
audio playback and transport remain C++.

## Live decision bridge

`LiveScriptSession::Initialize` installs `core::GameplayDecisions` hooks. The
real C++ rule functions call `scripts/live/decisions.lua` through
`ScriptEngine::CallDecision`; a missing module, a Lua error or a malformed
return value falls back to the C++ rule and increments `DecisionFailures()`.

Wired decisions:

| Domain | C++ call site | Lua rule |
| --- | --- | --- |
| movement/orders | `PlanEmuQuant`, `PlanEscaveExit`, `PlanSpotExit`, `CanShiftVangerOrders` | `universe/vanger.lua` |
| trade | `AdjustMechTradePrice`, `ClampMechTradePrice` | `rules/economy.lua` |
| AI events | `DecideVangerEvent` (`uvsVanger::Event`) | `universe/vanger.lua` |
| bunch/quests | `TickBunchCycle`, `CanReceiveCultGoods`, `AdvanceTabuTask` | `universe/bunch.lua`, `universe/quests.lua` |
| combat | `ApplyBulletDamage`, `ApplyCollisionDamage` | `rules/weapons.lua` |
| dialogs | `SelectDialogSpecialPhrase` | `dialogs/diagen.lua` |
| session | `PlanMainMenuExit` (`MainMenuRTO::Quant`) | `session/state.lua` |

The bridge is scalar-only: numbers, booleans and strings. C++ still owns every
mutation, object, pointer, sensor, path and render call.

## Text bridge

`dgFile::load` asks `core::CurrentTextBridge()` for `.text` blobs. The live
bridge serves them from `vangers.text` catalogs registered through
`vangers.live.text.add(catalog)`; a missing key or a broken catalog falls back
to the original `data/*.text` file. This keeps the legacy CP866 files valid
while content packs can supply UTF-8/room-level text.

## FX/audio intents

`LiveScriptSession::Tick` drains the bounded `ScriptEngine` effect/audio queues
after the script events. At most 16 effects and 8 audio requests are applied
per tick; the rest are counted in `IntentRequestsDropped()`. The game bridge
maps supported `effect` requests to `EffD.CreateExplosion` and named audio
requests (`explosion_cruster`, `explosion`, `collision`, `shot`, `pick`,
`drop`, `crash`, `thunder`, `checkpoint`) to `StartEFFECT`; unknown names are
dropped and reported. Hosts can still plug custom sinks; playback and rendering
stay C++.

## Mods and save contract

At startup the live session loads `<script-root>/mods` through
`ScriptHost::LoadMods`. A structural mod error is exposed as `ModError()` and
does not abort the game; a mod-defined item is applied through
`vangers.data.define_item` and becomes visible to the live snapshots.

Wired module state belongs in `vangers.save` and named timers/subscriptions.
`SaveScriptState`/`LoadScriptState` round-trip that registry, RNG streams,
timers and the shop snapshot; module-local upvalues are intentionally not
persisted and must be rebuilt from `vangers.save` on load.

## Flow

```text
GameQuantRTO::Quant
  -> uvsLiveScriptingTick(frame)
  -> collect uvsVanger objects from ETail + Gamer
  -> map pointer -> stable uint32 actor id
  -> core::ActorState snapshots
       (world, town, position, armor/energy/oxygen/volume, credits, items,
        inventory counts)
  -> LiveScriptSession::SetActors / Tick
  -> GameplayHooks entity.tick / world.tick
  -> Lua listeners queue vangers.game.command calls
  -> LiveScriptSession applies the queue through LiveCommandSink
  -> uvs item add/remove, shop item/mech trade, bunch stage change or unit order
  -> LiveOrderController::Advance continues multi-world travel after the tick
```

No `uvs*` pointer is exposed to Lua. The bridge keeps the pointer/id map only on
the C++ side and drops ids for objects that disappear. Commands are applied on
the game thread after all script events for the tick, so a script sees a stable
snapshot and cannot mutate state in the middle of its own event dispatch.

## Lua API (`vangers.game`)

```lua
local player = vangers.game.get(1)
local actors = vangers.game.actors()
local nearby = vangers.game.find({ world = "Podish", x = 100, y = 200, radius = 512 })
local current_player = vangers.game.player()
local tick = vangers.game.tick()
local shop = vangers.game.shop()
-- shop.open, shop.town
-- shop.items = { { name, price, sell_price, param1, param2 }, ... }
-- shop.mechs = { { name, type, price, sell_price, variant, current=false }, ... }
-- shop.owned_mechs = { { name, type, price, sell_price, variant, current }, ... }

local ok, err = vangers.game.command.add_item(player.id, "RUBBOX", 1)
local removed, remove_err = vangers.game.command.remove_item(player.id, "RUBBOX", 1)

-- Valid while the shop screen is open; the legacy shop has already computed
-- final buy/sell prices and stock in its ActInt lists.
local bought, buy_err = vangers.game.command.buy(player.id, "RUBBOX", 1)
local sold, sell_err = vangers.game.command.sell(player.id, "RUBBOX", 1)
local mech_bought, mech_buy_err = vangers.game.command.buy_mech(player.id, "Sandoll")
local mech_sold, mech_sell_err = vangers.game.command.sell_mech(player.id, "Sandoll")

-- Valid while the shop screen is closed; changes the current bunch period.
local staged, stage_err = vangers.game.command.set_stage(player.id, 2)

-- Movement orders use the live VangerUnit and the normal AI/sensor layer.
-- They do not write pos_x/pos_y. The player must be flying, not in a town.
local moved, move_err = vangers.game.command.move(player.id, 1024, 1024)
local entered, enter_err = vangers.game.command.enter_town(player.id, "Podish")
local travelled, travel_err = vangers.game.command.travel(player.id, "Necross")

-- Lifecycle commands: drop creates a world device, attach links one to the
-- unit, detach returns it, use consumes a supported consumable.
local dropped, drop_err = vangers.game.command.drop_item(player.id, "RUBBOX", 1)
local attached, attach_err = vangers.game.command.attach_device(player.id, "RUBBOX", 0)
local detached, detach_err = vangers.game.command.detach_device(player.id, "RUBBOX")
local used, use_err = vangers.game.command.use_item(player.id, "GLUEK")

-- Weapon commands address the legacy GunSlot index. Reload is accepted only
-- when the magazine is empty; mode 0/1 toggles the target/control flag.
local fired, fire_err = vangers.game.command.fire_weapon(player.id, 0)
local reloaded, reload_err = vangers.game.command.reload_weapon(player.id, 0)
local mode_ok, mode_err = vangers.game.command.set_weapon_mode(player.id, 0, 1)

-- Direct armor damage for mod projectiles. In a network game only the local
-- player may be damaged; the affected client owns its armor and the shell
-- update replicates the result. Zero armor enters the normal death/respawn
-- path. 655360 is 10% of a 100-point armor pool in the legacy 16.16 scale.
local hurt, hurt_err = vangers.game.command.damage(player.id, 655360)

-- Monotonic game time in milliseconds. Side mods use it for timers without an
-- active game-mode context.
local now = vangers.game.now_ms()

-- Off-screen NPC fallback: legacy universe orders, no live VangerUnit needed.
local npc_entered = vangers.game.command.universe_enter_town(npc_id, "Podish")
local npc_travelled = vangers.game.command.universe_travel(npc_id, "Necross")

-- Results of the commands applied on the previous tick.
for _, result in ipairs(vangers.game.command.results()) do
	if not result.applied then
		print(result.type, result.actor_id, result.error)
	end
end

-- Headless/test wrapper: validates arguments and dispatches to a host table.
-- Device/weapon/item methods are reported as not implemented until the live
-- sink gains those handlers.
local commands = vangers.require("player/commands")
local ok, err = commands.move(player.id, 1024, 1024)
local ok2, err2 = commands.attach_device(player.id, "RUBBOX", 0)
```

Snapshot fields: `id`, `name`, `kind` (`"player"` or `"vanger"`), `world`,
`town`, `x`, `y`, `armor`, `max_armor`, `has_unit`, `energy`, `max_energy`,
`oxygen`, `max_oxygen`, `volume`, `max_volume`, `mech_type`, `credits`,
`inventory` (item name -> count), and `items` (array of
`{ name, param1, param2 }` for live instances).

When a data root is configured or auto-detected, the usual read-only
`vangers.data` items/mechs/worlds/prices/towns/passages API is available in the
same VM.

Data-only items defined by Lua (`vangers.data.define_item`) or by a startup pack
(`[[items]]` with an explicit `status`) are appended to the live `uvsItemTable`
after the base `item.prm` load, so live inventory/shop commands can resolve
them without moving base indices. Data-only main/raffa mechs are inserted into
`uvsMechosTable` before the normal shop distribution pass; their `model` field
reuses an existing 3D model. Pack/base music tracks are selectable through
`vangers.audio.play_music(name)`; the live sink starts the Ogg file, while
headless sessions only queue the intent.

`vangers.game.shop()` returns `{ open, town, items, mechs, owned_mechs }`.
While the shop screen is open, `items` mirrors the prepared shop `ActInt` list
with final `price`, `sell_price`, `param1` and `param2` per instance, `mechs`
lists the prepared shop mechs, and `owned_mechs` lists the player's current mech
entry. When closed, `open` is false and all three lists are empty.

`name` comes from the mech type and `credits` is populated for the player.
`has_unit`, armor, energy, oxygen and cargo volume are read from the matching
`VangerUnit`; the bridge scans `ActD` once per tick. Values are raw legacy
integers and armor/energy use the game's fixed-point scale. Actors without a
live unit report `has_unit = false` and zero current values; maxima may still
come from the mech definition. While the shop screen is
open, inventory and `mech_type` come from the prepared `GGamer`/`GGamerMechos`
ActInt lists; otherwise they come from `Pitem`/`Pmechos`. Inventory counts are
named item instances; `items` preserves the per-instance `param1`/`param2` that
the counts intentionally drop.

Command queue rules:

- `add_item(actor_id, item_name, count)` and
  `remove_item(actor_id, item_name, count)` accept `count` in `1..100`; for the
  player they are rejected while the shop screen is open, because the live
  inventory then lives in the prepared ActInt list;
- `buy`/`sell` accept the same item/count shape and operate only on the
  already-prepared shop lists, so the player must be on the live shop screen;
- `buy_mech(actor_id, mech_name)` buys a prepared shop mech, trades the current
  mech back to the shop and installs the purchase as the current mech;
- `sell_mech(actor_id, mech_name)` sells the current mech for its prepared
  `sell_price` and installs a free raffa replacement so the player remains in a
  valid mech;
- mech commands use the same prepared-list rule as item trade: the shop screen
  must be open and the player is the only valid actor;
- `set_stage(actor_id, stage)` accepts `0..15` at queue time and is applied only
  when the actor is in a town, the shop screen is closed and the stage is below
  the town's bunch cycle count;
- `set_energy(actor_id, value)` and `set_oxygen(actor_id, value)` accept
  `0..1,000,000` at queue time and require a live, connected `VangerUnit`; the
  sink clamps the value to the unit maximum and is disabled in network games;
- `move(actor_id, x, y)` accepts coordinates in `-1,000,000..1,000,000` and
  orders the live unit to a world point through `UNIT_ORDER_VECTOR`;
- `enter_town(actor_id, town)` orders the live unit to the town entry sensor;
  a town in another world starts the same multi-world route as `travel`;
- `travel(actor_id, world)` orders the next passage and keeps advancing the
  route after each world change until the target world is reached;
- `teleport(actor_id, town)` instantly moves the player into a loaded escave or
  spot; a target in another world uses the legacy `GO_NEW_WORLD` transition and
  opens the arrival UI once the new world is ready;
- `universe_enter_town(actor_id, town)` and `universe_travel(actor_id, world)`
  are the off-screen NPC fallback: they require no live unit, a sleeping/docked
  actor and a non-player actor, then start a legacy `uvsVanger::orderT` route;
- movement commands require a live `VangerUnit`; actors parked in a town or
  simulated off-screen use the universe commands instead, and all movement is
  disabled in network games;
- for the player, movement commands temporarily enable the pilot flag
  (`SOBJ_AUTOMAT`) so the unit AI can drive, then restore the previous flag
  when the order completes; manual driving or the pilot device cancels the
  pending script order and returns control to the player;
- the queue holds at most 64 commands per tick;
- an unknown actor, empty item name, oversized name or bad count is rejected
  immediately (`false, error`);
- `vangers.game.command.results()` returns the previous tick's applied/rejected
  commands (`type`, `actor_id`, `item`, `mech`, `count`, `x`, `y`, `target`,
  `applied`, `error`);
- live state checks run when the command is applied: unknown item, missing mech,
  full inventory, missing stock/owned items, insufficient credits or a stale
  shop state reject the whole command atomically;
- a rejected command never stops the session; the result is recorded in
  `LiveScriptSession::CommandResults()` and the bridge logs it (at most 20
  times per run).

For item commands `count` always counts inventory instances, not rounds or
goods units; ammo and similar stacks carry their batch size in `param2`.
`set_stage` reuses `count` for the stage and `set_energy`/`set_oxygen` for the
absolute resource value.

## Scripted game modes (`vangers.mode`)

A content mode with `kind = "scripted"` and `win_condition = "scripted"` does
not use a C++ driver. Its rules are a Lua module registered by name:

```lua
vangers.mode.register("example:control_point", {
	on_start = function(ctx) end,
	on_host_start = function(ctx) end,
	on_tick = function(ctx) end,
	on_finish = function(ctx) end,
})
```

`on_start` runs once when the mode becomes active on this client.
`on_host_start` runs when the client is (or becomes) the host, including after
host migration. `on_tick` runs after replicated entity events and before
`pre_tick`. `on_finish` runs once after `vangers.mode.finish(reason)`.

The context table contains `active`, `host`, `name`, `kind`, `world`,
`world_name`, `map_size_x`, `map_size_y`, `station`, `tick`, `now_ms`,
`role_field`, `finished`, `reason` and `config` (the typed game-config values
from the mode schema).

Rules mutate durable state only through replicated entities:

- `vangers.net.entities(filter)`, `vangers.net.get(id)`, `create`, `update`,
  `delete` keep their existing bounded-queue semantics;
- `vangers.net.station()`, `vangers.net.world()` and `vangers.net.map_size()`
  expose the local network identity, so a side mod can own, filter and clean up
  its entities without an active mode context;
- type filters accept both the canonical `mod:category/leaf` name returned by
  the relay and the short `mod:leaf` name used by content packs;
- `vangers.mode.finish(reason)` queues the local finish presentation and calls
  `on_finish`;
- `vangers.mode.set_compass(x, y, world)` feeds the legacy compass;
- `vangers.mode.set_spawn(x, y)` feeds the spawn override;
- `vangers.mode.message(text)` shows a transient legacy world/HUD message;
- `vangers.mode.config(name)` reads one typed mode field (`nil` if absent);
- `vangers.mode.context()` returns the current context table.

The relay still does not run the rules. Host migration is state-driven: keep
every durable value in replicated entities (zone, score, timer, result), not in
Lua locals. A new host reads the entity store and resumes from it.

Side mods can use the same entity channel without registering a mode. The
`turret` mod is the reference: `world.tick` and `input.key` handlers create a
replicated turret, the owner updates replicated fireballs, and every client
checks its own player against them and calls `vangers.game.command.damage`.
Because the mod declares its own content types and roles, it loads next to the
example modes instead of replacing one.

For the full multiplayer mod contract — negotiation, hashes, state schemas,
authority, visibility, host migration and worked examples — see
[`network-mods.md`](network-mods.md) and chapter
[10. Multiplayer mods](manual/en/10-multiplayer.md).

## State hash and replay

`vangers.game.state_hash()` returns a stable 16-character hex hash of the live
snapshot: tick, actors in ascending id order, shop lists, the last command
results, `vangers.save` data and named RNG stream states (including legacy
streams, prefixed with `legacy:`). It is intended for replay and differential
harnesses, not gameplay decisions.

Because commands are applied after event dispatch, the hash taken after
`LiveScriptSession::Tick` covers the snapshot the scripts saw plus the command
results. The mutated game state becomes visible in the next `SetActors` call.
Two sessions fed the same snapshots and scripts produce the same hash sequence;
`script_live_replay` checks this over 40 ticks with RNG-driven item and movement
commands. `core_universe_scale` replays 1000 NPCs for 180 ticks with per-tick
state hashes and reports p50/p99 tick cost.

## Persistence

Game saves append an optional `VLS1` v1 blob after the normal save sections. It
contains the serialized `vangers.save` registry and the modern/legacy RNG stream
states (`VRS1`). Old saves without the blob load normally. On load the bridge
drops the current VM, pointer/id maps and pending orders; the next live tick
rebuilds a fresh session, reloads `live/init.lua` and applies the saved registry
and RNG states. Timers, event closures, pending commands and routes are not
persisted and are recreated by the loaded modules.

## Script

The sample [`scripts/live/init.lua`](../../scripts/live/init.lua) records counters
through `vangers.save` and keeps command examples commented out; it does not
change the game by default. [`scripts/live/modules.toml`](../../scripts/live/modules.toml)
lists the gameplay modules loaded after it.

## Tests

`script_live_session` exercises the session and Lua API without the game:

```sh
ctest --test-dir build -R '^(script_live_session|script_live_shadow|script_live_replay|uvs_live_inventory|uvs_live_resources|uvs_live_trade)$' \
  --output-on-failure
```

It covers snapshot publication, per-entity tick events, actor removal, duplicate
ids, command queueing, sink application, rejection results and uninitialized
use. `script_live_bootstrap` covers the module plan: domain gates, disabled
entries, a broken module that is cached without stopping healthy modules,
reload, a missing plan, a malformed plan, startup mods/items and a clean load
of the production `scripts/live/modules.toml`. `script_live_decisions` covers
the live decision hooks, Lua override/fallback, text bridge, FX/audio drain and
module-state save/load. `script_live_shadow` feeds live actor/shop snapshots
through the Lua trade
rules and compares them with C++ values, including the shop revision's
stability and change detection. `script_live_replay` runs the same
live session twice and compares per-tick state hashes, script state, RNG state
and the resulting world snapshots. `uvs_live_inventory` covers the legacy
mech box capacity rule used to validate live item adds before any state is
changed. `uvs_live_resources` covers energy/oxygen clamping before the legacy
unit fields are touched. `uvs_live_trade` covers atomic buy/sell list moves,
stock, credits, capacity, per-instance params and mech trade.

## Limitations

- the scalar decision bridge covers the listed rule functions, not every
  C++ branch in those domains; remaining branches stay as `MIG-*` inventory;
- the game FX sink currently supports the `effect` kind with `effect_id`;
  deform/crater requests and unknown audio names are dropped;
- live commands cover item add/remove, item/mech trade, bunch stage and
  movement/travel; unit movement works only for actors that currently have a
  live `VangerUnit`, while sleeping/docked NPCs use the universe order fallback;
- universe NPC orders support travel and town entry only; legacy off-screen
  actors have no waypoint/position state to drive a free `move`, so arbitrary
  off-screen movement exists only in the headless `vangers.sim.order_move`
  harness, not in the live game bridge;
- a travel command reports `applied` when the first passage leg is accepted;
  the route continues on later ticks and is not a synchronous arrival;
- trade commands require the shop screen to be open, because that is where the
  legacy code computes final prices and prepares the `ActInt` lists; they
  revalidate the current lists atomically at apply time, so manual dragging
  cannot duplicate or lose an instance, but the exact instance moved may differ
  from the script snapshot. Use `shop().revision` or re-read the snapshot before
  queueing;
- `buy_mech` trades the current mech back to the shop without a credit refund,
  matching the legacy `aciBuyItem` flow; `sell_mech` only sells the current
  mech and installs the first raffa type as a free replacement;
- mech purchase/sale changes the prepared lists, but the actual `Pmechos` swap
  still happens through the normal shop-close path (`get_list_from_ActInt`);
- unit state comes from `ActionDispatcher`, so actors without an active unit
  report `has_unit = false` and zero current armor/energy/oxygen/volume;
- `state_hash` covers the live scripting bridge, not physics, terrain, AI units
  or network state, so it is a regression/differential hash rather than a full
  game replay;
- `vangers.save` and RNG stream states persist through game saves; pending
  commands, routes and timer next-fire times do not;
- actor/inventory iteration runs on the game thread and is not performance
  tuned yet;
- the live bridge is gated by an environment variable, not exposed in settings;
- mutation commands are rejected when the game reports a network session, to
  avoid local-state desync.

## Next steps

1. Add replay/differential checks for live shadow rules and order RNG order.
2. Add off-screen NPC `move`/waypoint orders and AI route decisions.
3. Add live energy/oxygen/fuel command and device-state queries.
4. Expose shop stock/restock and safe mixed script/manual trade.

The complete live contract is in
[`spec/live-api.md`](spec/live-api.md).
