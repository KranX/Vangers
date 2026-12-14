# Vangers Lua and Modding Manual

Status: current implementation reference. This manual describes the scripting
layer as built in the repository (API version `2`, Lua 5.4.8). The layer is
still pre-1.0 and experimental: additive APIs may appear without a version
bump, while removals or semantic changes bump `vangers.api.version`.

This is the practical, task-oriented manual. The normative, code-level
specification lives in [`../../spec/README.md`](../../spec/README.md); when the
two disagree, the source code and the specification win.

## 1. What this manual covers

- the embedded Lua runtime, sandbox, limits and loading rules;
- the global `vangers` host API (`events`, `timer`, `rng`, `save`, `fx`,
  `audio`, `diagnostics`, `require`);
- the read-only gameplay data API (`vangers.content.data`);
- the sealed type registry (`vangers.content.types`);
- the live game bridge (`vangers.world`) and its validated command queue;
- the headless simulation API (`vangers.world`) used by tests and tools;
- mod packaging (`mod.toml`), startup content packs (`[[items]]`, `[[mechs]]`,
  `[[worlds]]`, …), Lua behavior modules and lua object drivers;
- the layout UI bridge (`vangers.ui`) and text catalogs;
- the Lua modules shipped in `scripts/` and the C++ decision bridge;
- persistence formats, limits, compatibility and troubleshooting.

It does **not** document the legacy `iscreen`/`actint` script dialects. They
are frozen during the migration. It also does not document renderer, physics,
terrain, audio playback, input or network transport internals; those stay in
C++.

## 2. What Lua can do

Lua is a gameplay and content layer, not a replacement engine. The following
table is the practical capability matrix.

| Capability | Available | Where |
| --- | --- | --- |
| Read gameplay data (items, mechs, worlds, towns, passages, prices) | yes, read-only | `vangers.content.data` |
| Query the sealed type catalog and content hashes | yes, by default with a data root (`--ext-types=off` disables) | `vangers.content.types` |
| Observe ticks, entities and command results | yes | `vangers.events` |
| React to keyboard/gamepad key transitions | yes, buffered before `pre_tick` | `input.key` event |
| Teleport the player into a loaded town/spot, including another world | yes, player only | `vangers.world.command.teleport` |
| Run delayed/repeating logic | yes | `vangers.timer` |
| Deterministic randomness | yes | `vangers.rng` |
| Persist small values across saves | yes | `vangers.save` |
| Queue validated live mutations (items, trade, movement, devices, weapons, resources) | yes | `vangers.world.command` |
| Spawn/despawn lua objects, effects, sensors, engines, bullets, devices | yes, by default with a data root and sealed packs (`--ext-types=off` disables) | `vangers.world.command.spawn_*` |
| Replicate mod state and run multiplayer modes or side mods | yes, with a compatible server and identical mods on every client | `vangers.net`, `vangers.multiplayer_mode` |
| Add items/mechs/worlds/towns/passages/messages/sounds/music/tabutasks | yes, startup packs | `mods/<name>/content/*.toml` |
| Add lua behavior for new object types | yes | `behavior` module |
| Drive doors, cyclic engines and elevators | yes | `[[engines]]` + behavior |
| Add custom shop stock/prices for data-only items | yes | `[[items]] shop/price/sell_price` |
| Replace UI labels, layouts and screen actions | yes, for ported screens | `scripts/ui/*` |
| Add new UI screens | partially; renderer and actions must be wired in C++/Lua | `vangers.ui` |
| Run headless deterministic scenarios | yes, developer tools/tests | `vangers.world` |
| Request effects and audio | yes, transient intents | `vangers.fx`, `vangers.audio` |
| Add tabutask notifications/conditions | yes, by default with a data root (`--ext-types=off` disables) | `vangers.tabutask` |
| Render, simulate physics, collide, pathfind, play audio, read files, open sockets | no | C++ only |

The C++ side is authoritative. Lua receives copies, read-only proxies and
stable numeric ids. A command return value means "queued", not "applied"; the
result appears on the next tick.

## 3. What Lua cannot do

- No raw `uvs*`, `VangerUnit`, `uvsBunch`, `uvsWorld`, `uvsShop`, `StuffObject`
  or other C++ pointers.
- No filesystem, process, environment, wall-clock, locale or network access.
- No `io`, `os`, `package` or `debug` libraries.
- No `dofile`, `loadfile`, `load`, `print`, `warn`, `collectgarbage`.
- No bytecode loading: text chunks only.
- No direct mutation of C++ tables, inventories, shop lists, sensors, models or
  save files.
- No renderer, terrain, physics, collision, audio playback or input calls.
- No arbitrary off-screen NPC waypoints (the legacy order model stores
  town/spot/world targets, not free points).
