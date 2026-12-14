# 01. Runtime, sandbox and execution model

This chapter describes how Lua executes inside Vangers. It applies to the live
game, the headless harness and any host that embeds `ScriptEngine`.

## 1. Runtime identity

| Item | Value |
| --- | --- |
| Language | Lua 5.4.8 (PUC-Rio, not LuaJIT) |
| Vendored source | `lib/lua/` |
| Host API version | `vangers.api.version == 2` |
| Informational version | `vangers.api.engine_version == "0.2.0"` |
| Script state format | `VSS1`, version 1 |
| Runtime state format | `VTS1`, version 1 |
| RNG state format | `VRS1`, version 1 |
| Replay metadata | `VRM1`, version 1 |
| Headless world format | `VANGERS_HEADLESS 5` (loads versions 1–5) |
| Build option | `-DVANGERS_SCRIPTING=ON` (default) |

The runtime is statically linked. There is no Lua shared library, native module
or package search path at runtime.

The full Lua 5.4 syntax is available: 64-bit integers, bitwise operators,
integer division, `goto`/labels, to-be-closed variables, `<const>`, metatables
and coroutines. Coroutines may run entirely inside one chunk or callback.
Yielding across a host callback boundary is not supported by the protected-call
model; use explicit state machines for work that must span ticks.

## 2. VM lifetime and isolation

- One `ScriptEngine` owns exactly one `lua_State`.
- Different engines share no globals, registry, timers, subscriptions, RNG
  streams or `vangers.save` data.
- The engine is single-threaded. All calls — event dispatch, timer updates,
  snapshot publication and command application — happen on the game thread.
- `Initialize()` creates the state and installs the safe environment. It is
  idempotent.
- `Shutdown()` clears timers, subscriptions and runtime records, closes the
  state and drops VM-owned data. The engine can be initialized again as a fresh
  VM.
- Scripts cannot outlive the engine. Handles, tables and closures become invalid
  when the state closes.
- The live bridge owns one session per process. If initialization fails, or a
  later tick fails, the bridge disables scripting for the rest of the process;
  the game continues without Lua.
- The headless harness does not own an implicit engine. Tests and tools create
  `ScriptEngine`, `GameData` and `HeadlessWorld` explicitly.

## 3. Sandbox

### 3.1 Available libraries

Only these standard libraries are opened:

| Library | Notes |
| --- | --- |
| base | with the removals below |
| `coroutine` | coroutines may run inside one protected call |
| `table` | full standard table library |
| `string` | full standard string library, including patterns |
| `math` | `random` and `randomseed` are removed |
| `utf8` | full standard UTF-8 library |

### 3.2 Removed globals and libraries

Set to `nil` after the base library opens:

- `dofile`
- `loadfile`
- `load`
- `collectgarbage`
- `print`
- `warn`

Never opened:

- `io`
- `os`
- `package`
- `debug`

Consequences:

- no package path, filesystem, environment, process control, wall clock or
  locale control;
- no `os.time`, `os.date`, `os.clock` or `os.getenv`;
- no `debug.traceback`; the host adds tracebacks to errors it reports;
- `print` is replaced by `vangers.log`;
- `math.random` is replaced by `vangers.rng`; use named streams for
  deterministic gameplay.

`string.dump` still exists, but the host loader accepts text chunks only and
`load`/`loadfile` are absent, so dumped bytecode cannot be executed through the
supported API.

Metatables, `setmetatable`, `getmetatable`, `rawget`, `rawset`, `rawequal`,
`rawlen`, `pcall`, `xpcall`, `error`, `assert`, `select`, `next`, `pairs`,
`ipairs`, `type`, `tostring`, `tonumber` and the usual operators remain.
`rawset` and `setmetatable` can modify a Lua-side proxy table, but never C++
game data.

### 3.3 Trust boundary

The sandbox prevents accidental filesystem/network/process access, but it is
not a defence against a malicious host extension. Scripts are trusted content
loaded from a host-selected root. The host validates every command again on the
C++ side; a Lua-side check is never authoritative.

## 4. Resource limits

```cpp
struct ScriptLimits {
    std::size_t memory_bytes = 64u * 1024u * 1024u;
    std::uint64_t instruction_budget = 10'000'000;
    int instruction_check_interval = 1'000;
};
```

### 4.1 Memory

- The custom allocator accounts for all Lua allocations in the VM.
- The default cap is **64 MiB**.
- An allocation that would exceed the cap fails; Lua reports out-of-memory
  through the normal error path.
- The cap covers scripts, tables, closures, strings, the registry, save data and
  coroutine stacks. It is not a per-script or per-tick cap.

### 4.2 Instructions

- A debug count hook fires every 1000 VM instructions.
- The counter resets at the start of every protected call and is checked against
  the 10,000,000-instruction budget.
