# Lua runtime and execution model

This document specifies the embedded Lua runtime, its sandbox, limits, loading
rules, event scheduling, error propagation and C++ embedding interfaces.

## 1. Runtime identity and build

The game embeds PUC-Rio **Lua 5.4.8**, vendored under `lib/lua/`. The host
build option is:

```sh
cmake -S . -B build -DVANGERS_SCRIPTING=ON
```

`VANGERS_SCRIPTING` is `ON` by default. When it is `OFF`:

- no Lua state or script libraries are built;
- the `vangers_script` library and the live bridge are omitted;
- the renderer-free `vangers_core` library still builds;
- the game runs without the `vangers` namespace.

When it is `ON`, the main executable links `vangers_script`, which contains:

- `ScriptEngine` — VM, sandbox, limits, events, timers, RNG, save state;
- `ScriptHost` — trusted-root file loader and per-tick orchestration;
- `GameData` — read-only `.prm` bridge;
- `HeadlessWorld` — deterministic harness adapter;
- `LiveScriptSession` — live game adapter and command queue.

The runtime is statically linked. No Lua shared library, native module or
package search path is used at runtime.

### 1.1 Language features

The full Lua 5.4 syntax is available: 64-bit integers, bitwise operators,
integer division, `goto`/labels, to-be-closed variables, `<const>` variables,
metatables and coroutines. Coroutines may be created and resumed entirely
inside one chunk or callback. Yielding across a host callback boundary is not
supported by the protected-call model; use explicit state machines for work
that must span ticks.

## 2. VM lifetime and isolation

- One `ScriptEngine` owns exactly one `lua_State`.
- Different engines share no Lua globals, registry, timers, subscriptions, RNG
  streams or `vangers.save` data.
- The engine is single-threaded. All calls, including event dispatch, timer
  updates, snapshots and command application, MUST happen on the game thread
  that owns the engine.
- `Initialize()` creates the state and installs the safe environment. It is
  idempotent and returns `true` if already initialized.
- `Shutdown()` clears timers, subscriptions and pending runtime records, closes
  the Lua state and drops
  all VM-owned data. The engine can be initialized again as a fresh VM.
- Scripts cannot outlive the engine; handles, tables and closures become
  invalid when the state is closed.

The live bridge owns one session for the process. It is created when the main
menu initializes (or on the first eligible game tick), initializes the VM,
loads `live/init.lua`, the enabled modules from `live/modules.toml` and
`mods/`, and then ticks once per game frame. A module
that fails during the plan load is cached and skipped; a structural plan error,
entry-point failure or later tick failure is logged, and the bridge destroys
the session and disables itself for the rest of the process. The game continues
without scripting.

The headless harness does not own an implicit engine. Tests and tools create
`ScriptEngine`, `GameData` and `HeadlessWorld` explicitly and decide the tick
sequence.

## 3. Sandbox

### 3.1 Available standard libraries

The state opens only:

| Library | Notes |
| --- | --- |
| base | with the removals listed below |
| `coroutine` | coroutines may run inside one protected call |
| `table` | full standard table library |
| `string` | full standard string library, including patterns |
| `math` | `random` and `randomseed` are removed |
| `utf8` | full standard UTF-8 library |

### 3.2 Removed globals and libraries

The following globals are set to `nil` after the base library is opened:

- `dofile`
- `loadfile`
- `load`
- `collectgarbage`
- `print`
- `warn`

The following libraries are never opened:

- `io`
- `os`
- `package`
- `debug`

Consequences:

- there is no package search path, filesystem access, environment access,
  process control, wall clock or locale control; the host provides a
  deterministic `vangers.api.require(name)` loader instead of `package`;
- there is no `os.time`, `os.date`, `os.clock` or `os.getenv`;
- there is no `debug.traceback`; the host adds tracebacks to errors it reports;
- `print` is replaced by `vangers.log`; writing to stdout is not part of the
  scripting contract;
- `math.random` is replaced by `vangers.rng`; use named streams for
  deterministic gameplay.

`string.dump` still exists in the string library, but the host loader accepts
text chunks only and `load`/`loadfile` are absent. Dumped bytecode therefore
cannot be executed through the supported API.