- No mutation commands in network games; read-only scripts keep running.
  Network gameplay uses the separate replicated entity channel
  (`vangers.net`), not the local command queue.
- No unbounded work: every protected call has a memory and instruction budget.

## 4. Architecture

```text
Lua script / mod
  |
  |  reads snapshots and read-only data
  |  registers event and timer callbacks
  |  queues validated commands / requests
  v
vangers.events / timer / rng / save / fx / audio / diagnostics / require
vangers.content.data / vangers.content.types
vangers.world (live or headless)
  |
  v
ScriptEngine (Lua 5.4.8, sandbox, budgets)
  |
  v
GameplayHooks / LiveScriptSession / HeadlessWorld
  |
  v
validated command queue -> C++ applies or rejects after the script phase
```

For the live bridge the per-tick order is:

```text
collect actor and shop snapshots
  -> SetActors / SetShop
  -> UpdateTimers
  -> pre_tick
  -> entity.tick for each actor id in ascending order
  -> world.tick
  -> post_tick
  -> apply queued commands
  -> advance multi-world travel routes
  -> emit command.result / command.rejected / typed trade events
```

Consequences:

- every callback in one tick sees the same snapshot;
- commands queued from any event are applied only after `post_tick`;
- a command cannot mutate state halfway through event dispatch;
- `vangers.world.command.results()` during a tick returns the previous tick's
  results;
- a travel command reports "accepted", not "arrived"; watch the next snapshot.

## 5. Hosting modes

| Mode | How it starts | Read API | Write API | Persistence |
| --- | --- | --- | --- | --- |
| Live game | `vangers` (live scripting is on by default; `--scripting=off` disables it) | `vangers.world`, optional `vangers.content.data`/`vangers.content.types` | `vangers.world.command`, `vangers.fx`, `vangers.audio` | `VLS1` blob plus `VSP1` footer appended to the game save |
| Shadow | `vangers --scripting=shadow` | same as live | commands validated and reported as rejected; never applied | same save shape |
| Headless | tool/test creates `ScriptEngine`, `GameData`, `HeadlessWorld` | `vangers.content.data`, `vangers.world` | `vangers.world` command queue | `HeadlessWorld::Save` + `VSS1`/`VRS1`/`VTS1`/`VRM1` bundle |
| Embedded | host creates `ScriptEngine` and registers only what it needs | host-defined | host-defined | caller-owned |

Both live and headless sessions expose `vangers.world`; they are different
adapters over different state models, so scripts must feature-detect
host-specific fields and commands.

## 6. Quick start

### 6.1 Build with scripting

`VANGERS_SCRIPTING` is `ON` by default, so no extra flag is required. Use
`-DVANGERS_SCRIPTING=OFF` only to build without the Lua runtime.

```sh
cmake -S . -B build
cmake --build build
```

### 6.2 Start the live bridge

```sh
./vangers
```

Live scripting is on by default. Use `--scripting=shadow` to validate commands
without applying them, or `--scripting=off` for the legacy no-script runtime.

Useful environment variables:

| Variable | Meaning | Default |
| --- | --- | --- |
| `VANGERS_LIVE_SCRIPT_ROOT` | directory containing `live/init.lua` and `mods/` | auto-detected (`scripts`, `../../scripts`, executable directory) |
| `VANGERS_LIVE_DATA_ROOT` | directory containing `item.prm`, `car.prm`, `worlds.prm`, … | auto-detected (working directory, `data`, `vangers/bin`, executable directory) |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | `on` |
| `VANGERS_SCRIPTING_DOMAINS` | comma-separated command/module domains | all |
| `VANGERS_EXT_TYPES` | `on` publishes `vangers.content.types` and loads startup packs; `off` keeps the legacy save shape | `on` |
| `VANGERS_UI_RENDERER` | `on`/`off` layout renderer | `on` |

`vangers.content.data`, `vangers.content.types`, content packs and tabutask hooks require a
detected or configured data root. Without one the live bridge still publishes
`vangers.world` snapshots and runs Lua modules, but it cannot read `.prm` data or
register new content types.

### 6.3 Minimal live observer

Create `scripts/live/init.lua`:

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.world.actors()) do
		if actor.kind == "player" then
			vangers.log("tick", ev.tick, actor.world, actor.town,
				actor.credits, actor.armor)
		end
	end
end)
```

Run `./vangers`. Live scripting is on by default; the log goes to stderr with a
`[lua] ` prefix.

### 6.4 Minimal mod

```text
scripts/mods/example/
  mod.toml
  main.lua
  content/items.toml   # optional data-only content
```

`mod.toml`:

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content"]
dependencies = []
```

`main.lua`:

```lua
local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("example:beacon", {
		visible_to = "everyone",
		properties = {
			active = { type = "bool" },
		},
	})
end

function mod:start(ctx)
	local beacon = mod:register_object_type("example:beacon")
	beacon:set_model("Bug")
	beacon:on_tick(function(callback_ctx, object, dt_ms)
		callback_ctx.log("tick", object:id(), dt_ms)
	end)
end

return mod
```

With scripting and ext types enabled by default (and a detected or configured
data root), the schema is validated and compiled before the registry is sealed.
The type can be spawned through the live command/object channels; see
[chapter 05](05-modding.md) and the
[mod API specification](../../../spec/mod-api/README.md).

### 6.5 Minimal headless test

```lua
vangers.events.on("world.tick", function(ev)
	for _, entity in ipairs(vangers.world.entities()) do
		vangers.log(entity.name, entity.world, entity.credits)
	end
end)
```

The headless host creates `ScriptEngine`, loads `GameData`, creates
`HeadlessWorld`, registers Lua, loads the scenario and calls
`HeadlessWorld::Tick`. `HeadlessWorld::Tick` does not advance timers by itself;
use `ScriptHost::Tick` or call `ScriptEngine::UpdateTimers`.

## 7. API versioning and feature detection

```lua
if vangers.api.version < 2 then
	error("unsupported Vangers scripting API")
end

local has_data = vangers.content.data ~= nil
local has_types = vangers.content.types ~= nil
local has_game = vangers.world ~= nil
local has_sim = vangers.world ~= nil
```

- `vangers.api.version` is the compatibility contract.
- `vangers.api.engine_version` is informational; do not parse it for feature decisions.
- Optional modules are absent rather than stubbed.
- New fields may appear without a version bump; read them with `~= nil`.
- Error strings are diagnostic text, not a stable machine-readable contract.
  Branch on boolean results and explicit fields.

## 8. Documentation map

| Chapter | Contents |
| --- | --- |
| [`01-runtime.md`](01-runtime.md) | Lua VM, sandbox, limits, loading, events, timers, determinism, reload |
| [`02-host-api.md`](02-host-api.md) | `vangers.log`, diagnostics, events, timer, RNG, save, fx, audio, require, commands |
| [`03-data-and-types.md`](03-data-and-types.md) | `vangers.content.data`, record schemas, `vangers.content.types`, Lua content registry |
| [`04-live-api.md`](04-live-api.md) | live snapshots, world graph, shop, all commands, tabutask hooks, persistence |
| [`05-modding.md`](05-modding.md) | mod layout, `mod.toml`, full content-pack TOML reference, behaviors, lua drivers, save compatibility |
| [`06-ui.md`](06-ui.md) | layout TOML, widget schema, screen actions, text catalogs, renderer bridge |
| [`07-libraries.md`](07-libraries.md) | shipped `scripts/` modules and the C++ decision bridge |
| [`08-cookbook.md`](08-cookbook.md) | complete recipes and troubleshooting |
| [`09-reference.md`](09-reference.md) | limits, formats, environment variables, event/command/type tables |
| [`10-multiplayer.md`](10-multiplayer.md) | replicated entities, authority, visibility, lua modes, side mods, host migration |

Normative references:

- [`../../spec/runtime.md`](../../spec/runtime.md)
- [`../../spec/host-api.md`](../../spec/host-api.md)
- [`../../spec/data-api.md`](../../spec/data-api.md)
- [`../../spec/sim-api.md`](../../spec/sim-api.md)
- [`../../spec/live-api.md`](../../spec/live-api.md)
- [`../../spec/modding.md`](../../spec/modding.md)
- [`../../spec/extensibility.md`](../../spec/extensibility.md)
- [`../../spec/authoring.md`](../../spec/authoring.md)
- [`../../network-mods.md`](../../network-mods.md)

## 9. Terms

| Term | Meaning |
| --- | --- |
| **live bridge** | the adapter that exposes the running `uvsVanger` world as `vangers.world` |
| **headless** | the renderer-free deterministic harness exposed as `vangers.world` |
| **type registry** | the sealed catalog of base and pack-defined types behind `vangers.content.types` |
| **content pack** | startup TOML definitions loaded from `mods/<name>/content/*.toml` |
| **mod** | a directory under `scripts/mods/<name>` with `mod.toml`, an entry module and optional content |
| **behavior module** | a Lua module returning `spawn`/`tick`/`touch`/`destroy`/`device_*` hooks |
| **lua driver** | C++-owned physical object (sensor volume, engine, bullet, device) driven by a behavior module |
| **command** | a validated mutation queued through `vangers.world.command` and applied after the script phase |
| **snapshot** | a plain Lua table copied from the current game state |
| **ext types** | the default type-registry mode that publishes `vangers.content.types` and loads packs; `--ext-types=off` disables it |
