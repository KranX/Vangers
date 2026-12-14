# Authoring, testing and migration rules

This document is the practical guide for writing Lua gameplay code that fits
the runtime and survives the migration. The normative API details live in the
other spec documents; this one covers conventions, patterns and the test
process.

## 1. File layout

Current layout:

```text
scripts/
  rules/        gameplay formulas and parity rules
  headless/     deterministic harness scenarios
  live/         live bridge entry point
  core/         host initialization and shared helpers
  data/         generated/curated data modules (planned)
  universe/     shop/quest helpers; world, escave, vanger state machines (planned)
  ai/           AI decisions
  ui/           screen flow (planned)
  dialogs/      diagen comparisons, luck checks, answer/variant selection, cell scan, grid flow, phrase expansion and special phrase selection; access logic (planned)
  mods/         user mods (planned)
```

Rules:

- The host loads files explicitly or through `vangers.api.require`. Use the loader
  for modules with dependencies; a manifest is optional.
- The live entry point is `scripts/live/init.lua`; the ordered gameplay module
  list is `scripts/live/modules.toml`.
- A module SHOULD extend the `vangers` namespace rather than create unrelated
  globals:

```lua
vangers.rules = vangers.rules or {}
vangers.rules.trade = vangers.rules.trade or {}
```

- A module MUST be safe to execute twice. `ScriptHost::ReloadAll()` clears
  subscriptions and timers, then re-executes files in order. Global tables may
  already exist.
- Do not rely on a particular file order for shared state. If one module needs
  another, the host MUST load the dependency first or the module MUST guard
  itself.
- Do not write into `vangers.content.data` or replace host modules.

## 2. Data and identifiers

### 2.1 Key by name

Legacy item and mech `type` values are classes, not unique ids. Several names
share a type. Therefore:

- use item and mech names as the primary key;
- use names in saved data, logs and cross-references;
- use numeric `type` only when a legacy API explicitly expects a class;
- never assume `vangers.content.data.item(3)` identifies one specific item.

```lua
local item = vangers.content.data.item("MACHOTINE_GUN_LIGHT")
if item then
	local size = item.size
end
```

### 2.2 Treat data as immutable

`vangers.content.data` collection records are read-only proxies; lookup functions
return copies. Either way, scripts MUST NOT mutate returned tables. Build your
own derived tables instead:

```lua
local cache = {}
local name = "RUBBOX"
local item = vangers.content.data.item(name)
if item then
	cache[name] = { size = item.size, param1 = item.param1 }
end
```

### 2.3 Do not enumerate proxies with `pairs`

Proxy collections do not support `pairs`, `next` or `#`. `ipairs` follows the
proxy's `__index` and works for the numeric `worlds`, `towns` and `passages`
arrays, but not for `items`/`mechs`, which have no numeric keys. Prefer explicit
counts and indexes. Use:

- `item_count()`/`mech_count()` only as counts, not as an enumeration index for
  `items`/`mechs` (they have no numeric keys);
- `world_count()` + `worlds[i]`;
- `town_count()` + `towns[i]`;
- `passage_count()` + `passages[i]`;
- explicit name lists for items and mechs.

Do not write generic `for name, record in pairs(vangers.content.data.items)` loops; they
will see an empty proxy.

## 3. Events

### 3.1 Keep callbacks small

Callbacks run synchronously on the game thread. A slow callback delays the
tick. Do expensive work at load time, not per tick:

```lua
local town_names = {}
for i = 1, vangers.content.data.town_count() do
	town_names[i] = vangers.content.data.towns[i].name
end
```

### 3.2 Do not assume callback order across events

Within one event, callbacks run in registration order. Across events, the host
controls the order (`entity.tick` before `world.tick`). Do not rely on one
entity's callback running before another entity's callback; use per-entity
state or a `world.tick` pass.

### 3.3 Guard stale handles

Headless handles can become stale; live actors can disappear between ticks.

```lua
vangers.events.on("entity.tick", function(ev)
	local entity = vangers.world.get(ev.entity.index, ev.entity.generation)
	if not entity then
		return
	end
	-- ...
end)
```

```lua
vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	if not actor then
		return
	end
	-- ...
end)
```

### 3.4 Do not register unbounded callbacks

Each `ReloadAll` clears subscriptions, but repeated `on` calls inside a tick or
a timer will accumulate callbacks. Register once during module initialization.

## 4. Commands

### 4.1 A true return is not success

Both APIs return `true` when a command is queued or submitted. The state change
happens later.

Headless:

```lua
vangers.world.move(index, generation, x, y)
-- Read the next snapshot to see the result.
```

Live:

```lua
local ok = vangers.world.command.buy(actor_id, "RUBBOX", 1)
-- ok only means "queued".
```

For live commands, inspect the next tick's results:

```lua
vangers.events.on("world.tick", function()
	for _, result in ipairs(vangers.world.command.results()) do
		if not result.applied then
			vangers.log("command rejected", result.type, result.error)
		end
	end
end)
```

### 4.2 Validate before submitting

The host validates authoritatively, but a script should avoid obvious invalid
commands:

```lua
local shop = vangers.world.shop()
if shop.open then
	local ok, err = vangers.world.command.buy(actor_id, "RUBBOX", 1)
	if not ok then
		vangers.log("not queued", err)
	end
end
```

### 4.3 Respect the command phase

Do not expect a command submitted from one entity callback to be visible to a
later entity callback in the same tick. All commands are applied after
`world.tick`.

If a tick depends on the result of a command, split it across ticks:

```text
tick N: submit command
tick N+1: observe snapshot/result, decide next step
```

### 4.4 Do not mix live trades with manual dragging

Live buy/sell mutations operate on the prepared shop ActInt lists. Manual
dragging in the shop UI mutates the same lists. Mixing both in one shop session
can invalidate assumptions. Pick one mode per session.

## 5. Randomness and determinism

- Use `vangers.rng`, never `math.random` (removed).
- Use separate named streams for separate systems.
- Seed explicitly when a replay must reproduce a sequence.
- Do not use `os.time`, `os.clock` or wall-clock time; they are unavailable.
- Do not iterate hash tables when order affects gameplay. Lua `pairs` order is
  unspecified.
- Use integer math for counts, prices, coordinates and ids.
- Avoid accumulating floating-point values where an integer counter works.

Recommended pattern:

```lua
local rng = vangers.rng.stream("loot")
rng:seed(0x12345678)

local function roll(limit)
	return rng:int(limit)
end
```

The live bridge persists modern and legacy RNG streams automatically inside the
`VLS1` save blob. For headless saves, custom containers or direct `SaveState()`
use, save the state explicitly:

```lua
vangers.save.set("rng.loot", vangers.rng.get_state("loot"))
-- Restore:
local state = vangers.save.get("rng.loot")
if state then
	vangers.rng.set_state("loot", state)
end
```

## 6. Persistence

### 6.1 Save only small flags

`vangers.save` is for gameplay flags, counters, quest steps and short lists. Do
not save:

- copies of `vangers.content.data` records;
- per-tick snapshots;
- live actor ids or headless handles as long-term identity;
- functions, closures or metatables;
- large caches or logs.

Use namespaced keys (`quest.main.step`, `mod.example.enabled`) to avoid
collisions between modules, and keep values small.

### 6.2 Version your schema

```lua
local schema = vangers.save.get("schema") or 1

if schema < 2 then
	local quest = vangers.save.get("quest") or {}
	vangers.save.set("quest", {
		step = quest.step or 1,
		visited = quest.visited or {},
	})
	vangers.save.set("schema", 2)
	schema = 2
end
```

### 6.3 Keep identity stable

Save names, not indices:

```lua
-- Good
vangers.save.set("home_town", "Podish")

-- Bad: a headless index or live actor id is not stable across sessions
vangers.save.set("home_town_id", 7)
```

### 6.4 Remember what is not saved

Timers, subscriptions, RNG state, globals and local variables are not
serialized. On restore, re-register callbacks and timers, reseed or restore RNG
manually, and reconstruct derived tables from names.

## 7. Error handling

- Use `pcall`/`xpcall` around optional or third-party work so one failure does
  not abort the whole event.
- Do not swallow errors silently in gameplay code; log them with context.
- A live event/timer error disables the live bridge for the process. Be
  conservative in live callbacks.
- A headless event error fails the tick; the test/tool decides whether to
  continue.
- `error` strings are diagnostic, not stable API. Branch on booleans and
  explicit fields.

Example:

```lua
local ok, err = pcall(function()
	-- optional rule
end)
if not ok then
	vangers.log("rule failed", err)
end
```

## 8. Performance

- Build lookup tables and caches at load time, not per tick.
- Avoid creating large temporary tables in `entity.tick`.
- Avoid logging every tick in production; `vangers.log` writes synchronously.
- Respect the memory cap and instruction budget; a runaway loop raises an
  error, but it still blocks the game thread until the budget is exhausted.
- Live snapshots are rebuilt every tick. Do not retain them as live state or
  copy them into a growing list.
- The live command queue is limited to 64 commands per tick; batch decisions
  before submitting.
- Headless actor iteration is spawn order; keep spawn order stable for replay.

## 9. Security

