# Extracted game core (`vangers_core`)

Status: renderer-free trade, mech pricing, inventory and universe/actor state are
extracted and fed by real `.prm` data. The shop transactions and world graph are
shared by the real game and the headless harness; the live bridge covers
snapshots plus item, trade and bunch-stage commands, with movement still to do.

## Goal

`vangers_core` is the target for gameplay logic that must run without SDL, the
renderer, audio, terrain or the RTS runtime. C++ keeps ownership of state and
system code; the core exposes deterministic, validated operations that both the
game and scripts can use.

Current layering:

```text
src/core/          renderer-free rules and state
  trade_rules.*    price/stage/stock formulas from uvs/univang.cpp
  mech_trade.*     mech cycle/dominance pricing from uvs/univang.cpp
  inventory.*      named item stacks shared by shop and actors
  shop.*           per-town prices, finite stock, buy/sell transactions
  universe.*       worlds, escaves/spots, passages, actors and shops
src/script/        Lua VM, host API, headless harness
src/uvs/           legacy game structures and save format
```

`vangers_core` has no SDL, Lua or window-system dependency. The legacy game and
`vangers_script` both link it.

## Extracted trade rules

`src/core/trade_rules.*` contains formulas that previously lived inline in
`src/uvs/univang.cpp`:

| Function | Legacy source |
| --- | --- |
| `MakePriceWord(high, low)` | `(RND(3) << 16) + RND(2)` in `uvsEscave`, `uvsSpot`, `uvsShop` |
| `TradeCoef(price_word, stage)` | the `uvsPriceList[2][3]` lookup in `ItemCoef()` |
| `StockQuantity(random_offset)` | `4 + RND(5) + 4` in `add_goods_to_shop()` |
| `SellPrice(base, coef)` | `sell_price *= coef; sell_price /= 2` |

The live game now calls these functions from `uvsEscave::ItemCoef`,
`uvsSpot::ItemCoef`, `uvsShop` construction/load and `add_goods_to_shop`.
`core_shop_test` checks the exact coefficient table, stock range and integer
sale truncation.

## Mech pricing and inventory

`src/core/mech_trade.*` extracts the mech price bracket used by
`uvsShop::prepare_list_for_ActInt`, `uvsVanger::prepare_list_for_ActInt`,
`uvsActIntSellMechos` and the random raffa shop slot:

```text
buy  = (buy * 1.5 * cirtQ + buy * (cirtMax - cirtQ)) / cirtMax
sell = (sell * cirtQ + sell * 0.5 * (cirtMax - cirtQ)) / cirtMax
then clamp dominance to [-1, 1] and apply the legacy dominance adjustment
```

The core helper preserves the two legacy integer-half-step call sites and keeps
the sell<=buy/armor clamp at the caller because `uvsVanger` applies armor
before that clamp.

`src/core/inventory.*` is the named-count inventory seam. `Shop::Buy()` and
`Shop::Sell()` now operate on `Inventory`; `HeadlessWorld` entities use the same
type, so save/load, Lua snapshots and shop transactions share one
implementation. Per-instance `param1`/`param2` stacks remain in the legacy
`uvsItem` list; live snapshots mirror them through `ActorState::items` without
changing the deterministic count model.

## Shop model

`src/core/shop.*` is a deterministic shop without UI or `uvs*` pointers:

```cpp
vangers::core::Shop shop("Podish");
shop.AddItem("MACHOTINE_GUN_LIGHT", {363, 363}, 3, price_word);
shop.SetTradePriceWord("NYMBOS", trade_price_word);
shop.SetDemanded("PHLEGMA", true);
shop.SetCycleStage(stage);

int credits = 1000;
std::map<std::string, int> inventory;
std::string error;
if (!shop.Buy("MACHOTINE_GUN_LIGHT", 1, &credits, &inventory, &error)) {
    // insufficient credits, out of stock, unknown item...
}
```

Rules:

- `credits` and `inventory` are caller-owned; the shop never reaches into game
  objects.
- `Buy()` validates count, item, credits and stock before changing anything;
  a failed transaction is atomic.
- `Sell()` follows the legacy pricing branches:
  - a demanded item (`Pgood`) pays double base price;
  - a traded item uses its global `ItemCoef` price word and the current bunch
    stage;
  - otherwise the default coefficient `2` is used, which is the old behaviour
    for items outside every town's trade list.
- `stock == -1` means unlimited; a finite stock is decremented/incremented by
  successful transactions.
- Item names are the stable key. Legacy numeric item classes are not unique.

Current limitations:

- buy prices come directly from `price.prm` (the legacy UI path also uses the
  direct shop price);
- the headless harness uses deterministic FNV-based price words instead of the
  live `RND(3)`/`RND(2)` words; the live game still generates its own at
  runtime;
- demanded pricing assumes the legacy `param1` low coefficient is zero (the
  normal generated case), so it doubles the base sell price;
- stock is seeded from `item.prm` `count` (negative/zero counts become one
  unit), not from the full world generation algorithm (`generate_item`,
  tabutasks, treasures);
- inventory is name/count only; live snapshots expose per-instance item params
  through `ActorState::items`, but the deterministic save format still stores
  counts;
- mech shop transactions are not exposed through `HeadlessWorld` yet; the
  shared pricing formula is extracted from the live game.

