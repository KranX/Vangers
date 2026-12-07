# Gameplay data API (`vangers.data`)

Status: first read-only data bridge for the scripting migration. The legacy
C++ structures remain the source of truth; Lua receives immutable proxies.

## Sources

`GameData::LoadDirectory()` reads the existing legacy `.prm` files from a game
data directory:

| File | Contents |
| --- | --- |
| `item.prm` | item names and classes, steeler types, size/count, params |
| `car.prm` | mech names/types, prices, slot boxes, movement/combat stats |
| `worlds.prm` | world names and size powers |
| `escaves.prm` | escave names, worlds, positions, traded goods and target towns |
| `spots.prm` | spot names, worlds, positions, traded goods and target towns |
| `bunches.prm` | escave bios, cycle counts and cycle names |
| `passages.prm` | directed world links and entry positions |
| `price.prm` | per-town item buy/sell prices |

`escaves.prm`, `spots.prm`, `bunches.prm` and `passages.prm` are optional for
tools that only need items/mechs/prices; when present, trade lists are linked
into per-town demands (`Pgood`) and world travel follows the passage graph.

The loader is deliberately independent from the game's global tables, so it can
be used by headless tests and tools without starting the renderer or the full
game.

## C++ usage

```cpp
vangers::script::GameData data;
std::string error;
if (!data.LoadDirectory(data_directory, &error)) {
    // report error
}

vangers::script::ScriptEngine engine;
engine.Initialize();
data.RegisterLua(engine, &error);
```

`RegisterLua()` installs `vangers.data` into an initialized engine. The
`GameData` object must outlive the Lua state.

## Lua API

```lua
-- Counts
vangers.data.item_count()
vangers.data.mech_count()
vangers.data.world_count()
vangers.data.town_count()
vangers.data.passage_count()

-- Lookup by stable name (recommended)
local gun = vangers.data.item("MACHOTINE_GUN_LIGHT")
local mech = vangers.data.mech("OxidizeMonk")
local world = vangers.data.world("Fostral")

-- Mods may add items after registration:
vangers.data.define_item({
	name = "MOD_CORN", type = 120, size = 1, count = 1,
	steeler_full = 4, steeler_empty = 2, param1 = 7, param2 = 9,
})
assert(vangers.data.item("MOD_CORN").param2 == 9)

-- Legacy `#define` data can be converted once:
--   legacy_script_import data/actint/items.inc scripts/data/items.lua
local town = vangers.data.town("Podish")
local passage = vangers.data.passage("Fostral", "Glorx")

-- Read-only tables, keyed by name
vangers.data.items.MACHOTINE_GUN_LIGHT.size
vangers.data.mechs.OxidizeMonk.max_armor
vangers.data.worlds.Fostral.x_size
vangers.data.towns.Podish.bios
vangers.data.passages.F2G.to_world
vangers.data.prices.Podish.MACHOTINE_GUN_LIGHT.buy

-- Price helpers
local price = vangers.data.price("Podish", "MACHOTINE_GUN_LIGHT")
-- price.buy, price.sell, or nil when the pair is not priced
```

### Item fields

`name`, `type`, `steeler_full`, `steeler_empty`, `size`, `count`, `param1`,
`param2`.

**Important:** `item.type` is a legacy item class, not a unique identifier.
Several items share the same type. Use the item name; numeric lookup is kept
only as a best-effort convenience and returns the first matching class entry.

### Mech fields

`name`, `type`, `price`, `sell_price`, `box` (1-based array of 4), `max_speed`,
`max_armor`, `max_energy`, `delta_energy`, `drop_energy`, `drop_time`,
`max_fire`, `max_water`, `max_oxigen`, `max_fly`, `max_damage`, `max_teleport`,
`category` (`0` main, `1` ruffa, `2` constructor).

Mech types are not guaranteed to be unique across categories either; prefer
names.

### World fields

`name`, `x_power`, `y_power`, `x_size`, `y_size` (`x_size = 1 << x_power`).

### Town fields

`name`, `world`, `kind` (`0` escave, `1` spot), `kind_name` (`"escave"` or
`"spot"`), `x`, `y`, `treasure`, `bios`, `cycle_count`, `cycle_names`
(1-based array), `trades` (1-based array of `{item, target_town}`) and
`demands` (1-based array of item names).

`trades` is the town's `Ptrade` list: goods it sells into another town.
`demands` is the linked `Pgood` list: goods another town delivers here. These
are the lists the legacy shop used for trade coefficients and demand pricing.

### Passage fields

`name`, `from_world`, `to_world`, `x`, `y`. Passages are directed; use
`vangers.data.passage(from_world, to_world)` for a direct lookup.

### Read-only semantics

The top-level `vangers.data` table, its collections and the named records
inside collections are read-only proxies: normal writes and new keys raise a
Lua error. The lookup functions (`item`, `mech`, `world`, `town`, `passage`,
`price`) return fresh plain tables, so changing those copies does not affect
C++ data or later lookups. Nested arrays such as `mech.box`, `town.cycle_names`,
`town.trades` and `town.demands` are also plain tables copied at registration.

The proxy collections are not enumerable with `pairs` or `#`; use the count
functions and 1-based numeric indexes for `worlds`, `towns` and `passages`.
`items` and `mechs` have no numeric index, so scripts must use known names.
Treat every returned table as immutable. See the
[full scripting specification](spec/README.md) for the exact proxy behavior.

## Rules and shadow tests

The first migrated rules live in `scripts/rules/`:

- `items.lua` — `vangers.rules.items.stowage(item_name)`;
- `mechs.lua` — `vangers.rules.mechs.durability(mech_name)`;
- `trade.lua` — `buy_price`, `sell_price`, `total`, `can_buy`.

These are deliberately small parity rules: they prove data access, error
isolation and C++/Lua agreement before real gameplay formulas move. The
`script_rule_shadow` test runs the same formulas in C++ and Lua over every
synthetic fixture entry. The developer probe does the same against a real game
data directory.

## Manual probe

Build `script_data_probe` and point it at a directory containing the four
`.prm` files. The tool does not need the renderer or the game executable:

```sh
cmake --build build --target script_data_probe
build/tests/script_data_probe --data-dir <directory-with-prm-files> --scripts scripts
```

Expected last line: `shadow rules: OK`. The tool prints item/mech/world counts,
the first shop scenario and any C++/Lua mismatch.

Do not commit machine-specific game paths or game data files.

## Tests

```sh
ctest --test-dir build -R '^script_' --output-on-failure
```

Relevant tests:

- `script_game_data` — loader and Lua binding against synthetic fixtures;
- `script_rule_shadow` — C++/Lua parity and a headless shop scenario.

## Not implemented yet

- full `vangers_core`/headless integration with the real game world;
- real gameplay formulas beyond the parity rules;
- migration/schema hooks for `vangers.save`; Lua upvalues, timers and
  subscriptions are still not serialized;
- runtime-generated shop price words for prices outside the headless harness
  (see [`core.md`](core.md));
- live mech assortment/world-generation parity (the core uses an explicit
  assortment);
- UI and dialog data.

The `GameplayHooks`/command seam is implemented in the headless harness; see
[`headless.md`](headless.md).
