# Extracted game core (`vangers_core`)

Status: first renderer-free domain extracted from the monolithic game. The
trade rules and shop transactions are shared by the real game and the headless
harness; the entity/world model is still the small scripting harness.

## Goal

`vangers_core` is the target for gameplay logic that must run without SDL, the
renderer, audio, terrain or the RTS runtime. C++ keeps ownership of state and
system code; the core exposes deterministic, validated operations that both the
game and scripts can use.

Current layering:

```text
src/core/          renderer-free rules and state
  trade_rules.*    price/stage/stock formulas from uvs/univang.cpp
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

## Shop model

`src/core/shop.*` is a deterministic shop without UI or `uvs*` pointers:

```cpp
vangers::core::Shop shop("Podish");
shop.AddItem("MACHOTINE_GUN_LIGHT", {363, 363}, 3, price_word);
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
- `Sell()` uses the legacy coefficient path: an item without a price word uses
  the default coefficient `2`, which is the old behaviour for items outside a
  town's trade list.
- `stock == -1` means unlimited; a finite stock is decremented/incremented by
  successful transactions.
- Item names are the stable key. Legacy numeric item classes are not unique.

Current limitations:

- buy prices come directly from `price.prm` (the legacy UI path also uses the
  direct shop price);
- town trade lists from `escaves.prm`/`spots.prm` are not loaded yet, so every
  priced item is sold at the default coefficient;
- stock is seeded from `item.prm` `count` (negative/zero counts become one
  unit), not from the full world generation algorithm (`generate_item`, bunch
  stages, tabutasks, treasures);
- mech trade is not extracted yet.

## Harness integration

`HeadlessWorld` builds one `vangers::core::Shop` per town from `price.prm`.
The Lua command face is `vangers.sim` (aliased as `vangers.core`):

```lua
vangers.sim.enter_town(index, generation, "Podish")
vangers.sim.buy(index, generation, "Podish", "MACHOTINE_GUN_LIGHT", 1)
vangers.sim.sell(index, generation, "MACHOTINE_GUN_LIGHT", 1)
local stock = vangers.sim.stock("Podish", "MACHOTINE_GUN_LIGHT")
```

`enter_town` is required before `buy`/`sell`: the core rejects a purchase for
an entity that is not inside the requested town. The entity snapshot now
includes `town`.

The scenario `scripts/headless/scenario.lua` follows the real flow:

```text
buyer tick -> enter_town -> buy -> validated core shop transaction
```

`script_headless_test` checks the escave gate, stock decrement, save/load of
shop stock, and selling after restore. `script_headless_probe` runs the same
flow against a real `.prm` directory.

## Build and test

```sh
cmake --build build --target core_shop_test script_headless_test
ctest --test-dir build -R '^(core_shop|script_headless)$' --output-on-failure
```

`vangers_core` is built even when `VANGERS_SCRIPTING=OFF`.

## Next steps

1. Load `escaves.prm`/`spots.prm` trade lists and bunch stages into `Shop`.
2. Move mech pricing and inventory/stack rules into the core.
3. Replace `HeadlessWorld` entities with real `uvs*` state behind
   `GameplayHooks`.
4. Add replay hashes for core shop/state changes.
