# Live game bridge

Status: first read-only bridge from the running game into Lua. It mirrors the
real `uvsVanger` list into `core::ActorState` snapshots and emits the normal
`GameplayHooks` events. Commands are intentionally not applied yet.

## Enabling

```sh
VANGERS_LIVE_SCRIPTING=1 ./vangers
```

Optional script root (defaults to `scripts` in the current working directory):

```sh
VANGERS_LIVE_SCRIPT_ROOT=/path/to/scripts VANGERS_LIVE_SCRIPTING=1 ./vangers
```

The bridge loads `scripts/live/init.lua`. If initialization fails, it logs the
error once and disables itself; gameplay continues unchanged.

## Flow

```text
GameQuantRTO::Quant
  -> uvsLiveScriptingTick(frame)
  -> collect uvsVanger objects from ETail + Gamer
  -> map pointer -> stable uint32 actor id
  -> core::ActorState snapshots (world, town, position, credits, inventory)
  -> LiveScriptSession::SetActors / Tick
  -> GameplayHooks entity.tick / world.tick
  -> Lua listeners
```

No `uvs*` pointer is exposed to Lua. The bridge keeps the pointer/id map only on
the C++ side and drops ids for objects that disappear.

## Lua API (`vangers.game`)

```lua
local player = vangers.game.get(1)
local actors = vangers.game.actors()
local tick = vangers.game.tick()
```

Snapshot fields: `id`, `name`, `kind` (`"player"` or `"vanger"`), `world`,
`town`, `x`, `y`, `armor`, `credits`, `inventory` (item name -> count).

`name` comes from the mech type, `credits` is populated for the player,
`armor` is currently `0` because the legacy `uvsVanger` does not store current
armor directly. Inventory counts are named item instances; per-instance
`param1`/`param2` are not exposed yet.

## Script

The sample [`scripts/live/init.lua`](../scripts/live/init.lua) only records
counters through `vangers.save`; it does not change the game.

## Tests

`script_live_session` exercises the session and Lua API without the game:

```sh
ctest --test-dir build -R '^script_live_session$' --output-on-failure
```

It covers actor snapshot publication, per-entity tick events, actor removal,
duplicate ids and uninitialized use.

## Limitations

- read-only: no `move`, `buy`, `travel` or `set_stage` commands are applied to
  live `uvs` state yet;
- armor/mech state and item params are partial;
- no persistence of live script state;
- inventory/actor iteration runs on the game thread and is not performance
  tuned yet;
- the live bridge is gated by an environment variable, not exposed in settings.

## Next steps

1. Add validated live commands and apply them to `uvsVanger`/`uvsShop` at the
   safe point in the game tick.
2. Mirror current armor, mech and per-instance item params.
3. Add replay/differential checks for live shadow rules.
