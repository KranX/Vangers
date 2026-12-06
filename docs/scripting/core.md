# Extracted game core (`vangers_core`)

Status: renderer-free trade, mech pricing and inventory domains are extracted and
fed by real `.prm` data. The shop transactions are shared by the real game and
the headless harness; the entity/world model is still the small scripting
harness.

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
  inventory.*      named item stacks shared by shop and headless entities
  shop.*           per-town prices, finite stock, buy/sell transactions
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
`uvsItem` list and are not modeled by this seam yet.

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
- inventory is name/count only; per-instance item params are still legacy
  `uvsItem` data;
- mech shop transactions are not exposed through `HeadlessWorld` yet; the
  shared pricing formula is extracted from the live game.

## Harness integration

`HeadlessWorld` builds one `vangers::core::Shop` per town from `price.prm` and
the trade network loaded from `escaves.prm`/`spots.prm`. The Lua command face
is `vangers.sim` (aliased as `vangers.core`):

```lua
vangers.sim.enter_town(index, generation, "Podish")
vangers.sim.buy(index, generation, "Podish", "MACHOTINE_GUN_LIGHT", 1)
vangers.sim.sell(index, generation, "MACHOTINE_GUN_LIGHT", 1)
local stock = vangers.sim.stock("Podish", "MACHOTINE_GUN_LIGHT")
vangers.sim.set_stage("Podish", 2) -- bunch stage 0..2
```

`enter_town` is required before `buy`/`sell`: the core rejects a purchase for
an entity that is not inside the requested town. The entity snapshot now
includes `town`.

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

Headless `VANGERS_HEADLESS 3` stores each shop's cycle stage next to its stock.
Versions 1 and 2 are still accepted; missing stages default to zero. See
[`headless.md`](headless.md).

## Build and test

```sh
cmake --build build --target core_shop_test script_game_data_test script_headless_test
ctest --test-dir build -R '^(core_shop|script_game_data|script_headless)$' --output-on-failure
```

`vangers_core` is built even when `VANGERS_SCRIPTING=OFF`.

## Next steps

1. Replace `HeadlessWorld` entities with real `uvs*` state behind
   `GameplayHooks`.
2. Add replay hashes for core shop/state changes.
3. Wire the runtime `RND` price words from the live game into the core instead
   of the headless deterministic stand-in.
4. Add per-instance inventory stacks and mech shop commands.
