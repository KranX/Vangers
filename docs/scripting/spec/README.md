# Vangers Lua scripting specification

Status: specification of the implemented Lua runtime, host API, data bridge,
headless harness and live game bridge. The whole scripting layer is still
pre-1.0 and experimental; this document is the normative reference for the
current code, not a promise that every detail will survive the migration.

The directory contains two layers:

- **as-built** documents (`runtime.md`, `host-api.md`, `data-api.md`,
  `sim-api.md`, `live-api.md`, `authoring.md`) describe what exists now;
- **target** documents (`scope.md`, `checklist.md`, `migration.md`,
  `extensibility.md`) describe the domains, modules, phases and acceptance
  criteria that have not been implemented yet. `extensibility.md` is the
  plan for adding new entity types without moving rendering or physics out of
  C++; its phase 1 registry is enabled by default and can be turned off with
  `--ext-types=off`.
- the target mod format and Lua mod API are specified in
  [`../../spec/mod-api/README.md`](../../spec/mod-api/README.md); the
  engineering breakdown for that target is in
  [`../../spec/mod-api/12-refactoring-checklist.md`](../../spec/mod-api/12-refactoring-checklist.md).

The target documents are not a contract for current scripts. They exist so a
reader can see the difference between the current API and the full migration
scope. The canonical feature-level status is
[`checklist.md`](checklist.md).

For a task-oriented, example-driven guide in English and Russian, see the
[bilingual manual](../manual/README.md). The manual explains the implemented
surface; this directory remains the normative reference when they differ.

Normative words **MUST**, **MUST NOT**, **SHOULD**, **SHOULD NOT** and **MAY**
are used as described in RFC 2119.

## Scope

This specification covers:

- the embedded Lua runtime, sandbox, resource limits and execution model;
- the global `vangers` host table and its core modules
  (`events`, `timer`, `rng`, `save`, `log`);
- the read-only gameplay data API (`vangers.data`);
- the deterministic headless simulation API (`vangers.sim`, alias
  `vangers.core`);
- the live game API (`vangers.game`) and its validated command queue;
- the C++ embedding interfaces that connect those pieces;
- persistence formats owned by the scripting layer;
- the target migration scope, domain coverage, phases and acceptance criteria;
- authoring, testing and compatibility rules.

It does **not** cover the legacy `iscreen` and `actint` script dialects. They
are frozen during the migration and are not part of the Lua API. It also does
not cover renderer, physics, terrain, audio, input, networking or platform
code; those remain C++ and are not scriptable through this API.

## Runtime identity

| Item | Value |
| --- | --- |
| Language | Lua 5.4 |
| Vendored runtime | Lua 5.4.8 in `lib/lua/` |
| Host API version | `vangers.api_version == 1` |
| Informational version | `vangers.version == "0.1.0"` |
| Script state format | `VSS1`, version 1 |
| Headless world format | `VANGERS_HEADLESS 5` (loads versions 1-5) |
| Build option | `-DVANGERS_SCRIPTING=ON` (default) |

The Lua implementation is PUC-Rio Lua, not LuaJIT. Scripts are compiled to
Lua 5.4 bytecode in memory only; text chunks are loaded, and precompiled
bytecode files are not accepted by the host loader.

## Architecture

```text
Lua script
  |
  |  reads snapshots and data
  |  registers callbacks
  |  submits commands
  v
vangers.events / vangers.timer / vangers.rng / vangers.save / vangers.log
vangers.data                     (read-only .prm bridge)
vangers.sim  or  vangers.game    (host-specific read/command API)
  |
  v
ScriptEngine (Lua 5.4.8, sandbox, limits)
  |
  v
GameplayHooks  ->  C++ game core / headless universe
  |
  v
validated command queue -> C++ applies or rejects after the event phase
```

The C++ side is authoritative. Lua never receives a raw game pointer or a
container index that it can dereference. It receives:

- immutable data records copied or proxied from game data;
- snapshots with plain values;
- stable handles or opaque numeric actor ids;
- commands that the host validates and applies after the script phase.

A command return value means **the command was accepted for validation**, not
that the game state already changed. The result of application is visible in a
later snapshot, through `vangers.game.command.results()` in the live bridge, or
through the host's tick error in the headless harness.

