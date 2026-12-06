# Live game API: `vangers.game`

`vangers.game` is the Lua face of the live bridge. It exposes snapshots of the
running `uvsVanger` world and a bounded command queue that applies validated
mutations to the real game state after the script phase.

The bridge is experimental. It is designed for observation, item/trade
automation and bunch-stage control; it is not yet a full gameplay replacement.

## 1. Enabling and lifecycle

### 1.1 Environment

```sh
VANGERS_LIVE_SCRIPTING=1 ./vangers
```

The bridge is enabled when `VANGERS_LIVE_SCRIPTING` exists and is not an empty
string. Any non-empty value enables it, including `"0"`; use `1` by convention.
Without a non-empty value there is no live session and no `vangers.game` table.

Optional variables:

| Variable | Meaning | Default |
| --- | --- | --- |
| `VANGERS_LIVE_SCRIPT_ROOT` | directory containing `live/init.lua` | `scripts` relative to the process working directory |
| `VANGERS_LIVE_DATA_ROOT` | directory containing `.prm` files for `vangers.data` | none |

If `VANGERS_LIVE_DATA_ROOT` names a non-empty directory but loading fails,
initialization fails and the bridge is disabled. It does not run with a partial
data set.

### 1.2 Entry point

The bridge loads exactly:

```text
<VANGERS_LIVE_SCRIPT_ROOT>/live/init.lua
```

There is no automatic directory scan, module system or hot reload. If the entry
file is missing or fails to load, the bridge logs the error once and disables
itself; gameplay continues unchanged.

`vangers.game` is registered before `live/init.lua` executes, but the first actor
and shop snapshots are not published until the first live tick. Initialization
code should register events and timers; it should not assume actors already
exist.

The sample entry point is
[`scripts/live/init.lua`](../../../scripts/live/init.lua).

### 1.3 Tick source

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
  -> entity.tick for each actor id in ascending order
  -> world.tick
  -> apply queued commands through the live sink
  -> publish command results