Metatables, `setmetatable`, `getmetatable`, `rawget`, `rawset`, `rawequal`,
`rawlen`, `pcall`, `xpcall`, `error`, `assert`, `select`, `next`, `pairs`,
`ipairs`, `type`, `tostring`, `tonumber` and the usual operators remain
available. `rawset` and `setmetatable` can modify a Lua-side proxy table, but
they never modify C++ game data.

### 3.3 Trust boundary

The sandbox prevents accidental filesystem/network/process access, but it is
not a defence against a malicious host extension. Scripts are trusted content
loaded from a host-selected root. The host MUST validate every command again on
the C++ side; a Lua-side check is never authoritative.

## 4. Resource limits

`ScriptLimits` controls one VM:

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
- An allocation that would exceed the cap fails; Lua reports an out-of-memory
  error, which is returned through the normal error path.
- The cap covers scripts, Lua tables, closures, strings, the registry, save
  data and coroutine stacks. It is not a per-script or per-tick cap.

### 4.2 Instructions

- A Lua debug count hook fires every `instruction_check_interval` VM
  instructions (default 1000).
- The counter is reset at the start of every protected call and checked against
  `instruction_budget` (default 10,000,000).
- Protected calls include: loading a chunk, each event callback, each timer
  callback, and any other host call made through the protected-call path.
- Exceeding the budget raises `script instruction budget exceeded`, which is
  reported as a normal Lua error.
- The budget is **per protected call**, not per game tick. A tick with many
  event subscribers can execute many budgets in total. The host is responsible
  for keeping the number of callbacks and the amount of work per callback
  bounded.
- The hook counts Lua VM instructions. Time spent inside a host C++ function is
  not bounded by the instruction budget; host functions must be fast and must
  not block.

There is no wall-clock timeout and no preemptive interruption from another
thread. A long-running callback blocks the game thread until it finishes,
raises an error, or exhausts its instruction budget.

### 4.3 Statistics

`ScriptEngine::Stats()` reports:

```cpp
struct ScriptStats {
    std::size_t memory_used = 0;
    std::size_t memory_peak = 0;
    std::uint64_t instructions = 0;
    std::uint64_t calls = 0;
    std::uint64_t errors = 0;
};
```

Statistics are diagnostic. They are exposed through
`vangers.diagnostics.stats()` (see `host-api.md`) but are not saved.

## 5. Loading scripts

### 5.1 Chunk loading

`ScriptEngine::LoadString(chunk, chunk_name, error)`:

- loads a text chunk in text mode;
- uses `chunk_name` in error messages;
- executes the chunk immediately in the global environment;
- discards return values;
- returns `false` and fills `error` on compile or runtime failure.

`ScriptEngine::LoadFile(path, error)` reads the file through the host file API
and calls `LoadString` with a chunk name derived from the path. `ReloadFile` is
an alias for `LoadFile`.

`ScriptEngine::Call(name, error)` invokes a global function with no arguments.
It is a host convenience, not a gameplay API.

`ScriptEngine::EvaluateNumber(expression, result, error)` compiles and evaluates
one expression and returns a number. It is intended for tests and diagnostics,
not for gameplay code.

### 5.2 Script root resolution

`ScriptHost(engine, root)` restricts file loading to a trusted root:

- backslashes are normalized to `/`;
- empty paths are rejected;
- absolute paths (`/...` or `C:...`) are rejected;
- any `..` path segment is rejected, even if it would stay inside the root;
- the resolved path is `root + "/" + relative_path`;
- the check is lexical; symlinks are not resolved or rejected.

`ScriptHost::Load(relative_path, error)` reads and executes one file, then
records it in `Loaded()` once. Loading the same path twice executes it twice;
the record is only for reload bookkeeping.

### 5.3 Deterministic module loader

`vangers.api.require(name)` loads a module through `ScriptHost`:

- a dotted name maps to a rooted `.lua` path (`rules.trade` ->
  `rules/trade.lua`); a loaded manifest may register an explicit path;
- each resolved file executes once and is cached by module name; repeated
  requires return `true` without re-executing;
- a module may call `vangers.api.require` itself; dependencies load depth-first in
  call order;
- a require cycle is reported as `module cycle: a -> b -> a` instead of
  recursing;
- every path still goes through the trusted-root traversal checks;
- module chunks execute inside the caller's protected call, so the outer
  instruction budget and debug hook remain active.

`ScriptHost::LoadManifest(relative_path, error)` reads a deterministic text
manifest:

```text
# name path [api=N] [dependency...]
rules.trade rules/trade.lua api=1 rules.legacy
rules.legacy rules/legacy.lua
```

Entries load in file order after their declared dependencies. Blank lines and
`#` comments are ignored. Unknown or duplicate dependencies and cycles are
reported before any module executes. `api=N` declares the minimum host API
version; a module requiring a newer API than `ScriptEngine::kApiVersion` fails
before loading.

The live bridge loads `live/init.lua` and the explicit TOML module plan
`live/modules.toml` under `VANGERS_LIVE_SCRIPT_ROOT`. When the variable is
unset, the bridge looks for `scripts` in the working directory, `../../scripts`
and a `scripts` directory next to the executable. If the entry point or a
structural plan validation fails, the bridge is disabled. It does not scan
directories automatically.

The headless harness loads the files chosen by the tool or test. The sample is
`scripts/headless/scenario.lua`.

### 5.4 Reloading

`ScriptHost::ReloadAll(error)`:

1. clears all event subscriptions;
2. clears all timers;
3. re-executes every file recorded in `Loaded()`, in load order, stopping at
   the first failure.

It does **not** clear:

- global variables created by earlier executions;
- `vangers.save` data;
- RNG stream state unless the script reseeds;
- the C++ world or snapshots.

Because old callbacks are gone, every module that wants events or timers MUST
register them again during re-execution. A failed reload leaves all
subscriptions and timers cleared and does not execute later files. Reload code
SHOULD be idempotent and SHOULD tolerate existing global tables:

```lua
vangers.rules = vangers.rules or {}
vangers.rules.trade = vangers.rules.trade or {}
```

There is no automatic file watcher. `LiveScriptSession::Reload()` re-executes
`live/init.lua` and the modules that loaded successfully; a session reload is
also requested through the live API.

### 5.5 Recommended initialization order

For a stateful session:

1. create `ScriptEngine`;
2. initialize it;
3. load `vangers.save` state with `LoadState()`;
4. load gameplay data and register `vangers.content.data`;
5. create and register the world adapter (`vangers.world`);
6. load script files;
7. start ticking.

This lets scripts read restored flags while their chunks execute. The live
bridge uses the equivalent order: engine, optional data, entry script, hooks.

## 6. Execution and event model

### 6.1 Ticks

A tick is an unsigned 64-bit integer supplied by the host. It is not
necessarily milliseconds or a fixed real-time interval; it is the host's game
frame counter. Scripts MUST treat it as monotonic logical time and MUST NOT
derive wall-clock dates from it.

The standard scheduler is:

```text
UpdateTimers(tick)
  -> pre_tick
  -> entity.tick for each actor
  -> world.tick
  -> post_tick
  -> apply commands
```

The live bridge publishes fresh snapshots before this sequence. Its actors are
iterated in ascending actor-id order. The headless harness iterates in spawn
order and drives timers through the same `GameplayHooks` seam. `frame` remains
a C++-only render/interpolation phase and is not emitted to Lua.

### 6.2 Event payload

Every event receives one table:

```lua
{
	kind = "entity.tick", -- event name
	tick = 123,           -- Lua integer
	entity = {            -- present only for entity-scoped events
		index = 7,
		generation = 3,
	},
}
```

The same payload table is passed to every subscriber of one emission. Treat it
as read-only; mutating it can affect later subscribers of the same event.

For live actor events:

- `entity.index` is the stable live actor id;
- `entity.generation` is always `1`;
- the actor snapshot is obtained with `vangers.world.get(ev.entity.index)`.

For headless events:

- `entity.index` and `entity.generation` form a generation-checked
  `ObjectHandle`;
- the snapshot is obtained with
  `vangers.world.get(ev.entity.index, ev.entity.generation)`;
- a stale handle returns `nil`.

### 6.3 Event names

| Event | Scope | Emitted by |
| --- | --- | --- |
| `pre_tick` | one per tick, before entity events | `LuaGameplayHooks::OnGameEvent` |
| `entity.tick` | one per actor per tick | `LuaGameplayHooks::OnEntityTick` |
| `world.tick` | one per tick, after all entity ticks | `LuaGameplayHooks::OnGameEvent` |
| `post_tick` | one per tick, before commands apply | `LuaGameplayHooks::OnGameEvent` |
| `command.result` / `command.rejected` | one per live command | `LiveScriptSession::ApplyCommands` |
| `trade.bought`/`sold`, `mech.bought`/`sold`, `shop.*_restocked` | live command phase | `LiveScriptSession::ApplyCommands` |
| custom | host-defined | `ScriptEngine::Emit` / `ScriptHost::Emit` |

