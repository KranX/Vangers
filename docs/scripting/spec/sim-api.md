# Headless simulation API: `vangers.world`

`vangers.world` is the Lua face of `HeadlessWorld`, the deterministic harness
used by tests and developer tools. It is registered by
`HeadlessWorld::RegisterLua()`. The live bridge registers its own
`vangers.world` adapter through `LiveScriptSession::RegisterLua()`.

The headless harness is intentionally smaller than the real game. It has
actors, inventories, credits, world/town transitions, passages and shops, but
no renderer, physics, terrain, audio, input, networking, units or full world
generation.

## 1. Availability

```cpp
vangers::script::GameData data;
data.LoadDirectory(data_directory);

vangers::script::ScriptEngine engine;
engine.Initialize();

vangers::script::HeadlessWorld world(data);
world.RegisterLua(engine);

vangers::script::ScriptHost host(engine, scripts_root);
host.Load("headless/scenario.lua");
```

After registration:

- `vangers.world` exists and is the command/read API;
- `vangers.content.data` may also exist if the host registered `GameData`;
- the live session exposes a different `vangers.world` adapter with id-based
  snapshots and live commands; feature-detect host-specific fields before use.

## 2. Handles

Headless actors are addressed by a generation-checked handle:

```lua
local entity = vangers.world.get(index, generation)
```

- `index` and `generation` are non-negative integers.
- `index = 0` is valid; the invalid sentinel is `0xFFFFFFFF`.
- `generation` starts at `1` and increments when a slot is destroyed.
- A stale handle returns `nil` from `get` and `false` from command functions.
- Handles survive `HeadlessWorld::Save()` / `Load()`; the save stores both
  fields and restores them exactly.
- Handles are not global actor ids in the live sense. Do not mix headless
  handles with live actor ids.

## 3. Snapshots

### 3.1 `vangers.world.get(index, generation)`

Returns a fresh plain table or `nil`:

```lua
{
	index = 0,
	generation = 1,
	name = "buyer",
	kind = "buyer",
	world = "TestWorld",
	town = "TestTown",
	x = 3,
	y = 4,
	armor = 100,
	credits = 500,
	mech = "TestMech",
	inventory = {
		TEST_GUN = 2,
		RUBBOX = 1,
	},
}
```

Fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `index` | integer | handle index |
| `generation` | integer | handle generation |
| `name` | string | actor name chosen by the host |
| `kind` | string | host-defined kind, e.g. `npc`, `buyer` |
| `world` | string | current world; may be empty if no worlds loaded |
| `town` | string | current town; empty outside a town |
| `x` | integer | X coordinate |
| `y` | integer | Y coordinate |
| `armor` | integer | current armor |
| `credits` | integer | current credits |
| `mech` | string | current mech name; empty when the actor has no mech |
| `inventory` | table | item name -> instance count |

The snapshot does not include `max_armor`, `mech_type`, item instances,
per-instance parameters or shop data. It is a copy; mutating it has no effect.

### 3.2 `vangers.world.entities()`
Returns a 1-based array of snapshots in spawn order, skipping destroyed
entities. This is the stable iteration order for the headless harness.

```lua
for i, entity in ipairs(vangers.world.entities()) do
	vangers.log(i, entity.name, entity.x, entity.y)
end
```

The order is deterministic and is preserved by save/load. Do not sort by
`index` unless you explicitly want index order; spawn order is the contract.

### 3.3 `vangers.world.neighbors(index, generation, radius)`

Returns a 1-based array of same-world entities within `radius`, excluding the
source. Each entry is the normal entity snapshot plus `distance` (integer
Euclidean distance). Entries are sorted by distance, then by index and
generation. An invalid source handle returns `nil`; a negative radius raises an
error. Dead entities are skipped.

```lua
local a = vangers.world.entities()[1]
local near = vangers.world.neighbors(a.index, a.generation, 10)
for _, entity in ipairs(near or {}) do
	vangers.log(entity.name, entity.distance)
end
```

The query is headless-only; live perception still uses the C++ sensor/unit
layer.