Scripts are trusted content loaded by the host. The sandbox removes filesystem,
process, network and clock access, but it is not a substitute for validating
commands:

- never trust Lua-side validation as authoritative;
- the host MUST re-check actor existence, item existence, counts, credits,
  stock, capacity and network state;
- do not expose raw pointers, host paths or secrets to Lua;
- do not add native bindings that bypass the command queue without a separate
  security review;
- treat script error text and logs as untrusted input when displaying them.

## 10. Testing

### 10.1 Shadow rules first

When migrating a C++ rule to Lua, add a C++ reference implementation and a
Lua shadow function, then compare them over fixtures before switching gameplay
to the Lua path. The current examples are:

- `scripts/rules/items.lua` — item stowage, effect timers, hypnotise scale,
  weapon slot selection, weapon rate, low-ammo latch, gun fire gate and ammo
  reload choice;
- `scripts/rules/mechs.lua` — mech durability;
- `scripts/rules/bullets.lua` — bullet impact effect requests (water/dust
  particles, crater, fireball, laser explosion);
- `scripts/rules/devices.lua` — device install/detach, trap, door, impulse and
  sign-play sensor rules;
- `scripts/rules/trade.lua` — price lookup, affordability, legacy shop RNG
  call-order helpers;
- `scripts/rules/economy.lua` — mech trade brackets, reward/luck formulas,
  rating promotion and game placement prizes, home arrival outcomes, tabutask
  luck changes, treasure theft/delivery, passenger-sale revenge, thief arrest
  and sell-move selection;
- `scripts/rules/clock.lua` — second/minute/hour/day clock and event flags for
  dominance, resources, mech marks and tabutask restore;
- `scripts/ai/profile.lua` — InitAI shape/profile action, items and ordered AI
  factors;
- `scripts/universe/shop.lua` — stock plan expansion, stock quantity, poponka
  index, item price formula, tabutask/passenger offer decisions and automatic
  weapon/ammo restock;
- `scripts/universe/world_items.lua` — world item stack count and escave/spot
  placement;
- `scripts/universe/quests.lua` — tabutask kill/shot/race matchers, delivery
  completion, sale luck, counters, VANGER-target status transitions and
  cult-game harvest/race rewards including finish placement updates;
- `scripts/universe/bunch.lua` — bunch tick, next/previous-stage selection,
  next-game stage scan, real-hunter start, cirt decay, cirt distribution, cirt
  sale scoring and cult-game entry eligibility;
- `scripts/universe/dolly.lua` — dolly motion/tail marks, cirt capture
  strength, quant status guard and active target choice;
- `scripts/universe/fly_farmer.lua` — fly farmer lifetime, corn stack,
  recipient rules and post-move grow/remove/speed decisions;
- `scripts/universe/world.lua` — ChainMap route-hop decoding, cirt chase
  decisions, town passenger-wait updates and escave mech-availability marks;
- `scripts/universe/vanger.lua` — vanger event action/status/timer table,
  bunch-slave/caravan/ranger/thief escave/spot sleep decisions, tabutask sleep
  choice and jump color/shape reassignment.

The `script_rule_shadow` test runs both sides over synthetic fixtures;
`script_data_probe` runs the same checks against a real data directory.
`script_shop_shadow`, `script_world_item_shadow`, `script_quest_shadow` and
`script_theft_shadow` compare the economy/quest helper grids with their C++
references.
`script_live_shadow` feeds the prepared live shop/ActorState snapshot through
the Lua trade rules and compares them with the C++ reference values.
`script_live_replay` runs a live session twice with RNG-driven commands and
compares per-tick `vangers.world.state_hash()` values, script state and world
snapshots.

### 10.2 Focused test commands

```sh
# Full scripting/game-core set
ctest --test-dir build -R '^(script_|uvs_|core_)' --output-on-failure

# Engine/runtime
ctest --test-dir build -R '^(script_engine|script_host|script_command|script_handle)$'

# Data and shadow rules
ctest --test-dir build -R '^(core_scripting_config|script_game_data|script_rule_shadow|script_live_shadow|script_legacy_rules|script_economy_shadow|script_energy_shadow|script_combat_shadow|script_armor_shadow|script_devices_shadow|script_diagnostics|script_module|script_reward_shadow|script_items_shadow|script_save_schema|script_sensor_shadow|script_bunch_shadow|script_dolly_shadow|script_fly_farmer_shadow|script_world_shadow|script_dialog_shadow|script_diagen_shadow|script_vanger_shadow|script_bullet_shadow|script_combat_replay|script_ai_profile|script_clock_shadow|script_perception|script_live_reload|script_commands|script_runtime_state|script_phases|script_replay_metadata|script_events|script_shop_shadow|script_quest_shadow|script_theft_shadow|script_world_item_shadow)$'

# Headless world, RNG/order replay, AI and scale
ctest --test-dir build -R '^(script_headless|script_headless_save|script_ai_headless|script_replay|core_rng|core_universe|core_universe_scale)$'

# Live session, replay and live trade helpers
ctest --test-dir build -R '^(script_live_session|script_live_replay|uvs_live_inventory|uvs_live_resources|uvs_live_trade)$'
```