- Protected calls include loading a chunk, each event callback, each timer
  callback and any other host call through the protected-call path.
- Exceeding the budget raises `script instruction budget exceeded`.
- The budget is **per protected call**, not per game tick. A tick with many
  subscribers can execute many budgets in total. Keep callbacks small.
- The hook counts Lua VM instructions. Time inside a host C++ function is not
  bounded by the instruction budget; host functions must be fast and must not
  block.
- There is no wall-clock timeout and no preemptive interruption. A long-running
  callback blocks the game thread until it finishes, errors or exhausts the
  budget.

### 4.3 Statistics

`vangers.diagnostics.stats()` returns:

```lua
{
	memory_used = 123456,
	memory_peak = 234567,
	instructions = 100000,
	calls = 42,
	errors = 0,
	memory_limit = 67108864,
	instruction_budget = 10000000,
}
```

Statistics are diagnostic; they are not saved.

## 5. Loading scripts

### 5.1 Chunk loading

- `ScriptEngine::LoadString` loads a text chunk in text mode, executes it
  immediately in the global environment and discards return values.
- `ScriptEngine::LoadFile` reads a file through the host file API and calls
  `LoadString` with a path-derived chunk name.
- `ReloadFile` is an alias for `LoadFile`.
- `ScriptEngine::Call` invokes a global function with no arguments (host
  convenience).
- `ScriptEngine::EvaluateNumber` compiles and evaluates one expression (tests
  and diagnostics only).

### 5.2 Trusted script root

`ScriptHost(engine, root)` restricts file loading to a trusted root:

- backslashes normalize to `/`;
- empty paths are rejected;
- absolute paths (`/...` or `C:...`) are rejected;
- any `..` segment is rejected, even if it would stay inside the root;
- the resolved path is `root + "/" + relative_path`;
- the check is lexical; symlinks are not resolved or rejected.

`ScriptHost::Load(relative_path)` reads and executes one file and records it in
`Loaded()` once. Loading the same path twice executes it twice; the record is
only for reload bookkeeping.

### 5.3 `vangers.api.require`

```lua
local mod = vangers.api.require("rules.trade")
local same = vangers.api.require("rules/trade") -- normalized to the same module
```

Rules:

- dotted names map to rooted `.lua` paths: `rules.trade` -> `rules/trade.lua`;
- a manifest or `mod.toml` may register an explicit path for a name;
- each resolved file executes once and is cached by module name;
- repeated requires return the cached return value;
- a module may call `vangers.api.require` itself; dependencies load depth-first in
  call order;
- a cycle raises `module cycle: a -> b -> a`;
- paths still go through the trusted-root traversal checks;
- module chunks execute inside the caller's protected call, so the outer
  instruction budget and debug hook remain active;
- a module that returns no value makes `require` return `true`;
- a module that fails is cached as failed until `EnableModule` retries it.

### 5.4 Module environments

Every module loaded through `vangers.api.require` runs in a fresh environment table
whose `__index` is the global table:

```text
module globals -> module environment -> global environment
```

Assigning a global inside a module stores it in that module's environment.
Modules therefore share state through:

- the returned module table;
- explicit `vangers.*` tables;
- `vangers.save`;
- host APIs.

Two modules can both define `local function helper()` without colliding. They
must not rely on a module global being visible to another module.

### 5.5 Text manifests

`ScriptHost::LoadManifest` reads a deterministic text manifest:

```text
# name path [api=N] [dependency...]
rules.trade rules/trade.lua api=1 rules.legacy
rules.legacy rules/legacy.lua
```

Entries load in file order after their declared dependencies. Blank lines and
`#` comments are ignored. Unknown or duplicate dependencies and cycles are
reported before any module executes. `api=N` declares the minimum host API
version; a newer requirement fails before loading.

The live bridge does not scan directories automatically. It loads:

```text
<root>/live/init.lua
<root>/live/modules.toml
<root>/mods/*/mod.toml (optional startup mods)
```

### 5.6 Module plan (`live/modules.toml`)

```toml
api_version = 1

[[modules]]
name = "rules/energy"
domains = ["resources", "combat"]

[[modules]]
name = "ai/profile"
domains = ["ai"]

[[modules]]
name = "core/events" # no domains: always load

[[modules]]
name = "optional/module"
enabled = false
```

- `name` is passed to `vangers.api.require`.
- `domains` is optional. Missing/empty always loads; otherwise at least one
  listed domain must be enabled by `--script-domain`.
- `enabled = false` keeps the entry visible but skips it.
- `api_version` must not exceed the host API version.
- The whole file is validated before any module executes. Duplicate names,
  malformed entries and unsupported API versions fail initialization.
- A module that raises during load is isolated: it is cached as failed and the
  remaining modules keep loading.
