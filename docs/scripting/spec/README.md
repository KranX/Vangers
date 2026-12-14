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
- the schema 2 mod format and Lua mod API (revision 6) are specified in
  [`../../spec/mod-api/README.md`](../../spec/mod-api/README.md); the
  implemented stages and checks are tracked in
  [`../../spec/mod-api/12-refactoring-checklist.md`](../../spec/mod-api/12-refactoring-checklist.md).

The mod API revision 6 is implemented: schema 2 `mod.toml`, `mod:init` /
`mod:start`, `mod_schema`, `ctx` gating, `lua` modes, `ObjectType` / `Object`
handles, `properties`, `access`, `settings`, `slot` and `view`. The target
documents in this directory remain broader plans for domains that are still
partial; the canonical feature-level status is [`checklist.md`](checklist.md).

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
- the read-only gameplay data API (`vangers.content.data`, `vangers.content.types`);
- the deterministic headless simulation API (`vangers.world`);
- the live game API (`vangers.world`) and its validated command queue;
- the schema 2 mod lifecycle (`mod:init`, `mod:start`, `ctx` and `mod_schema`);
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
| Host API version | `vangers.api.version == 2` |
| Informational version | `vangers.api.engine_version == "0.2.0"` |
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
vangers.content.data                     (read-only .prm bridge)
vangers.world                      (host-specific read/command API)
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
later snapshot, through `vangers.world.command.results()` in the live bridge, or
through the host's tick error in the headless harness.

## Hosting modes

| Mode | Bootstrap | Read API | Write API | Persistence |
| --- | --- | --- | --- | --- |
| Headless | Host creates `ScriptEngine`, loads `GameData`, creates `HeadlessWorld`, registers Lua, loads scenario files | `vangers.content.data`, `vangers.world` | `vangers.world` command queue | `HeadlessWorld::Save()` plus `ScriptEngine::SaveState()` |
| Live | on by default (`--scripting=on`); `--scripting=off` or `VANGERS_SCRIPTING_MODE=off` restores the legacy runtime. The bridge loads `scripts/live/init.lua` and the enabled modules from `scripts/live/modules.toml` | `vangers.world`, optional `vangers.content.data` | `vangers.world.command.*` | `VLS1` live state appended to game saves |
| Embedding | Host creates `ScriptEngine` directly and registers only the modules it needs | whatever the host registers | whatever the host exposes | caller-owned |

`vangers.world` is provided by exactly one host adapter at a time (headless or
live). A host MUST NOT expose both as if they described the same world; they are
different adapters over different state models.

## Namespace summary

| Name | Availability | Purpose |
| --- | --- | --- |
| `vangers.api.version` | always | integer API generation, currently `2` |
| `vangers.api.engine_version` | always | informational runtime version string |
| `vangers.api.require(name)` | after `ScriptHost` installs it | deterministic module loader |
| `vangers.log(...)` | always | write a line to stderr |
| `vangers.diagnostics.*` | always | stats, profile, counters, metrics, deprecated |
| `vangers.events.on(name, fn)` | always | subscribe to a named event |
| `vangers.events.clear([name])` | always | remove one or all subscriptions |
| `vangers.timer.after(delay, fn)` | always | one-shot tick timer |
| `vangers.timer.every(delay, fn)` | always | repeating tick timer |
| `vangers.timer.cancel(id)` | always | cancel a timer |
| `vangers.rng.*` | always | deterministic named random streams |
| `vangers.save.*` | always | persistent key/value state |
| `vangers.mods.<name>` | when schema 2 mods are loaded | read-only published mod tables |
| `vangers.content.*` | when gameplay data is loaded | read-only data/types/packs/text/toml |
| `vangers.world.*` | headless or live | host-specific snapshots and commands |
| `ctx.*` | mod `mod:start` / callbacks | capability-gated schema 2 mod context |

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

The scripting layer is experimental until it reaches 1.0. Within that status
the host API is `vangers.api.version == 2` (`vangers.api.engine_version ==
"0.2.0"`):

- `vangers.api.version` changes when an existing script can stop working.
- Adding new functions, fields or event types does not require a version bump.
- Removing or renaming a function, changing argument meaning, or changing a
  command from accepted-but-async to synchronous requires a version bump.
- Scripts SHOULD feature-detect optional modules and fields:

```lua
if vangers.api.version < 2 then
	error("unsupported scripting API")
end

if vangers.content.data and vangers.content.data.item then
	local gun = vangers.content.data.item("MACHOTINE_GUN_LIGHT")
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

- `vangers.world.get(1)` is not guaranteed to be the player. Iterate
  `vangers.world.actors()` or use `ev.entity.index` from `entity.tick`.
- `vangers.content.data` proxies are not enumerable with `pairs` or `#`. Use count
  functions and numeric indexes for worlds/towns/passages, and explicit names
  for items/mechs.
- A `true` command result means "queued", not "applied". Observe the next
  snapshot or `vangers.world.command.results()`.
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
| [`data-api.md`](data-api.md) | complete `vangers.content.data` schema and read-only semantics |
| [`sim-api.md`](sim-api.md) | `vangers.world` snapshots, commands, headless save format |
| [`live-api.md`](live-api.md) | `vangers.world` snapshots, unit state, shop item/mech trade, movement orders, command queue, live limitations |
| [`modding.md`](modding.md) | schema 2 mods, content packs, behavior, Lua types |
| [`../../spec/mod-api/README.md`](../../spec/mod-api/README.md) | revision 6 target mod API (`mod.toml`, `mod:init`/`mod:start`, `ctx`, objects, modes) |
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
	for _, actor in ipairs(vangers.world.actors()) do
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
	local entity = vangers.world.get(ev.entity.index, ev.entity.generation)
	if entity and entity.kind == "npc" then
		vangers.world.move(ev.entity.index, ev.entity.generation, entity.x + 1, entity.y)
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
