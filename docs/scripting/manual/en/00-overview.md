# Vangers Lua and Modding Manual

Status: current implementation reference. This manual describes the scripting
layer as built in the repository (API version `1`, Lua 5.4.8). The layer is
still pre-1.0 and experimental: additive APIs may appear without a version
bump, while removals or semantic changes bump `vangers.api_version`.

This is the practical, task-oriented manual. The normative, code-level
specification lives in [`../../spec/README.md`](../../spec/README.md); when the
two disagree, the source code and the specification win.

## 1. What this manual covers

- the embedded Lua runtime, sandbox, limits and loading rules;
- the global `vangers` host API (`events`, `timer`, `rng`, `save`, `fx`,
  `audio`, `diagnostics`, `require`);
- the read-only gameplay data API (`vangers.data`);
- the sealed type registry (`vangers.types`);
- the live game bridge (`vangers.game`) and its validated command queue;
- the headless simulation API (`vangers.sim`) used by tests and tools;
- mod packaging (`mod.toml`), startup content packs (`[[items]]`, `[[mechs]]`,
  `[[worlds]]`, …), Lua behavior modules and scripted entity drivers;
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
| Read gameplay data (items, mechs, worlds, towns, passages, prices) | yes, read-only | `vangers.data` |
| Query the sealed type catalog and content hashes | yes, by default with a data root (`--ext-types=off` disables) | `vangers.types` |
| Observe ticks, entities and command results | yes | `vangers.events` |
| React to keyboard/gamepad key transitions | yes, buffered before `pre_tick` | `input.key` event |
| Teleport the player into a loaded town/spot, including another world | yes, player only | `vangers.game.command.teleport` |
| Run delayed/repeating logic | yes | `vangers.timer` |
| Deterministic randomness | yes | `vangers.rng` |
| Persist small values across saves | yes | `vangers.save` |
| Queue validated live mutations (items, trade, movement, devices, weapons, resources) | yes | `vangers.game.command` |
| Spawn/despawn scripted objects, effects, sensors, engines, bullets, devices | yes, by default with a data root and sealed packs (`--ext-types=off` disables) | `vangers.game.command.spawn_*` |
| Replicate mod state and run multiplayer modes or side mods | yes, with a compatible server and identical mods on every client | `vangers.net`, `vangers.mode` |
| Add items/mechs/worlds/towns/passages/messages/sounds/music/tabutasks | yes, startup packs | `mods/<name>/content/*.toml` |
| Add scripted behavior for new object types | yes | `behavior` module |
| Drive doors, cyclic engines and elevators | yes | `[[engines]]` + behavior |
| Add custom shop stock/prices for data-only items | yes | `[[items]] shop/price/sell_price` |
| Replace UI labels, layouts and screen actions | yes, for ported screens | `scripts/ui/*` |
| Add new UI screens | partially; renderer and actions must be wired in C++/Lua | `vangers.ui` |
| Run headless deterministic scenarios | yes, developer tools/tests | `vangers.sim` |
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
vangers.data / vangers.types
vangers.game (live)  or  vangers.sim (headless)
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
- `vangers.game.command.results()` during a tick returns the previous tick's
  results;
- a travel command reports "accepted", not "arrived"; watch the next snapshot.

## 5. Hosting modes

| Mode | How it starts | Read API | Write API | Persistence |
| --- | --- | --- | --- | --- |
| Live game | `vangers` (live scripting is on by default; `--scripting=off` disables it) | `vangers.game`, optional `vangers.data`/`vangers.types` | `vangers.game.command`, `vangers.fx`, `vangers.audio` | `VLS1` blob plus `VSP1` footer appended to the game save |
| Shadow | `vangers --scripting=shadow` | same as live | commands validated and reported as rejected; never applied | same save shape |
| Headless | tool/test creates `ScriptEngine`, `GameData`, `HeadlessWorld` | `vangers.data`, `vangers.sim` | `vangers.sim` command queue | `HeadlessWorld::Save` + `VSS1`/`VRS1`/`VTS1`/`VRM1` bundle |
| Embedded | host creates `ScriptEngine` and registers only what it needs | host-defined | host-defined | caller-owned |

`vangers.sim` and `vangers.game` are mutually exclusive in normal use. A live
session never exposes `vangers.sim`; a headless session never exposes
`vangers.game`.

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
| `VANGERS_EXT_TYPES` | `on` publishes `vangers.types` and loads startup packs; `off` keeps the legacy save shape | `on` |
| `VANGERS_UI_RENDERER` | `on`/`off` layout renderer | `on` |

