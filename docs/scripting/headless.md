# Headless scripting harness

Status: working Lua -> hooks -> validated commands -> C++ state loop. The trade
and shop part now runs on the extracted `vangers_core`; the entity/world model
is still a harness, not the full Vangers game core.

## Why

The scripting migration needs a loop that can run without SDL, the renderer,
audio or the RTS runtime. `HeadlessWorld` provides that loop for tests and
future tools, while keeping the same seam the real game will use:

```text
game tick
  -> GameplayHooks::OnEntityTick / OnGameEvent
  -> Lua listeners (vangers.events)
  -> vangers.world commands
  -> CommandBuffer
  -> validation + state changes in C++ (vangers_core for trade)
```

## Components

| Component | Role |
| --- | --- |
| `GameplayHooks` | core-side interface for entity/world events |
| `LuaGameplayHooks` | translates hooks into `entity.tick` / `world.tick` events |
| `HeadlessWorld` | small deterministic entities, commands, save/load |
| `vangers::core::Universe` | worlds, towns, passages, actors and shops |
| `vangers::core::Shop` | extracted shop prices, stock, buy/sell validation |
| `vangers::core::Inventory` | named item stacks shared by entities and shop |
| `CommandBuffer<T>` | queued commands applied after the hook phase |
| `vangers.world` | Lua read API and command submission |

See [`core.md`](core.md) for the extracted trade rules shared with the live
game.

## Lua API (`vangers.world`)

Entity events carry `ev.entity.index` and `ev.entity.generation`:

```lua
vangers.events.on("entity.tick", function(ev)
    local entity = vangers.world.get(ev.entity.index, ev.entity.generation)
    if not entity then
        return
    end
    if entity.kind == "npc" then
        vangers.world.move(ev.entity.index, ev.entity.generation, entity.x + 1, entity.y)
    end
end)
```

Available functions:

- `vangers.world.get(index, generation)` — entity snapshot or `nil`;
- `vangers.world.entities()` — array of snapshots;
- `vangers.world.move(index, generation, x, y)`;
- `vangers.world.damage(index, generation, amount)`;
- `vangers.world.add_item(index, generation, item_name, count)`;
- `vangers.world.enter_town(index, generation, town)`;
- `vangers.world.travel(index, generation, world)`;
- `vangers.world.buy(index, generation, town, item_name, count)`;
- `vangers.world.sell(index, generation, item_name, count)`;
- `vangers.world.buy_mech(index, generation, town, mech_name)`;
- `vangers.world.sell_mech(index, generation, mech_name)`;
- `vangers.world.order_move(index, generation, x, y)`;
- `vangers.world.order_enter_town(index, generation, town)`;
- `vangers.world.order_travel(index, generation, world)`;
- `vangers.world.stock(town, item_name)` — shop stock or `-1` if unknown;
- `vangers.world.mech_stock(town, mech_name)` — mech stock or `-1` if unknown;
- `vangers.world.set_stage(town, stage)` — bunch stage `0..2` for trade pricing.

Snapshots contain `index`, `generation`, `name`, `kind`, `world`, `town`, `x`,
`y`, `armor`, `credits`, `mech` and an `inventory` table. Commands are validated
and applied after all entity hooks; a failed transaction does not partially
mutate the entity or the shop.

`buy` requires the entity to be inside the requested town. Use `enter_town`
first, as the scenario does. `travel` follows a directed passage between worlds
and clears the current town.

`order_move`, `order_enter_town` and `order_travel` queue universe-level orders
instead of applying immediately. `HeadlessWorld::Tick` applies the command
buffer and then advances every pending order by one step: a move sets `x`/`y`,
while travel and town entry consume one directed passage leg per tick. This is
the headless equivalent of the live NPC universe-order fallback; the harness
does not model live units or physics.

## Scenario

`scripts/headless/scenario.lua` is used by `script_headless_test`:

- moves every entity of kind `npc` one cell to the right per tick;
- makes the `buyer` entity enter `TestTown` and buy two `TEST_GUN` items once.

The purchase goes through the extracted core shop: real `price.prm` prices,
finite stock from `item.prm`, trade/demand lists from `escaves.prm`/`spots.prm`
and a bunch stage supplied through `set_stage`.

The test uses synthetic `.prm` fixtures. `script_data_probe` separately runs
the rule shadow checks against a real game data directory.

## Save/load

Three layers are available:

- `HeadlessWorld::Save()` — entities, handles, town, inventory, credits, mech,
  shop item stock and mech assortment/stock;
- `ScriptEngine::SaveState()` — values registered through `vangers.save`;
- `ScriptEngine::SaveRandomStreams()` — modern and legacy named RNG states.

`SaveHeadlessState()` bundles all three into a deterministic `VHLS1` v1
container with length-prefixed `VANGERS_HEADLESS`, `VSS1` and `VRS1` sections;
`LoadHeadlessState()` restores the world, registry and RNG streams together.
This is the recommended helper for headless save/replay harnesses.

`HeadlessWorld::Save()` writes a deterministic text format:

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

`Load()` restores exact entity handles through `HandleRegistry::Restore()`,
so script/event references remain valid after loading, and restores actor
world/town/mech and shop stage/item stock/mech stock on top of the current
`price.prm`/`item.prm`/`car.prm`/trade data. Versions 1-4 are still accepted;
missing worlds are inferred from the town or the first loaded world, entities in
a v1 save are treated as not being in a town, and older saves leave the actor
mech empty. See [`state.md`](state.md) for the Lua state format and supported
values.

Limitations:

- Lua local upvalues, timers and subscriptions are not saved; persistent values
  must go through `vangers.save`;
- the world save alone does not include script or RNG state; use
  `SaveHeadlessState()` when a complete replayable snapshot is needed;
- actors are `core::ActorState`, not live `uvsVanger` pointers yet;
- headless price words are deterministic stand-ins for the live runtime words;
- mech assortment is the full `car.prm` list in every shop, not the live
  world-generation pool;
- the headless mech model has one current mech and no trade-in list;
- world generation is not in the core yet;
- no networking, renderer, terrain or physics.

## Tests

```sh
ctest --test-dir build -R '^(core_shop|script_headless|script_headless_save|script_ai_headless)$' --output-on-failure
```

The test covers:

- entity spawn and Lua event dispatch;
- Lua command submission and C++ validation;
- rejection of a purchase outside a town;
- purchase with sufficient/insufficient credits and shop stock updates;
- headless mech buy/sell, current-mech state and save/load;
- trade/demand flags parsed from `escaves.prm`/`spots.prm`;
- bunch stage changes through `vangers.world.set_stage`;
- world travel through `passages.prm` and the town/world gate;
- multi-leg universe orders for off-screen NPCs, advanced once per tick;
- a Lua destination policy/AI driver that issues those universe orders;
- RNG stream state, draw order and RNG-driven order replay (`script_replay`);
- `VHLS1` world+script+RNG bundles (`script_headless_save`);
- selling after restore through the same core shop;
- deterministic save/load round-trip;
- byte-identical replay of the world and script state from a fresh session.

## Real-data probe

Build `script_headless_probe` to run the same loop against a directory with the
legacy `.prm` files:

```sh
cmake --build build --target script_headless_probe
build/tests/script_headless_probe --data-dir <directory-with-prm-files> --scripts scripts --ticks 3
```

It chooses a deterministic priced item, spawns a buyer and an NPC, runs the
scenario, prints the resulting state and verifies the save/load round-trip.
Expected last line: `headless: OK`.

Do not commit machine-specific game paths or game data files.

## Next step

Expand `vangers_core` beyond trade: move mech/inventory rules, then replace the
harness entities with real `uvs*` state behind the same `GameplayHooks`
interface.

The complete harness contract is in
[`spec/sim-api.md`](spec/sim-api.md).