Payload schemas for typed gameplay events are declared in
`scripts/core/events.lua`; see
[`host-api.md`](host-api.md#typed-gameplay-events). Shop/quest/dialog/UI
lifecycle events are not emitted yet; scripts poll the live snapshot for those
states.

### 6.4 Subscription semantics

```lua
vangers.events.on(name, callback)
vangers.events.clear([name])
```

- `name` MUST be a string.
- `callback` MUST be a function.
- Subscriptions run synchronously in registration order.
- Registering the same function twice creates two subscriptions.
- `on` returns nothing; there is no per-subscription cancellation token.
- `clear(name)` removes every subscription for that name; unknown names are a
  no-op.
- `clear()` removes every subscription for every name.
- An event with no subscribers is a successful no-op.

### 6.5 Timer semantics

```lua
local id = vangers.timer.after(delay, callback)
local id = vangers.timer.every(delay, callback)
vangers.timer.cancel(id)
```

- `delay` MUST be a non-negative integer number of ticks.
- `after` fires once; `every` reschedules itself.
- The returned `id` is an integer; `cancel` on an unknown id is a no-op.
- A timer scheduled during tick `T` with delay `D` is due at `T + D`.
- All due timers are ordered by `(next_tick, id)` and run once per
  `UpdateTimers` call.
- A repeating timer is rescheduled from the **current** tick, not from its old
  schedule, with an interval of at least one tick. This avoids catch-up bursts
  after a pause.
- Timer callbacks receive no arguments.
- A callback may cancel itself or other timers.
- If several timers are due and one fails, the remaining due timers still run;
  the first error is reported to the host.

Timers advance only when the host calls `ScriptEngine::UpdateTimers` (directly,
through `ScriptHost::Tick` or through `LiveScriptSession::Tick`). A caller that
uses `HeadlessWorld::Tick` alone must drive timers separately if scripts use
them.

### 6.6 Command phase

Commands submitted during event callbacks are queued. They are applied only
after all entity and world events for that tick. This guarantees that every
callback sees the same snapshot for the tick and cannot mutate state halfway
through dispatch.

The queue rules and individual command semantics are host-specific:

- headless: [`sim-api.md`](sim-api.md);
- live: [`live-api.md`](live-api.md).

`scripts/core/commands.lua` provides a host-neutral batch wrapper
(`vangers.commands`) with the same cheap range checks and a uniform ordered
result list. It forwards to a host command table and does not replace the host's
queue-time or apply-time validation.

## 7. Errors and failure propagation

### 7.1 Compile and load errors

A syntax error, missing file, forbidden path, memory error or runtime error
while executing a chunk makes `LoadString`/`LoadFile`/`Load` return `false` and
fill the caller's error string. The chunk may have partially executed before a
runtime error; there is no rollback.

### 7.2 Event callback errors

`Emit` invokes every subscriber even if an earlier subscriber fails. It returns
`false` and reports the first error to the host after all subscribers have run.
The host decides the consequence:

- `ScriptHost::Tick` returns failure;
- `LiveScriptSession::Tick` returns failure, and the live bridge disables
  itself;
- `HeadlessWorld::Tick` returns failure and does not apply the queued commands
  for that tick.

A script can isolate its own risky work with `pcall`/`xpcall`. The sandbox has
`pcall` and `xpcall` but no `debug.traceback`; a custom handler can still format
an error value.

### 7.3 Timer callback errors

All due timers run. The first error is returned to the host. The live bridge
treats it as a fatal tick failure and disables scripting. The `ScriptHost`
returns failure to its caller. A failed one-shot timer is removed; a failed
repeating timer is rescheduled normally.

### 7.4 Command errors

Command errors are host-specific:

- live commands are validated twice: cheap checks at queue time and full state
  checks at apply time. A rejected apply does not stop the Lua session; it is
  recorded in `vangers.world.command.results()` and logged a bounded number of
  times.
- headless commands are accepted with a boolean at submission and validated at
  apply time. An apply error makes `HeadlessWorld::Tick` return `false`; the
  first failing command aborts the rest of that queue. Earlier commands in the
  same queue remain applied.

There is no transaction around a whole command queue. Scripts that need
all-or-nothing behavior must validate preconditions and submit commands in a
safe order.

### 7.5 Error text

Runtime error strings include a Lua traceback produced by the host traceback
handler. Compile errors include the chunk name and line. Error text is for
humans and tests; it is not a stable enum. Use boolean returns, command result
fields and snapshot fields for control flow.

## 8. Determinism

The scripting layer is designed for deterministic headless replay, not for
bit-identical rendering.

Rules:

1. **Tick-driven scheduling.** Timers use ticks, never wall-clock time.
2. **Named RNG.** Gameplay randomness MUST use `vangers.rng` with explicit
   stream names and, where replay matters, explicit seeds.
3. **No ambient input.** Scripts cannot read time, environment, files or
   network directly.
4. **Stable ordering.** Headless entities iterate in spawn order; live actors
   iterate in ascending stable id. Do not depend on Lua `pairs` order for
   gameplay decisions.
5. **Integer arithmetic.** Lua 5.4 integers are signed 64-bit. Use integers for
   counts, prices, coordinates and ids. Avoid relying on floating-point
   rounding at boundaries.
6. **Explicit load order.** The host controls which chunks run and in what
   order. A different order can change globals, subscriptions and RNG usage.
7. **Canonical save state.** `vangers.save` sorts serialized table keys, so
   equal tables produce equal bytes even when Lua iteration order differs.
8. **No hidden snapshot mutation.** Snapshots are host-built copies; scripts
   cannot alter the next tick by mutating a snapshot table.

Lua table iteration order is not specified and can vary between runs because of
string hashing. For ordered collections use arrays or sort keys explicitly.

Live id assignment depends on object discovery order and is stable only for the
lifetime of that object. A live replay is deterministic only if the same actor
discovery, command order and RNG call order occur.

## 9. C++ embedding API

### 9.1 `ScriptEngine`

```cpp
namespace vangers::script {

struct ScriptLimits;
struct ScriptStats;

class ScriptEngine {
  public:
    explicit ScriptEngine(ScriptLimits limits = {});
    ~ScriptEngine();

    bool Initialize(std::string *error = nullptr);
    void Shutdown();
    bool IsInitialized() const noexcept;

    bool LoadString(std::string_view chunk, std::string_view chunk_name,
                    std::string *error = nullptr);
    bool LoadFile(const std::string &path, std::string *error = nullptr);
    bool ReloadFile(const std::string &path, std::string *error = nullptr);
    bool Call(std::string_view function_name, std::string *error = nullptr);

    bool Emit(std::string_view event_name, std::uint64_t tick,
              std::string *error = nullptr);
    bool Emit(std::string_view event_name, std::uint64_t tick,
              ObjectHandle entity, std::string *error = nullptr);
    void ClearEventSubscriptions();

    bool UpdateTimers(std::uint64_t tick, std::string *error = nullptr);
    void ClearTimers();
    void ResetRandomStreams();

    bool SaveState(std::string *data, std::string *error = nullptr);
    bool LoadState(std::string_view data, std::string *error = nullptr);
    void ClearState();

    bool EvaluateNumber(std::string_view expression, double *result,
                        std::string *error = nullptr);
    ScriptStats Stats() const noexcept;
    const ScriptLimits &Limits() const noexcept;

    lua_State *LuaState() noexcept;
};

}
```

`LuaState()` is a host-binding escape hatch. Gameplay scripts MUST use the
`vangers.*` modules. The returned pointer is null before `Initialize()` and
after `Shutdown()`. It is valid only on the owning thread and only until the
next engine call that can reallocate or close the state.

### 9.2 `ScriptHost`

```cpp
class ScriptHost {
  public:
    ScriptHost(ScriptEngine &engine, std::string scripts_root);

    bool Load(std::string_view relative_path, std::string *error = nullptr);
    bool ReloadAll(std::string *error = nullptr);
    bool Tick(std::uint64_t tick, std::string *error = nullptr);
    bool Emit(std::string_view event, std::uint64_t tick,
              std::string *error = nullptr);

    const std::string &Root() const noexcept;
    const std::vector<std::string> &Loaded() const noexcept;
};
```

`Tick` performs `UpdateTimers(tick)` followed by `Emit("world.tick", tick)`.
It does not emit entity events; the world adapter does that.

### 9.3 Gameplay hooks

```cpp
class GameplayHooks {
  public:
    virtual ~GameplayHooks() = default;
    virtual bool OnEntityTick(ObjectHandle entity, std::uint64_t tick,
                              std::string *error) = 0;
    virtual bool OnGameEvent(std::string_view event, std::uint64_t tick,
                             std::string *error) = 0;
};
```

`LuaGameplayHooks` implements both by emitting `entity.tick` and the requested
world/game event. A host MAY implement `GameplayHooks` without Lua for tests or
alternative runtimes.

### 9.4 Handles

```cpp
struct ObjectHandle {
    static constexpr std::uint32_t INVALID_INDEX = 0xFFFFFFFFu;
    std::uint32_t index = INVALID_INDEX;
    std::uint32_t generation = 0;
    bool IsValid() const noexcept;
};
```

- A handle is valid when `index != INVALID_INDEX` and `generation != 0`.
- The registry increments `generation` when a slot is destroyed and wraps `0`
  to `1`.
- Old handles to a reused slot fail the generation check.
- Headless snapshots expose the handle as `index` and `generation` fields.
- Live snapshots use a separate, non-generation-checked actor id; live
  `generation` in events is fixed at `1`.

### 9.5 Lifecycle and ownership

- `GameData` MUST outlive any Lua state into which it is registered; the data
  lookup functions retain a C++ pointer to it.
- `HeadlessWorld` MUST outlive its registered `vangers.world` table and any
  scripts that use it.
- `LiveScriptSession` owns its engine, `GameData`, hooks and command queue.
- The command sink registered with `LiveScriptSession::SetCommandSink` MUST
  outlive the session or be cleared before destruction.
- A script must not retain a table past the end of the tick and assume it is
  live state; it is a copy.

## 10. Threading

- All Lua execution is single-threaded and runs on the game thread.
- `ScriptEngine`, `ScriptHost`, `GameData`, `HeadlessWorld`,
  `LiveScriptSession` and command sinks are not internally synchronized.
- Event callbacks, timers and command application MUST NOT run concurrently.
- The live bridge collects snapshots and applies commands on the same thread
  that owns the `uvs` world.
- If a future host wants background script execution, it must marshal into the
  game thread; the current API provides no such mechanism.

## 11. Persistence boundaries

The scripting layer persists only what is explicitly registered:

| Data | Persisted by default? |
| --- | --- |
| `vangers.save` values | yes, via `SaveState()` / `LoadState()` |
| Lua globals and locals | no |
| Closures and upvalues | no |
| Named event subscriptions | metadata only, via `VTS1`; callbacks must re-register |
| Named timers | yes, schedule via `VTS1`; callbacks must re-register |
| Anonymous subscriptions and timers | no |
| RNG stream state | yes, via `VRS1` in live/headless bundles |
| `vangers.content.data` | no, reloaded from `.prm` |
| headless actors/shops | yes, via `HeadlessWorld::Save()` |
| live `uvs` world | no live integration yet |

See [`host-api.md`](host-api.md#vangerssave) for the save schema and
[`sim-api.md`](sim-api.md#7-save-format) for the headless world format.

## 12. Versioning

- `vangers.api.version` is an integer and is the compatibility gate for
  scripts.
- `vangers.api.engine_version` is an informational string and MUST NOT be parsed for
  compatibility decisions.
- The script state format is `VSS1` version 1. A future incompatible format
  MUST use a new version and either migrate or reject old data explicitly.
- The headless world format is `VANGERS_HEADLESS 5`; versions 1-4 remain
  readable.
- Lua source compatibility follows Lua 5.4. Bytecode compatibility is not
  promised because bytecode is not loaded.

## 13. Current gaps

- No per-module environment, versioned manifest or per-module reload; the
  loader itself is deterministic and cycle-checked.
- No per-module reload; live reload re-executes all loaded scripts at the next
  tick.
- No per-script memory or instruction quota; limits are per VM/per call.
- No asynchronous or background execution.
- No built-in UI, dialog, quest, sensor or network event stream.
- Only named timers and named subscriptions persist, through `VTS1`; callbacks
  are re-created by script initialization. Arbitrary globals are not saved.
  RNG streams are saved separately through `VRS1`/`VLS1`/`VHLS1`.
- No debugger, profiler or source mapping beyond Lua chunk names and host
  tracebacks.