`vangers.data`, `vangers.types`, content packs and tabutask hooks require a
detected or configured data root. Without one the live bridge still publishes
`vangers.game` snapshots and runs Lua modules, but it cannot read `.prm` data or
register new content types.

### 6.3 Minimal live observer

Create `scripts/live/init.lua`:

```lua
vangers.events.on("world.tick", function(ev)
	for _, actor in ipairs(vangers.game.actors()) do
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
  init.lua
  content/types.toml
  behaviors/beacon.lua
```

`mod.toml`:

```toml
name = "example"                 # must equal the directory name
entry = "mods/example/init.lua" # relative to the script root
api = 1
enabled = true
trusted = true
capabilities = ["content", "object.spawn"]
content = ["content/types.toml"]
```

`init.lua`:

```lua
local mod = {}

function mod.install()
	vangers.events.on("world.tick", function(ev)
		-- keep it cheap and deterministic
	end)
	return true
end

return mod
```

`content/types.toml`:

```toml
[[objects]]
name = "example:beacon"
version = 1
model = "Bug"                 # optional game.lst model
behavior = "example/beacon"
```

`behaviors/beacon.lua`:

```lua
return {
	spawn = function(ctx) vangers.log("spawn", ctx.id, ctx.type) end,
	tick = function(ctx) end,
	touch = function(ctx, other) end,
	destroy = function(ctx) vangers.log("destroy", ctx.id) end,
}
```

With scripting and ext types enabled by default (and a detected or configured
data root), the type is registered before the registry is sealed. A script can
then call:

```lua
local ok, err = vangers.game.command.spawn_object("example:beacon", 100, 200, 0)
```

The spawn result is reported through the `command.result` event, including its
`id`; `vangers.game.command.results()` reports the command outcome without the
id.

### 6.5 Minimal headless test

```lua
vangers.events.on("world.tick", function(ev)
	for _, entity in ipairs(vangers.sim.entities()) do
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
if vangers.api_version < 1 then
	error("unsupported Vangers scripting API")
end

local has_data = vangers.data ~= nil
local has_types = vangers.types ~= nil
local has_game = vangers.game ~= nil
local has_sim = vangers.sim ~= nil
```

- `vangers.api_version` is the compatibility contract.
- `vangers.version` is informational; do not parse it for feature decisions.
- Optional modules are absent rather than stubbed.
- New fields may appear without a version bump; read them with `~= nil`.
- Error strings are diagnostic text, not a stable machine-readable contract.
  Branch on boolean results and explicit fields.

## 8. Documentation map

| Chapter | Contents |
| --- | --- |
| [`01-runtime.md`](01-runtime.md) | Lua VM, sandbox, limits, loading, events, timers, determinism, reload |
| [`02-host-api.md`](02-host-api.md) | `vangers.log`, diagnostics, events, timer, RNG, save, fx, audio, require, commands |
| [`03-data-and-types.md`](03-data-and-types.md) | `vangers.data`, record schemas, `vangers.types`, Lua content registry |
| [`04-live-api.md`](04-live-api.md) | live snapshots, world graph, shop, all commands, tabutask hooks, persistence |
| [`05-modding.md`](05-modding.md) | mod layout, `mod.toml`, full content-pack TOML reference, behaviors, scripted drivers, save compatibility |
| [`06-ui.md`](06-ui.md) | layout TOML, widget schema, screen actions, text catalogs, renderer bridge |
| [`07-libraries.md`](07-libraries.md) | shipped `scripts/` modules and the C++ decision bridge |
| [`08-cookbook.md`](08-cookbook.md) | complete recipes and troubleshooting |
| [`09-reference.md`](09-reference.md) | limits, formats, environment variables, event/command/type tables |
| [`10-multiplayer.md`](10-multiplayer.md) | replicated entities, authority, visibility, scripted modes, side mods, host migration |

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
| **live bridge** | the adapter that exposes the running `uvsVanger` world as `vangers.game` |
| **headless** | the renderer-free deterministic harness exposed as `vangers.sim` |
| **type registry** | the sealed catalog of base and pack-defined types behind `vangers.types` |
| **content pack** | startup TOML definitions loaded from `mods/<name>/content/*.toml` |
| **mod** | a directory under `scripts/mods/<name>` with `mod.toml`, an entry module and optional content |
| **behavior module** | a Lua module returning `spawn`/`tick`/`touch`/`destroy`/`device_*` hooks |
| **scripted driver** | C++-owned physical object (sensor volume, engine, bullet, device) driven by a behavior module |
| **command** | a validated mutation queued through `vangers.game.command` and applied after the script phase |
| **snapshot** | a plain Lua table copied from the current game state |
| **ext types** | the default type-registry mode that publishes `vangers.types` and loads packs; `--ext-types=off` disables it |