```

Consequences:

- every callback sees the same snapshot for the tick;
- commands cannot mutate state halfway through event dispatch;
- `vangers.game.tick()` returns the current tick during events;
- `vangers.game.command.results()` during a tick returns the results of the
  previous tick's command application;
- actor iteration is ascending id order (`std::map<uint32_t, ActorState>`),
  not `ETail` order.

`entity.tick` payloads in the live bridge always have `generation = 1` and
`entity.index` equal to the live actor id. Use `vangers.game.get(id)`.

## 3. Actor snapshots

### 3.1 Collection

The bridge collects every `uvsVanger` in the `ETail` list plus `Gamer` if it is
not already present. Duplicate pointers are removed. Each pointer receives a
monotonic `uint32` id from a process-local counter:

- ids start at `1`;
- an id is not reused after the object disappears (until counter wrap);
- the pointer-to-id and id-to-pointer maps are C++-only;
- ids are process-local and not saved.

`vangers.game.get(id)` returns a fresh table or `nil`.
`vangers.game.actors()` returns a 1-based array in ascending id order.
`vangers.game.tick()` returns the current tick.

### 3.2 Fields

```lua
local actor = vangers.game.actors()[1] -- or vangers.game.get(id)
-- {
--   id, name, kind, world, town, x, y,
--   armor, max_armor, mech_type, credits,
--   inventory, items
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
| `armor` | integer | current armor from the active unit |
| `max_armor` | integer | maximum armor from the active unit |
| `mech_type` | integer | current mech type, `-1` if unknown |
| `credits` | integer | player credits assembled from the ActInt packed counters; `0` for non-player actors |
| `inventory` | table | item name -> instance count |
| `items` | array | `{ name, param1, param2 }` per live item instance |

Details:

- `armor` and `max_armor` come from the `ActionDispatcher`/`VangerUnit` that
  owns the vanger. Actors without an active unit report `0`.
- If the unit reports `max_armor == 0` and a mech type is known,
  `max_armor` falls back to `uvsMechosTable[mech_type]->MaxArmor`.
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
local shop = vangers.game.shop()
-- {
--   open = true,
--   town = "Podish",
--   items = {
--     { name = "RUBBOX", price = 120, sell_price = 45, param1 = 0, param2 = 1 },
--     ...
--   },
-- }
```

The shop is considered open when all of the following hold:

- `Gamer` exists;
- `Gamer->Pitem` is null;
- `GGamerMechos` is non-null;
- the current escave/spot has a `Pshop` with `locked != 0`.

When closed, `open` is `false`, `town` is empty and `items` is an empty array.

When open:

- `town` is the current escave or spot name;
- `items` mirrors the prepared `GItem` ActInt list;
- `price` and `sell_price` are the final per-instance values already computed
  by the legacy shop (`prepare_list_for_ActInt`), not base `price.prm` values;
- `param1` and `param2` are the prepared instance parameters;
- stock is **not** exposed; the list itself is the available stock.

The shop list is the transaction source for `buy` and `sell`. Do not mix script
trades with manual item dragging in the same shop session: both mutate the same
prepared lists, and the script snapshot does not track manual changes.

## 5. Command API

### 5.1 Functions

```lua
local ok, err = vangers.game.command.add_item(actor_id, item, count)
local ok, err = vangers.game.command.remove_item(actor_id, item, count)
local ok, err = vangers.game.command.buy(actor_id, item, count)
local ok, err = vangers.game.command.sell(actor_id, item, count)
local ok, err = vangers.game.command.set_stage(actor_id, stage)
```

All return either:

- `true` — the command was queued; or
- `false, error` — the command was rejected immediately and was not queued.

A queued command is not yet applied. Its result appears in the next tick's
`vangers.game.command.results()`.

### 5.2 Queue-time validation

The session accepts at most **64 pending commands per tick**. The following
checks happen immediately:

| Check | Rule |
| --- | --- |
| actor id | integer in `0 .. 2^32-1`, and present in the current snapshot |
| item name | non-empty, at most 64 bytes |
| item count | integer in `1 .. 100` |
| stage | integer in `0 .. 15` |
| queue size | fewer than 64 pending commands |

Queue-time validation does not know whether the item exists, whether the actor
has a mech, whether stock/credits are sufficient, or whether the shop is open.
Those checks run at apply time.

### 5.3 Apply order

Commands are applied in submission order after `world.tick`. Each command is
validated and applied atomically by the live sink. A rejected command does not
roll back earlier commands and does not stop later commands in the queue.

### 5.4 Result lifecycle

`vangers.game.command.results()` returns a fresh 1-based array of the previous
tick's results:

```lua
{
	{
		type = "buy",
		actor_id = 1,
		item = "RUBBOX",
		count = 1,
		applied = true,
		error = "",
	},
	...
}
```

Fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `type` | string | `add_item`, `remove_item`, `buy`, `sell` or `set_stage` |
| `actor_id` | integer | target actor id |
| `item` | string | item name; empty for `set_stage` |
| `count` | integer | item count; stage value for `set_stage` |
| `applied` | boolean | whether the sink applied it |
| `error` | string | empty on success, diagnostic text on failure |

The result array is replaced at the start of every apply phase. It is empty
before the first tick. Scripts can read it during the next tick's events.

## 6. Command reference

### 6.1 `add_item`

```lua
vangers.game.command.add_item(actor_id, item, count)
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
vangers.game.command.remove_item(actor_id, item, count)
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
vangers.game.command.buy(actor_id, item, count)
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
vangers.game.command.sell(actor_id, item, count)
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

### 6.5 `set_stage`

```lua
vangers.game.command.set_stage(actor_id, stage)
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

## 7. Networking

Every mutation command is rejected when the game reports `NetworkON`. This
prevents local-state desync in a network game. Read-only snapshots, events,
timers, RNG and `vangers.save` remain available.

The check is at apply time. A command can be queued while the game is local and
then rejected if a network session starts before the apply phase; the result
reports the network rejection.

## 8. Persistence and data

- Live script state is **not** persisted. `vangers.save` works inside the VM,
  but the bridge does not call `SaveState()`/`LoadState()` and the game save
  format does not contain Lua state.
- `vangers.data` is registered only with a non-empty
  `VANGERS_LIVE_DATA_ROOT`. It is the same read-only `.prm` bridge described in
  [`data-api.md`](data-api.md).
- `vangers.sim` is never registered in a live session.
- Actor ids, shop lists and command results are transient.

## 9. Limits and performance

- 64 pending commands per tick.
- Item names up to 64 bytes.
- Counts `1..100` per item command.
- Stage `0..15` at queue time.
- Actor/inventory iteration runs on the game thread and is not optimized for
  thousands of actors.
- There is no batching API; each command is one queue entry.
- The bridge logs at most 20 rejected commands per process.
- Snapshot tables are rebuilt every tick; do not retain them as live state.

## 10. Example

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.game.actors()) do
		if actor.kind == "player" then
			vangers.log("tick", ev.tick, actor.world, actor.credits)
		end
	end

	local shop = vangers.game.shop()
	if shop.open then
		vangers.log("shop", shop.town, #shop.items)
	end

	-- Read the previous tick's results.
	for _, result in ipairs(vangers.game.command.results()) do
		if not result.applied then
			vangers.log("rejected", result.type, result.actor_id, result.error)
		end
	end
end)

vangers.events.on("entity.tick", function(ev)
	local actor = vangers.game.get(ev.entity.index)
	if not actor or actor.kind ~= "player" then
		return
	end

	-- Only valid while the shop screen is open and prepared lists exist.
	if vangers.game.shop().open then
		local ok, err = vangers.game.command.buy(actor.id, "RUBBOX", 1)
		if not ok then
			vangers.log("buy queue failed", err)
		end
	end
end)
```

## 11. C++ integration

The live bridge is assembled by `src/uvs/live_bridge.cpp`; the reusable interface
is:

```cpp
namespace vangers::script {

enum class LiveCommandType {
    AddItem,
    RemoveItem,
    Buy,
    Sell,
    SetStage,
};

struct LiveCommand {
    LiveCommandType type = LiveCommandType::AddItem;
    std::uint32_t actor_id = 0;
    std::string item;
    int count = 0;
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

struct LiveShop {
    bool open = false;
    std::string town;
    std::vector<LiveShopItem> items;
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
- `SetActors` rejects duplicate ids and replaces the previous snapshot.
- `Tick` returns `false` on event/timer failure; the host decides whether to
  disable the session (the game bridge does).
- Command rejection is reported through `CommandResults()`, not through
  `Tick()` failure.
- The session does not save or load script state.

## 12. Not implemented

- live `move`, `enter_town` and `travel`;
- mech purchase/sale through `GMechos`/`GGamerMechos`;
- live mech energy/oxygen/fuel snapshots;
- live save/load of script state;
- live equipment changes, weapon selection or unit orders;
- shop stock exposure or per-item restock;
- transaction support across multiple commands;
- safe mixing of script trades and manual shop dragging;
- actor ids persisted across sessions;
- hot reload.

The next planned live steps are tracked in
[`../live.md`](../live.md#next-steps).
