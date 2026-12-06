# Live game bridge

Status: live snapshots and validated item commands. The bridge mirrors the real
`uvsVanger` list into `core::ActorState`, emits the normal `GameplayHooks`
events, then applies a bounded command queue to the live `uvs` state at the end
of the script tick.

## Enabling

```sh
VANGERS_LIVE_SCRIPTING=1 ./vangers
```

Optional script root (defaults to `scripts` in the current working directory):

```sh
VANGERS_LIVE_SCRIPT_ROOT=/path/to/scripts VANGERS_LIVE_SCRIPTING=1 ./vangers
```

Optional gameplay data root for `vangers.data` (`.prm` files):

```sh
VANGERS_LIVE_DATA_ROOT=/path/to/game/data VANGERS_LIVE_SCRIPTING=1 ./vangers
```

If the data root is omitted, `vangers.data` is not registered and script
listeners still receive snapshots. The data bridge is read-only and keyed by
name; it never exposes `uvs*` pointers.

The bridge loads `scripts/live/init.lua`. If initialization fails, it logs the
error once and disables itself; gameplay continues unchanged.

## Flow

```text
GameQuantRTO::Quant
  -> uvsLiveScriptingTick(frame)
  -> collect uvsVanger objects from ETail + Gamer
  -> map pointer -> stable uint32 actor id
  -> core::ActorState snapshots
       (world, town, position, armor, credits, items, inventory counts)
  -> LiveScriptSession::SetActors / Tick
  -> GameplayHooks entity.tick / world.tick
  -> Lua listeners queue vangers.game.command calls
  -> LiveScriptSession applies the queue through LiveCommandSink
  -> uvs item add/remove on the real uvsVanger
```

No `uvs*` pointer is exposed to Lua. The bridge keeps the pointer/id map only on
the C++ side and drops ids for objects that disappear. Commands are applied on
the game thread after all script events for the tick, so a script sees a stable
snapshot and cannot mutate state in the middle of its own event dispatch.

## Lua API (`vangers.game`)

```lua
local player = vangers.game.get(1)
local actors = vangers.game.actors()
local tick = vangers.game.tick()

local ok, err = vangers.game.command.add_item(player.id, "RUBBOX", 1)
local removed, remove_err = vangers.game.command.remove_item(player.id, "RUBBOX", 1)
```

Snapshot fields: `id`, `name`, `kind` (`"player"` or `"vanger"`), `world`,
`town`, `x`, `y`, `armor`, `max_armor`, `mech_type`, `credits`, `inventory`
(item name -> count), and `items` (array of `{ name, param1, param2 }` for live
instances).

When `VANGERS_LIVE_DATA_ROOT` is set, the usual read-only `vangers.data`
items/mechs/worlds/prices/towns/passages API is available in the same VM.

`name` comes from the mech type and `credits` is populated for the player.
`armor`/`max_armor` are read from the matching `VangerUnit` when the actor has a
live unit. Inventory counts are named item instances; `items` preserves the
per-instance `param1`/`param2` that the counts intentionally drop.

Command queue rules:

- `add_item(actor_id, item_name, count)` and
  `remove_item(actor_id, item_name, count)` accept `count` in `1..100`;
- the queue holds at most 64 commands per tick;
- an unknown actor, empty item name, oversized name or bad count is rejected
  immediately (`false, error`);
- live state checks run when the command is applied: unknown item, missing mech,
  full inventory or missing owned items reject the whole command atomically;
- a rejected command never stops the session; the result is recorded in
  `LiveScriptSession::CommandResults()` and the bridge logs it (at most 20
  times per run).

## Script

The sample [`scripts/live/init.lua`](../scripts/live/init.lua) only records
counters through `vangers.save`; it does not change the game.

## Tests

`script_live_session` exercises the session and Lua API without the game:

```sh
ctest --test-dir build -R '^(script_live_session|uvs_live_inventory)$' --output-on-failure
```

It covers snapshot publication, per-entity tick events, actor removal, duplicate
ids, command queueing, sink application, rejection results and uninitialized
use. `uvs_live_inventory` covers the legacy mech box capacity rule used to
validate live item adds before any state is changed.

## Limitations

- live commands are currently item-level `add_item`/`remove_item`; `move`,
  `buy`, `sell`, `travel` and `set_stage` are not applied to live `uvs` state
  yet;
- armor comes from `ActionDispatcher`, so actors without an active unit report
  `0`;
- no persistence of live script state;
- actor/inventory iteration runs on the game thread and is not performance
  tuned yet;
- the live bridge is gated by an environment variable, not exposed in settings.

## Next steps

1. Apply live `buy`/`sell` through the real `uvsShop` price and stock state.
2. Add live `move`, `enter_town`, `travel` and `set_stage` commands with the
   same validate-then-apply contract.
3. Add replay/differential checks for live shadow rules.