- The live bridge loads `live/init.lua` first, then the plan modules, then
  startup mods, then content packs, then seals the type registry.

### 5.7 Reload

`vangers.world.reload()` returns `true` and requests a reload at the next tick
boundary. The live session then:

1. clears event subscriptions and timers;
2. re-executes `live/init.lua` and every successfully loaded plan module;
3. keeps `vangers.save` data and RNG streams unless the script reseeds them;
4. does not reset the C++ world, snapshots or command results.

`ScriptHost::ReloadAll` does the same for its recorded files. Reload does not
clear Lua globals created by earlier executions; write idempotent modules:

```lua
vangers.rules = vangers.rules or {}
vangers.rules.trade = vangers.rules.trade or {}
```

A failed reload leaves subscriptions and timers cleared and does not execute
later files. There is no automatic file watcher.

### 5.8 Startup order in the live bridge

```text
ScriptEngine::Initialize
  -> install core vangers API
  -> optional GameData::LoadDirectory + RegisterLua
  -> ScriptHost::Load("live/init.lua")
  -> LoadModules("live/modules.toml")
  -> ScriptHost::LoadMods("mods")
  -> GameData::LoadContentPacks("mods")
  -> GameData::SealTypes
  -> create lua runtimes per category
  -> install C++ decision hooks and text bridge
```

This order matters:

- `live/init.lua` and plan modules may call `vangers.content.register` or
  `vangers.content.types.register` while the registry is still open;
- TOML content packs are loaded after Lua mods and before sealing;
- lua behavior modules are registered after sealing;
- one broken behavior module in a category disables that category's lua
  runtime for the session (see chapter 05).

## 6. Execution and events

### 6.1 Ticks

A tick is an unsigned 64-bit integer supplied by the host. It is not
necessarily milliseconds or a fixed real-time interval; it is the host's game
frame counter. Treat it as monotonic logical time and do not derive wall-clock
dates from it.

Standard scheduler:

```text
UpdateTimers(tick)
  -> input.key (buffered live key transitions)
  -> pre_tick
  -> entity.tick for each actor
  -> world.tick
  -> post_tick
  -> apply commands
```

The live bridge publishes fresh snapshots before this sequence. Actors iterate
in ascending actor-id order. The headless harness iterates in spawn order and
drives timers through the same `GameplayHooks` seam.

### 6.2 Event payload

Every event receives one table:

```lua
{
	kind = "entity.tick", -- event name
	tick = 123,           -- Lua integer
	entity = {            -- only for entity-scoped events
		index = 7,
		generation = 3,
	},
}
```

The same payload table is passed to every subscriber of one emission. Treat it
as read-only; mutating it can affect later subscribers.

Live actor events:

- `entity.index` is the stable live actor id;
- `entity.generation` is always `1`;
- the snapshot is obtained with `vangers.world.get(ev.entity.index)`.

Headless events:

- `entity.index` and `entity.generation` form a generation-checked
  `ObjectHandle`;
- the snapshot is obtained with
  `vangers.world.get(ev.entity.index, ev.entity.generation)`;
- a stale handle returns `nil`.

### 6.3 Event names

| Event | Scope | When |
| --- | --- | --- |
| `input.key` | buffered live key transition | before `pre_tick` |
| `pre_tick` | one per tick, before entity events | before any entity event |
| `entity.tick` | one per actor per tick | before `world.tick` |
| `world.tick` | one per tick | after all entity events |
| `post_tick` | one per tick | after `world.tick`, before commands apply |
| `command.result` | one per live command | after the command phase |
| `command.rejected` | one per rejected live command | after the command phase |
| `trade.bought` / `trade.sold` | accepted item trade | after the command phase |
| `mech.bought` / `mech.sold` | accepted mech trade | after the command phase |
| `shop.item_restocked` / `shop.mech_restocked` | accepted restock | after the command phase |
| custom | host-defined | `ScriptEngine::Emit` / `ScriptHost::Emit` |

Commands queued from `pre_tick`, `entity.tick`, `world.tick` or `post_tick` are
all applied after `post_tick`. `pre_tick` should prepare state; `post_tick`
should observe the final snapshot before mutation.

There is no event queue: callbacks run synchronously on the game thread. A slow
callback delays the tick. A callback error does not stop later subscribers, but
the host learns that the emission failed.

### 6.4 Subscriptions

```lua
vangers.events.on(name, callback[, id])
vangers.events.clear([name])
```

- `name` must be a string; `callback` must be a function.
- Subscriptions are stored per event name and invoked in registration order.
- The same callback may be registered more than once.
- There is no unsubscribe-by-handle; use `clear(name)` or `clear()`.
- An optional `id` is a stable 1..64 byte name without NUL. Named subscriptions
  are saved as metadata in `VTS1`; the callback itself is never serialized.
  Re-register the same id during initialization to keep the subscription.