## 4. Commands

All command functions are **submissions**. They enqueue an operation that is
validated and applied after the event phase. A `true` return means "queued",
not "applied". A `false` return means the handle was already stale and nothing
was queued.

| Function | Arguments | Queue result |
| --- | --- | --- |
| `vangers.world.move(index, generation, x, y)` | integers | queued |
| `vangers.world.damage(index, generation, amount)` | integer | queued |
| `vangers.world.add_item(index, generation, item, count)` | string, integer | queued |
| `vangers.world.enter_town(index, generation, town)` | string | queued |
| `vangers.world.travel(index, generation, world)` | string | queued |
| `vangers.world.buy(index, generation, town, item, count)` | strings, integer | queued |
| `vangers.world.sell(index, generation, item, count)` | string, integer | queued |
| `vangers.world.buy_mech(index, generation, town, mech)` | strings | queued |
| `vangers.world.sell_mech(index, generation, mech)` | string | queued |
| `vangers.world.order_move(index, generation, x, y)` | integers | queued as universe order |
| `vangers.world.order_enter_town(index, generation, town)` | string | queued as universe order |
| `vangers.world.order_travel(index, generation, world)` | string | queued as universe order |
| `vangers.world.set_stage(town, stage)` | string, integer `0..2` | queued |
| `vangers.world.stock(town, item)` | strings | read-only integer |
| `vangers.world.mech_stock(town, mech)` | strings | read-only integer |

There is no per-command result table in the headless API. The host sees an
error when applying the queue; scripts inspect the next snapshot or the host's
error report.

### 4.1 `move`

Sets `x` and `y` directly. There is no collision, pathfinding, terrain or
bounds validation. Coordinates are Lua integers converted to C++ `int`.

### 4.2 `damage`

Requires `amount >= 0`. Reduces armor by `amount`, clamped at zero. There is no
death, destruction, damage type or attacker attribution.

### 4.3 `add_item`

Requires a non-empty item name and `count > 0`. It adds `count` instances to
the named inventory count. The item does **not** have to exist in
`vangers.content.data`; the headless harness does not validate item names or mech box
capacity. This is deliberate: the harness tests script flow, not the live
inventory rules.

### 4.4 `enter_town`

Requires an existing town. If the actor already has a non-empty world, the town
MUST belong to that world. On success the actor's world becomes the town's
world and `town` becomes the town name. Position is unchanged.

### 4.5 `travel`

Requires an existing target world. If the actor is already in that world, the
command succeeds without changing position or town. Otherwise there MUST be a
directed passage from the current world to the target world. On success:

- `world` becomes the target;
- `town` is cleared;
- `x`/`y` become the passage entry coordinates.

There is no multi-hop routing and no fuel/time cost.

### 4.6 `buy`

```lua
vangers.world.buy(index, generation, town, item, count)
```

Rules:

- `item` MUST be non-empty and `count > 0`.
- The actor's current `town` MUST equal the requested `town`.
- The town MUST have a shop.
- The shop MUST contain the item.
- `count` must be available in finite stock (or stock is unlimited).
- The actor must have enough credits.
- The transaction is validated before mutation; on success credits are
  debited, stock is decremented and the inventory count is increased.

The price is the shop's base `price.prm` buy price in the headless harness.

### 4.7 `sell`

```lua
vangers.world.sell(index, generation, item, count)
```

Rules:

- `item` MUST be non-empty and `count > 0`.
- The actor MUST be inside a town with a shop.
- The actor must own at least `count` instances.
- The sale price follows the extracted legacy rules: demanded goods double the
  base sell price; traded goods use the global trade coefficient and current
  bunch stage; otherwise the default coefficient is used.
- On success inventory decreases, credits increase and finite stock increases.
- Credit overflow is rejected.

### 4.8 `buy_mech`

```lua
vangers.world.buy_mech(index, generation, town, mech)
```

Rules:

- `mech` MUST be non-empty.
- The actor's current `town` MUST equal the requested `town`.
- The town MUST have a shop.
- The shop MUST contain the mech, and its buy price MUST be positive.
- The actor must have enough credits.
- On success credits are debited, the shop mech stock is decremented (when
  finite) and the actor's `mech` becomes the purchased name.

The headless model keeps one current mech and does not reopen the previously
owned mech for sale; this differs from the live trade-in list.

### 4.9 `sell_mech`

```lua
vangers.world.sell_mech(index, generation, mech)
```

Rules:

- `mech` MUST be non-empty.
- The actor MUST be inside a town with a shop.
- The actor's current `mech` MUST equal `mech`.
- The shop MUST know the mech, and its sell price MUST be non-negative.
- On success credits increase, finite shop stock increases and the actor's
  `mech` becomes empty.

There is no free raffa replacement in the headless model; an actor may have no
mech after a sale.

### 4.10 `set_stage`

```lua
vangers.world.set_stage(town, stage)
```

- `stage` MUST be `0..2`; the headless harness rejects anything else when
  applying.
- The town must exist and have a shop.
- The stage changes the shop's sell-price coefficient for subsequent sales.
- The stage is town-global, not per actor.
- `Shop::SetCycleStage` stores `stage % 3`, so the value is normalized after
  validation.

### 4.11 `stock`

```lua
local stock = vangers.world.stock(town, item)
```

Returns the current finite stock, or `-1` if the town/item pair is unknown.
`-1` is also the shop's sentinel for unlimited stock, so the two cases cannot
be distinguished through this function. Inspect `vangers.content.data.price` and the
host setup if the distinction matters.

### 4.12 `mech_stock`

```lua
local stock = vangers.world.mech_stock(town, mech)
```

Returns the current finite mech stock, or `-1` for unlimited/unknown. The same
`-1` ambiguity as `stock` applies.

### 4.13 `order_move`

```lua
vangers.world.order_move(index, generation, x, y)
```

Queues a universe-level move order. On the next tick the actor's `x`/`y` are
set directly; there is no collision, pathfinding or timing. The order queue is
processed after `Apply`, so a command submitted from a tick callback applies in
the same tick.

### 4.14 `order_enter_town`

```lua
vangers.world.order_enter_town(index, generation, town)
```

Queues a multi-world route to the town. Each tick advances one directed
passage; on the final advance the actor's `town` is set. Unlike `enter_town`,
this does not require the actor to be in the target world yet and is intended
for sleeping/off-screen NPCs. A town that is already current is a no-op.

### 4.15 `order_travel`

```lua
vangers.world.order_travel(index, generation, world)
```

Queues a multi-world route to the world. Each tick advances one directed
passage and sets `x`/`y` to the passage coordinates. On the final leg `world`
becomes the target and `town` is cleared. A world that is already current is a
no-op. The route is computed with a breadth-first search over the directed
passage graph when the order is submitted.

## 5. Queue and tick semantics

`HeadlessWorld::Tick(hooks, tick, error)` does:

```text
hooks.OnTickStart(tick)       -- timers
hooks.OnGameEvent("pre_tick", tick)
for each live handle in spawn order:
    hooks.OnEntityTick(handle, tick)
hooks.OnGameEvent("world.tick", tick)
hooks.OnGameEvent("post_tick", tick)
Apply()
AdvanceOrders()
```

And `Apply()`:

1. takes and clears the whole command buffer;
2. applies commands in submission order;
3. stops at the first failure and reports its error;
4. drops all later commands in that buffer.

`AdvanceOrders()` applies one step for every pending universe order after the
command buffer. Completed and stale orders are removed.

Consequences:

- earlier commands in a failing queue remain applied;
- later commands are lost, not retried;
- the queue is not a transaction;
- a universe order submitted during a tick is advanced once at the end of the
  same tick; a multi-leg route therefore takes one tick per world leg;
- `order_*` does not validate that the actor is sleeping or off-screen; the
  headless harness has no live unit model;
- if an event callback fails, `Tick` returns before `Apply`, so the queue
  remains pending for a later successful tick;