## Hosting modes

| Mode | Bootstrap | Read API | Write API | Persistence |
| --- | --- | --- | --- | --- |
| Headless | Host creates `ScriptEngine`, loads `GameData`, creates `HeadlessWorld`, registers Lua, loads scenario files | `vangers.data`, `vangers.sim` / `vangers.core` | `vangers.sim` command queue | `HeadlessWorld::Save()` plus `ScriptEngine::SaveState()` |
| Live | on by default (`--scripting=on`); `--scripting=off` or `VANGERS_SCRIPTING_MODE=off` restores the legacy runtime. The bridge loads `scripts/live/init.lua` and the enabled modules from `scripts/live/modules.toml` | `vangers.game`, optional `vangers.data` | `vangers.game.command.*` | `VLS1` live state appended to game saves |
| Embedding | Host creates `ScriptEngine` directly and registers only the modules it needs | whatever the host registers | whatever the host exposes | caller-owned |

`vangers.sim` and `vangers.game` are mutually exclusive in normal use. A host
MUST NOT expose both as if they described the same world; they are different
adapters over different state models.

## Namespace summary

| Name | Availability | Purpose |
| --- | --- | --- |
| `vangers.api_version` | always | integer API generation, currently `1` |
| `vangers.version` | always | informational runtime version string |
| `vangers.log(...)` | always | write a line to stderr |
| `vangers.events.on(name, fn)` | always | subscribe to a named event |
| `vangers.events.clear([name])` | always | remove one or all subscriptions |
| `vangers.timer.after(delay, fn)` | always | one-shot tick timer |
| `vangers.timer.every(delay, fn)` | always | repeating tick timer |
| `vangers.timer.cancel(id)` | always | cancel a timer |
| `vangers.rng.*` | always | deterministic named random streams |
| `vangers.save.*` | always | persistent key/value state |
| `vangers.data.*` | when gameplay data is registered | read-only `.prm` data |
| `vangers.sim.*` | headless only | snapshots and commands |
| `vangers.core` | headless only | alias of `vangers.sim` |
| `vangers.game.*` | live only | snapshots and commands |

Scripts MAY add their own tables and functions under `vangers` (for example
`vangers.rules.trade`). They MUST NOT replace host-provided functions or rely
on undocumented internals.

## Execution model in one page

1. The host advances the game by one integer tick.
2. In the standard scheduler, `ScriptEngine::UpdateTimers(tick)` runs all due
   timers.
3. The host emits `entity.tick` for each actor in host-defined order.
4. The host emits `world.tick` once.
5. The host applies queued commands in submission order.
6. The next tick publishes new snapshots.

In the live bridge the order is exactly:

```text
collect actor snapshots
  -> SetActors
  -> UpdateTimers
  -> entity.tick for each actor id in ascending order
  -> world.tick
  -> apply the command queue
  -> publish command results
```

In the headless harness the actor order is the spawn order. `HeadlessWorld`
emits the events but does not advance timers itself; a caller that wants
timers MUST drive `ScriptEngine::UpdateTimers` or use `ScriptHost::Tick`.

## Stability and compatibility

The scripting layer is experimental until it reaches 1.0. Within that status:

- `vangers.api_version` changes when an existing script can stop working.
- Adding new functions, fields or event types does not require a version bump.
- Removing or renaming a function, changing argument meaning, or changing a
  command from accepted-but-async to synchronous requires a version bump.
- Scripts SHOULD feature-detect optional modules and fields:

```lua
if vangers.api_version < 1 then
	error("unsupported scripting API")
end

if vangers.data and vangers.data.item then
	local gun = vangers.data.item("MACHOTINE_GUN_LIGHT")
end
```

- Numeric legacy item and mech `type` values are classes, not unique ids.
  Scripts MUST key persistent data by names unless the API explicitly says
  otherwise.
- Snapshot fields are copied values. Mutating a snapshot table never changes
  the game.
- Error strings are diagnostic text, not a stable machine-readable contract.
  Branch on boolean results and explicit fields, not on exact messages.
