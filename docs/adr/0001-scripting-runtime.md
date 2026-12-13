# ADR 0001: Embedded Lua for gameplay scripting

- Status: accepted
- Date: 2026-12-06
- Context: [game logic scripting plan](../../game-logic-scripting-plan.md)

## Context

Vangers mixes engine code and gameplay rules in C++ and has two in-house
script dialects (`iscreen` and `actint`). The project needs one popular,
embeddable language for rules, AI, economy, quests, dialogs and UI flow, while
physics, rendering, audio, input, networking and platform code remain in C++.

The runtime must build on Windows (MSVC/MinGW), Linux, macOS, Android and
Emscripten, and it must support deterministic execution, sandboxing, hot reload
and low memory usage.

## Decision

Use **Lua 5.4.8 (PUC-Rio)** as the embedded scripting runtime.

The runtime is vendored in `lib/lua` and exposed through `vangers_script`.
The Script Host opens only the safe standard libraries (`base`, `table`,
`string`, `math`, `utf8`, `coroutine`). `io`, `os`, `package`, `debug` and the
file-loading base functions are not exposed. `math.random`/`randomseed` are
disabled; gameplay code must use the host RNG streams.

The in-house `iscreen` and `actint` dialects are frozen for new gameplay code
and will be replaced by Lua modules plus declarative data (TOML) as described
in the plan.

## Why Lua

- 64-bit integer semantics fit the legacy integer-heavy code and deterministic
  rules better than JavaScript numbers/bitwise operations.
- Tiny, portable C runtime; no JIT requirement for wasm/Android.
- Coroutines simplify scripted sequences, dialogs and AI tasks.
- Mature embedding story, sandboxing and hot reload.
- MIT license; compatible with the project's GPLv3 distribution.
- The Rust server can run the same modules via `mlua` if shared server-side
  validation is added later.

## Consequences

- Gameplay scripts are data/behavior modules, not a second engine. Scripts get
  handles and snapshots, and return validated commands.
- The C++ side must keep the persistent state and save format authoritative.
- Every scripted domain needs golden/replay tests before its C++ fallback is
  removed.
- Lua GC pauses and instruction budgets must be measured in Phase 0/1.
- The old `iscreen`/`actint` interpreters remain temporarily as migration
  sources, but no new gameplay logic is written for them.

## Alternatives considered

- **QuickJS-ng**: viable if JS/TypeScript sharing becomes a hard requirement;
  weaker integer semantics and an extra runtime size. Re-evaluate only if Lua
  fails the Phase 0 performance/platform gate.
- **LuaJIT**: fast on desktop, but wasm support is poor and semantics differ
  from PUC Lua. Not the baseline.
- **V8**: too large for Android/Emscripten.
- **Python/C#**: runtime size and pause characteristics do not fit the game.
- **In-house DSL**: rejected; this is the system being retired.