- Anonymous subscriptions are not saved.
- Reload clears all subscriptions; reloaded modules must register again.

### 6.5 Timers

```lua
local id = vangers.timer.after(delay, callback[, name])
local id = vangers.timer.every(delay, callback[, name])
vangers.timer.cancel(id)
```

- `delay` must be a non-negative integer number of ticks. Fractional values
  without an exact integer representation raise an error.
- `after` fires once; `every` reschedules from the current tick with an interval
  of at least one tick. A zero interval fires on every timer update after the
  first.
- A timer scheduled during tick `T` with delay `D` is due at `T + D`.
- Due timers are ordered by `(next_tick, id)` and each runs once per update. A
  timer that is far behind does not catch up with multiple runs.
- Callbacks receive no arguments.
- A callback may cancel itself or another timer; cancellation is immediate.
- `cancel` on an unknown id is a no-op.
- If several timers are due and one fails, the rest still run; the first error
  is reported to the host.
- An optional `name` is a stable 1..64 byte identifier. Named timers are saved
  in `VTS1` with their remaining delay and interval. On load, a timer registered
  with the same name adopts the saved schedule, even if registration happens
  after the state load. Anonymous timers are not saved.
- Timer ids are VM-local; do not persist them. Use names.

## 7. Determinism

A deterministic replay requires:

- the same `GameData` files and load order;
- the same script files and load order;
- the same tick sequence;
- the same entity spawn order and handles;
- the same command sequence;
- the same `vangers.save` state and RNG seeds;
- the same C++ build/runtime semantics.

Rules:

- use `vangers.rng` named streams, not `math.random`;
- do not iterate `pairs()` for gameplay decisions; Lua table order is
  unspecified. Use arrays or sorted keys;
- do not use wall-clock time (it is unavailable);
- keep file and module load order stable;
- do not depend on actor ids across sessions; they are process-local;
- do not depend on exact error strings.

The live bridge provides `vangers.world.state_hash()` for regression and replay
harnesses. It covers the published snapshots, shop, last command results,
`vangers.save` and RNG streams — not physics, terrain, AI units or network
state. Call it at checkpoints, not every entity tick.

## 8. Error handling

- Compile and runtime errors in a chunk return `false` and an error string to
  the host.
- An event or timer callback error does not stop later subscribers/timers, but
  the emission/update reports failure.
- In the live bridge, an initialization failure logs once and disables
  scripting; a tick failure destroys the session and disables scripting for the
  process.
- A rejected live command is recorded in `vangers.world.command.results()` and
  logged at most 20 times per process; it never stops the session.
- A malformed module plan, missing entry point or unsupported API version
  disables the live bridge rather than running a partial plan.
- A mod that fails at load is cached and does not stop other mods.
- A content pack that fails validation is skipped with warnings and leaves no
  partial types.
- A failed `vangers.save` serialization (function, userdata, cycle, too deep,
  too large) fails the save operation; it is not silently dropped.

## 9. Diagnostics

```lua
vangers.log("value", 123)
vangers.diagnostics.stats()
vangers.diagnostics.eval("return 1 + 1")
```

`vangers.api.require("core/diagnostics")` adds:

| Function | Purpose |
| --- | --- |
| `profile(name, fn, ...)` | run `fn`, record call/instruction deltas, rethrow errors |
| `report()` | deterministically name-sorted profile rows |
| `counter(name[, amount])` | increment a named counter |
| `metric(name, value)` | set a named gauge |
| `trace(...)` | write a `[trace]` line |
| `deprecated(name[, replacement])` | warn once about a deprecated API |
| `console(chunk)` | alias for `eval` with a string check |
| `snapshot()` | `{ stats, counters, metrics }` |
| `reset()` | clear profiles, counters, metrics and warnings |

Profiles, counters and metrics are development diagnostics; they are not saved
and do not affect replay hashes.

## 10. Common runtime mistakes

| Symptom | Cause | Fix |
| --- | --- | --- |
| `attempt to call a nil value (global 'print')` | `print` is removed | use `vangers.log` |
| `attempt to call a nil value (field 'random')` | `math.random` is removed | use `vangers.rng` |
| `module cycle: a -> b -> a` | circular `vangers.api.require` | break the cycle or move shared code |
| `script instruction budget exceeded` | callback does too much work | split work across ticks or reduce loops |
| `table is read-only` | writing to `vangers.content.data` | copy the value first; data is immutable |
| `unknown lua type` | type not registered or behavior missing | check that ext types are enabled (default), data root, pack and behavior module |
| event fires twice after reload | old subscription survived | reload clears subscriptions; do not keep external callbacks |
| saved value missing | anonymous timer/subscription or key not set | use named timers/subscriptions and explicit save keys |