- `vangers.save` has its own version and migration story; see
  [`host-api.md`](host-api.md#vangerssave).

## Common pitfalls

- `vangers.game.get(1)` is not guaranteed to be the player. Iterate
  `vangers.game.actors()` or use `ev.entity.index` from `entity.tick`.
- `vangers.data` proxies are not enumerable with `pairs` or `#`. Use count
  functions and numeric indexes for worlds/towns/passages, and explicit names
  for items/mechs.
- A `true` command result means "queued", not "applied". Observe the next
  snapshot or `vangers.game.command.results()`.
- Live actor ids are process-local and not stable across sessions.
- Live `buy`/`sell` require the player and an open shop screen; `set_stage`
  requires the shop to be closed.
- Live `move`/`enter_town`/`travel` need an actor with a live `VangerUnit`;
  they order the unit and do not teleport it. `travel` reports accepted, not
  arrived; watch the snapshot.
- `HeadlessWorld::Tick` does not advance timers; use `ScriptHost` or call
  `ScriptEngine::UpdateTimers` yourself.

## Documentation map

| Document | Contents |
| --- | --- |
| [`runtime.md`](runtime.md) | Lua VM, sandbox, limits, loading, events, errors, determinism, C++ embedding |
| [`host-api.md`](host-api.md) | `vangers.log`, `events`, `timer`, `rng`, `save`, versioning |
| [`data-api.md`](data-api.md) | complete `vangers.data` schema and read-only semantics |
| [`sim-api.md`](sim-api.md) | `vangers.sim` snapshots, commands, headless save format |
| [`live-api.md`](live-api.md) | `vangers.game` snapshots, unit state, shop item/mech trade, movement orders, command queue, live limitations |
| [`checklist.md`](checklist.md) | canonical feature-level done/partial/planned/out checklist |
| [`scope.md`](scope.md) | target domains, module map, current-vs-target coverage and out-of-scope boundaries |
| [`migration.md`](migration.md) | phases, prerequisites, shadow testing, save/RNG/replay rules, acceptance criteria |
| [`authoring.md`](authoring.md) | style, determinism, persistence patterns, tests, migration checklist |

Related background documents:

- [`../core.md`](../core.md) — renderer-free core and shop rules;
- [`../data.md`](../data.md) — shorter data-bridge guide;
- [`../headless.md`](../headless.md) — headless harness guide;
- [`../live.md`](../live.md) — live bridge guide;
- [`../state.md`](../state.md) — `vangers.save` format notes;
- [`../../../game-logic-scripting-plan.md`](../../../game-logic-scripting-plan.md)
  — migration plan and phase status.

## Minimal examples

### Live observer

Save as `scripts/live/init.lua`; scripting is on by default, so no command-line
flag is required (use `--scripting=off` to disable it):

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.game.actors()) do
		if actor.kind == "player" then
			vangers.log("tick", ev.tick, actor.world, actor.credits)
		end
	end
end)
```

See [`live-api.md`](live-api.md) for the full live contract.

### Headless command

```lua
vangers.events.on("entity.tick", function(ev)
	local entity = vangers.sim.get(ev.entity.index, ev.entity.generation)
	if entity and entity.kind == "npc" then
		vangers.sim.move(ev.entity.index, ev.entity.generation, entity.x + 1, entity.y)
	end
end)
```

See [`sim-api.md`](sim-api.md) for the complete command reference.

## What is deliberately not exposed

- raw `uvs*`, `VangerUnit`, `uvsBunch`, `uvsWorld` or `uvsShop` pointers;
- filesystem, process, network, environment or clock access;
- dynamic native libraries, FFI, C modules or bytecode loading;
- direct mutation of C++ tables, inventories or shop lists;
- renderer, terrain, physics, audio, input and network state;
- arbitrary Lua upvalue, timer or subscription serialization.

The live bridge does not expose arbitrary off-screen `move`/waypoint orders;
the legacy sleeping-NPC order model stores town/spot/world targets, so
waypoints are a post-migration feature (ADR-0002). Item/mech trade, movement,
town entry, travel, energy/oxygen commands, read-only unit state,
sleeping-NPC travel/town orders and live save-state persistence are available.
The headless harness does not expose renderer, physics or the full
world generation.