### 10.3 Real-data probe

Use a local game data directory; do not commit that path or the data files:

```sh
cmake --build build --target script_data_probe
build/tests/script_data_probe --data-dir <game-data-dir> --scripts scripts
```

Expected final line: `shadow rules: OK`.

### 10.4 Deterministic replay

For headless changes, verify:

- two fresh runs with the same scripts and ticks produce the same snapshots;
- world save and `vangers.save` state round-trip;
- a restored session continues identically;
- byte-identical replay of world and script state (the existing
  `script_headless` test covers this);
- `SaveHeadlessState()` bundles the world, script registry and RNG streams and
  restores them together (`script_headless_save`);
- named RNG streams, saved stream states and RNG-driven order commands replay
  identically (`script_replay`);
- the Lua RNG sequence matches the shared `core::rng` implementation
  (`script_engine`, `core_rng`);
- legacy `RND()` call orders use `vangers.rng.legacy` streams and match
  `core::LegacyRandom` from the same state (`script_engine`, `core_rng`);
- live sessions fed the same snapshots and scripts produce the same
  `vangers.world.state_hash()` sequence, script state and world state
  (`script_live_replay`);
- the live `vangers.save` registry and RNG streams round-trip through a fresh VM
  (`script_live_session`), and old game saves without a `VLS1` blob still load;
- 1000-NPC AI/order replay is hash-identical across fresh runs and stays inside
  the p99/total budgets (`core_universe_scale`).

### 10.5 Live smoke test

Run the game with a harmless `live/init.lua`. The script and data roots are
auto-detected in a normal checkout; the environment variables below are only
needed for a non-standard layout:

```sh
VANGERS_LIVE_DATA_ROOT=<game-data-dir> \
VANGERS_LIVE_SCRIPT_ROOT=scripts \
./vangers --scripting=shadow
```

Shadow mode is the safe choice for smoke tests: scripts and snapshots run, but
their commands are rejected instead of mutating the game. Scripting is on by
default; use `--scripting=shadow` while validating a new script.

## 11. Migration status

| Area | Status |
| --- | --- |
| Lua runtime, sandbox, events, timers, RNG, save | implemented |
| Shared deterministic RNG core (`core::rng`) | implemented |
| Byte-identical headless replay | implemented |
| Live trade rule shadow over snapshots | implemented |
| `.prm` data bridge | implemented |
| Headless actors, movement, inventory, town travel | implemented |
| Headless shop and trade | implemented |
| Live read-only snapshots | implemented |
| Live item add/remove | implemented |
| Live item buy/sell | implemented (shop screen required) |
| Live mech buy/sell | implemented (shop screen required; live trade-in/raffa semantics) |
| Live bunch stage | implemented (shop closed) |
| Live movement, enter town, travel | implemented for live `VangerUnit` actors |
| Live off-screen NPC universe travel/enter town | implemented for sleeping/docked NPCs |
| Live save/load of script state | not implemented |
| UI, dialogs, quests, sensor/AI event streams | not implemented |

`vangers_core` remains renderer-free. The live bridge is an adapter over the
legacy `uvs` state, not a second source of truth.

## 12. Review checklist

Before merging a scripting change:

- [ ] No legacy `iscreen`/`actint` DSL was extended.
- [ ] No new native pointer or mutable C++ container is exposed to Lua.
- [ ] New commands validate on the C++ side and apply atomically, or document
      why they cannot.
- [ ] Names, not legacy `type` classes, are used as stable keys.
- [ ] New data fields are read-only or clearly documented as copies.
- [ ] New persisted values fit the `vangers.save` limits and have a schema
      plan.
- [ ] Timers/subscriptions are re-registered after reload.
- [ ] Randomness uses `vangers.rng` and deterministic streams.
- [ ] Gameplay decisions do not depend on `pairs` order.
- [ ] A shadow/reference or integration test covers the new rule.
- [ ] The headless save/load path still round-trips.
- [ ] Live changes were smoke-tested with `--scripting=shadow` or
  `--scripting=on` plus the relevant `--script-domain` flags.
- [ ] Documentation under `docs/scripting/` and this spec are updated.
- [ ] No machine-specific game paths or game data files are committed.