## Universe state

`src/core/universe.*` owns the renderer-free part of the uvs universe:

- `UniverseWorld` — name and size powers from `worlds.prm`;
- `UniverseTown` — escave/spot name, world, position and kind;
- `UniversePassage` — directed world links from `passages.prm`;
- `ActorState` - id, name, kind, world, town, position, armor/max_armor,
  mech_type, credits, `Inventory` and live item instances;
- one `Shop` per town, built from `price.prm` and the trade network.

`Travel()` follows a real passage and clears the actor's town; `EnterTown()`
validates that the town is in the actor's world. `OrderMove()`,
`OrderEnterTown()` and `OrderTravel()` queue off-screen orders with a
breadth-first route; `AdvanceOrders()` moves one passage leg per call. This is
the same graph the legacy `uvsWorld`/`uvsPassage` data describes, without
`uvs*` pointers, units or renderer state.

## Harness integration

`HeadlessWorld` is now a thin scripting adapter around `core::Universe`: it maps
`ObjectHandle` generations to `ActorState` ids, queues commands and calls the
core world/shop operations. The Lua command face is `vangers.world` (aliased as
`vangers.world`):

```lua
vangers.world.enter_town(index, generation, "Podish")
vangers.world.buy(index, generation, "Podish", "MACHOTINE_GUN_LIGHT", 1)
vangers.world.sell(index, generation, "MACHOTINE_GUN_LIGHT", 1)
vangers.world.travel(index, generation, "Glorx")
vangers.world.order_travel(index, generation, "Glorx") -- one passage leg per tick
vangers.world.buy_mech(index, generation, "Podish", "Sandoll")
vangers.world.sell_mech(index, generation, "Sandoll")
local stock = vangers.world.stock("Podish", "MACHOTINE_GUN_LIGHT")
vangers.world.set_stage("Podish", 2) -- bunch stage 0..2
```

`enter_town` is required before `buy`/`sell`: the core rejects a purchase for
an entity that is not inside the requested town. `travel` follows a passage
from `passages.prm` and clears the town. The entity snapshot now includes
`world` and `town`.

Trade lists are linked exactly like the legacy `Ptrade`/`Pgood` pass:

- every town's `Ptrade` entries become `trades`;
- the target town receives the item in `demands`;
- the first escave/spot that trades an item supplies its global coefficient;
- target-town shops double the base price for demanded goods.

The scenario `scripts/headless/scenario.lua` follows the real flow:

```text
buyer tick -> enter_town -> buy -> validated core shop transaction
```

`script_headless_test` checks the escave gate, stock decrement, trade/demand
flags, bunch stage changes, save/load of shop state, and selling after restore.
`script_headless_probe` runs the same flow against a real `.prm` directory.

## Save state

Headless `VANGERS_HEADLESS 5` stores each actor's world, town and current mech
plus each shop's cycle stage, item stock and mech assortment/stock. Versions 1-4
are still accepted; missing worlds are inferred from the town or the first
loaded world, and missing stages default to zero. See
[`headless.md`](headless.md).

## Deterministic RNG

`core::NextRandom` and `core::RandomSeedForName` in `src/core/rng.*` are the
single xorshift/FNV implementation used by `vangers.rng` and renderer-free
callers. `core::LegacyNextRandom`/`core::LegacyRandom` reproduce the original
31-bit `RND()` state update, including the `RND(0)` behavior and the absorbing
zero state, so migrated domains can keep the legacy call order. Named modern
and legacy streams remain independent; `vangers.save` can persist each modern
stream state for replay. `core_rng` guards fixed vectors, `script_engine`
checks that Lua and C++ produce the same legacy sequence, and `script_replay`
checks that a saved RNG state and RNG-driven order commands continue
byte-identically after restore.

## State hashes and scale

`src/core/state_hash.*` provides a stable FNV-1a 64-bit hasher and helpers for
actors, inventories and shops. `Universe::StateHash()` covers worlds, towns,
passages, shops, actors and pending orders; `LiveScriptSession::StateHash()`
covers the live snapshot, command results, script save data and RNG streams.
Both are diagnostics for replay tests only.

`core_universe_scale` replays 1000 NPCs for 180 ticks with RNG-driven AI orders
through a 10-world passage graph. It compares every per-tick hash and the final
state between two fresh runs, checks that a different seed changes the stream,
and enforces p99/total tick budgets. On the current CI machine the 1000-NPC run
is well under 5 ms p99; the test threshold is deliberately generous to catch
algorithmic regressions rather than shared-runner noise.

## Build and test

```sh
cmake --build build --target core_shop_test core_universe_test core_universe_scale_test core_rng_test script_engine_test script_game_data_test script_headless_test script_replay_test
ctest --test-dir build -R '^(core_shop|core_universe|core_universe_scale|core_rng|script_engine|script_game_data|script_headless|script_replay)$' --output-on-failure
```

`vangers_core` is built even when `VANGERS_SCRIPTING=OFF`.

## Next steps

1. Add replay hashes for shop/price mutations initiated through the live bridge.
2. Wire the runtime `RND` price words from the live game into the core instead
   of the headless deterministic stand-in.
3. Add headless per-instance inventory stacks and constructor mech variants.
4. Extend the legacy call-order map beyond shop price/stock and add differential
   coverage for each migrated domain.