- timers advance before `pre_tick` through the same `GameplayHooks` seam;
- commands submitted from `pre_tick`, `entity.tick`, `world.tick` or
  `post_tick` are all applied after `post_tick` in the same tick.

Lua callbacks usually submit commands from `entity.tick` or `world.tick`.
`pre_tick` is useful for preparing state; `post_tick` observes the final
snapshot before mutation.

## 6. Shop model

The headless shop is built by `HeadlessWorld::BuildUniverse()` from the loaded
`vangers.content.data`:

- one shop per town that appears in `price.prm`;
- `price.prm` gives base buy/sell prices;
- finite stock is seeded from `item.prm` `count`, with `max(1, count)`;
- every shop gets the full `car.prm` mech list with unlimited stock and base
  buy/sell prices, so mech trade is deterministic; `SetMechStock` narrows it;
- trade lists link `Ptrade` and `Pgood`, exactly like the legacy pass;
- the first escave/spot that trades an item supplies the global coefficient;
- target-town shops mark demanded goods and pay double base sell price;
- the headless price word draws `RND(3)`/`RND(2)` from a legacy stream named
  `shop.price/<town>/<item>`, so it uses the same generator and draw order as
  the live shop while staying deterministic.

The headless shop never uses the renderer, the `uvs` lists or the live command
queue.

## 7. Save format

### 7.1 World save

`HeadlessWorld::Save()` writes deterministic text:

```text
VANGERS_HEADLESS 5
<entity count>
<index> <generation> "<name>" "<kind>" "<world>" "<town>" <x> <y> <armor> <credits> "<mech>" <inventory count>
"<item>" <count> ...
<shop count>
"<town>" <cycle stage> <item count> <mech count>
"<item>" <stock> ...
"<mech>" <stock> <variant> <buy> <sell> ...
```

Details:

- strings are quoted and escaped with C++ `std::quoted` rules;
- each entity inventory line is followed by one line of `"item" count` pairs;
- each shop line is followed by one line of `"item" stock` pairs and one line of
  `"mech" stock variant buy sell` tuples;
- inventory counts and mech entries are sorted by name (map order);
- shops are sorted by town name (map order);
- entities are written in spawn order;
- the format is line-oriented and deterministic for equal state.

The save does **not** store:

- `max_armor` or `mech_type` (not part of the headless snapshot);
- per-instance item parameters;
- scripts, timers, subscriptions or RNG state (the world save alone is not a
  complete replay snapshot);
- `vangers.save` data;
- transient command buffers or pending universe orders.

A complete replayable headless snapshot is produced by `SaveHeadlessState()`,
which bundles the world save, `ScriptEngine::SaveState()`,
`ScriptEngine::SaveRandomStreams()`, `ScriptEngine::SaveRuntimeState()` and
`ScriptEngine::SaveReplayMetadata()` into a `VHLS1` v1 container. The sections
are length-prefixed, so the bundle is deterministic and can be compared byte
for byte.

### 7.2 Versions

`Load()` accepts versions 1-5:

| Version | Differences |
| --- | --- |
| 1 | no town or world fields; actors are treated as outside a town |
| 2 | stores town; shop list added; world inferred |
| 3 | stores shop cycle stage; world still inferred |
| 4 | stores world and town explicitly |
| 5 | stores actor mech and per-shop mech assortment/stock |

For versions below 4, a missing world is inferred from the town if it exists,
otherwise from the first loaded world. For version 1, town is empty. For
versions below 5, the actor mech is empty and shops keep their freshly seeded
mech assortment with unlimited stock.

`Load()` rebuilds the universe from the current `GameData`, restores handles
exactly, restores actor world/town/position/armor/credits/inventory, and applies
saved shop stage/stock on top of the freshly built shops. Shop items that are
missing from the current data cause a load error. The load is not a
transaction: a malformed save can leave the world partially reconstructed, so
callers SHOULD treat a load failure as fatal for that world instance.

### 7.3 Script state

