# Headless scripting harness

Status: first working Lua -> hooks -> validated commands -> C++ state loop.
It is a harness, not the full Vangers game core.

## Why

The scripting migration needs a loop that can run without SDL, the renderer,
audio or the RTS runtime. `HeadlessWorld` provides that loop for tests and
future tools, while keeping the same seam the real game will use:

```text
game tick
  -> GameplayHooks::OnEntityTick / OnGameEvent
  -> Lua listeners (vangers.events)
  -> vangers.sim commands
  -> CommandBuffer
  -> validation + state changes in C++
```

## Components

| Component | Role |
| --- | --- |
| `GameplayHooks` | core-side interface for entity/world events |
| `LuaGameplayHooks` | translates hooks into `entity.tick` / `world.tick` events |
| `HeadlessWorld` | small deterministic entities, commands, save/load |
| `CommandBuffer<T>` | queued commands applied after the hook phase |
| `vangers.sim` | Lua read API and command submission |

## Lua API (`vangers.sim`)

Entity events carry `ev.entity.index` and `ev.entity.generation`:

```lua
vangers.events.on("entity.tick", function(ev)
    local entity = vangers.sim.get(ev.entity.index, ev.entity.generation)
    if not entity then
        return
    end
    if entity.kind == "npc" then
        vangers.sim.move(ev.entity.index, ev.entity.generation, entity.x + 1, entity.y)
    end
end)
```

Available functions:

- `vangers.sim.get(index, generation)` — entity snapshot or `nil`;
- `vangers.sim.entities()` — array of snapshots;
- `vangers.sim.move(index, generation, x, y)`;
- `vangers.sim.damage(index, generation, amount)`;
- `vangers.sim.add_item(index, generation, item_name, count)`;
- `vangers.sim.buy(index, generation, town, item_name, count)`.

Snapshots contain `index`, `generation`, `name`, `kind`, `x`, `y`, `armor`,
`credits` and an `inventory` table. Commands are validated and applied after
all entity hooks; a failed command does not partially mutate the entity.

## Scenario

`scripts/headless/scenario.lua` is used by `script_headless_test`:

- moves every entity of kind `npc` one cell to the right per tick;
- makes the `buyer` entity buy two `TEST_GUN` items once.

The test uses synthetic `.prm` fixtures. `script_data_probe` separately runs
the rule shadow checks against a real game data directory.

## Save/load

Two independent pieces are saved:

- `HeadlessWorld::Save()` — entities, handles, inventory and credits;
- `ScriptEngine::SaveState()` — values registered through `vangers.save`.

`HeadlessWorld::Save()` writes a deterministic text format:

```text
VANGERS_HEADLESS 1
<entity count>
<index> <generation> "<name>" "<kind>" <x> <y> <armor> <credits> <inventory count>
"<item>" <count> ...
```

`Load()` restores exact entity handles through `HandleRegistry::Restore()`,
so script/event references remain valid after loading. See
[`state.md`](state.md) for the Lua state format and supported values.

Limitations:

- Lua local upvalues, timers and subscriptions are not saved; persistent values
  must go through `vangers.save`;
- `HeadlessWorld` is not the real world model;
- no networking, renderer, terrain or physics.

## Tests

```sh
ctest --test-dir build -R '^script_headless$' --output-on-failure
```

The test covers:

- entity spawn and Lua event dispatch;
- Lua command submission and C++ validation;
- purchase with sufficient/insufficient credits;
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

Replace `HeadlessWorld` with the real `vangers_core` behind the same
`GameplayHooks` interface. That is the point where the headless harness becomes
the actual game simulation.