`ScriptEngine::SaveState()` writes `VSS1` version 1. See
[`host-api.md`](host-api.md#vangerssave) for the value constraints and format.

### 7.4 RNG state and bundle

`ScriptEngine::SaveRandomStreams()` writes `VRS1` version 1 with sorted modern
and legacy stream names and 32-bit states. `ScriptEngine::SaveRuntimeState()`
writes `VTS1` with the engine tick baseline and named timer/subscription
records. `ScriptEngine::SaveReplayMetadata()` writes `VRM1` with the API
version, source hash and tick. `SaveHeadlessState()` combines
`VANGERS_HEADLESS`, `VSS1`, `VRS1`, `VTS1` and `VRM1` into `VHLS1` v1 and
`LoadHeadlessState()` restores/validates them. The runtime and metadata
sections are optional for backward compatibility; old bundles load normally.
`script_headless_save` verifies byte-identical bundles, continued RNG order,
metadata presence and a restored named timer.

## 8. Determinism and replay

A headless replay is deterministic when all of the following are equal:

- the same `GameData` files and load order;
- the same script files and load order;
- the same tick sequence;
- the same entity spawn order and handles;
- the same command sequence;
- the same `vangers.save` state and RNG seeds;
- the same C++ build/runtime semantics.

The harness avoids wall-clock time, external input, networking and live RNG.
Headless trade price words use the shared legacy RNG streams
(`shop.price/<town>/<item>`). The test suite checks save/load round-trips and
byte-identical replay from a fresh session.

Lua `pairs` order is still unspecified. Scripts that iterate tables for
gameplay decisions can break replay determinism; use arrays or sorted keys.

## 9. C++ interface

```cpp
class HeadlessWorld {
  public:
    explicit HeadlessWorld(GameData &data);

    ObjectHandle Spawn(
        std::string name,
        std::string kind,
        int x,
        int y,
        int armor,
        int credits,
        std::string world = {}
    );

    bool Alive(ObjectHandle handle) const;
    const HeadlessEntity *Get(ObjectHandle handle) const;
    const std::vector<ObjectHandle> &Handles() const noexcept;
    const core::Universe &UniverseState() const noexcept;

    const core::Shop *FindShop(std::string_view town) const;
    bool EnterTown(ObjectHandle handle, const std::string &town,
                   std::string *error = nullptr);
    bool Travel(ObjectHandle handle, const std::string &world,
                std::string *error = nullptr);

    bool Submit(const HeadlessCommand &command, std::string *error = nullptr);
    bool Apply(std::string *error = nullptr);
    bool Tick(GameplayHooks &hooks, std::uint64_t tick,
              std::string *error = nullptr);

    bool Save(std::string *data, std::string *error = nullptr) const;
    bool Load(std::string_view data, std::string *error = nullptr);

    bool RegisterLua(ScriptEngine &engine, std::string *error = nullptr);
};
```

Notes:

- `Spawn` uses the first loaded world if `world` is empty and worlds exist.
- `Spawn` returns an invalid handle if `Universe::AddActor` fails.
- `HeadlessEntity` is `core::ActorState`.
- `UniverseState()` exposes the renderer-free universe for C++ tests; it is
  not a Lua binding.
- `Tick` does not call `UpdateTimers`.
- `Submit` always accepts the command; validation happens in `Apply`.

## 10. Limitations

- no renderer, terrain, physics, audio, input or networking;
- no units, sensors, AI, dialogs or UI;
- no full world generation or treasures;
- no mech energy or per-instance item params;
- no collision or movement rules; `move` is a direct coordinate write;
- no item-name validation or mech box capacity in `add_item`;
- synchronous `travel` is single-hop; `order_travel`/`order_enter_town` do
  multi-hop routing but have no travel cost;
- no timers inside `HeadlessWorld::Tick`;
- no per-command result table in Lua;
- shop stocks are seeded from `item.prm` `count`, not the full live generation;
- headless price words use named legacy streams, not the live global `RNDVAL`
  sequence.

For the live equivalents and their additional constraints, see
[`live-api.md`](live-api.md).
