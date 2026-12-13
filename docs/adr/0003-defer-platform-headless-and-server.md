# ADR 0003: Defer Android/Emscripten, headless core and server validation

- Status: accepted
- Date: 2026-12-07
- Context: [migration plan](../scripting/spec/migration.md), [checklist](../scripting/spec/checklist.md)
- Related: [ADR 0001](0001-scripting-runtime.md), [ADR 0002](0002-preserve-legacy-behavior.md)

## Context

The live scripting migration is complete enough to call Lua from the real
movement, trade, AI, bunch/quest, combat, dialog, session, text, mod and
FX/audio paths. Four areas remain:

- platform smoke coverage (`TEST-09`, `GATE-09`);
- full game-core headless (`RT-22`);
- server-side network validation (`INT-13`);
- the UI renderer (`INT-09`) and legacy UI removal (`UI-14`, `LEG-07`,
  `LEG-08`).

Android and Emscripten are not required for the current desktop milestone.
`RT-22` currently has only a testing use case. The repository has no tracked
server source: `typescript-server/` contains only npm metadata and
`node_modules`, while the local `vange-rs/` checkout is a separate Rust
prototype with its own protocol. The C++ client network remains protocol 6 in
`src/network.cpp`.

## Decision

1. **Android/Emscripten are deferred.** Windows MSVC, Windows MSYS2, Linux and
   macOS are the current CI matrix. `TEST-09`/`GATE-09` stay partial only for
   the deferred mobile/wasm smoke jobs; they are not release blockers.
2. **`RT-22` is deferred.** Do not build a full game-core headless target until
   a non-test use case appears or an existing test cannot be expressed with the
   current `HeadlessWorld` harness.
3. **`INT-13` server validation is deferred until a canonical server exists.**
   The first step is to choose one:
   - add/track the C++ protocol-6 server, or
   - adopt the Rust `vange-rs/bin/server` prototype, or
   - create a new server target.
   Until then, the client-side `vangers.net` action queue remains the only
   network integration point; do not claim server-side Lua validation.
4. **`INT-09` is the next active milestone.** `UI-14`, `LEG-07` and `LEG-08`
   stay blocked on the C++ Lua/TOML widget renderer. No legacy DSL code is
   removed before that renderer is accepted.

## Consequences

- The checklist counts do not treat deferred rows as done.
- Desktop CI remains meaningful and mandatory.
- The server work starts with a repository/server decision, not with an `mlua`
  binding.
- The UI migration remains the critical path for removing the old DSL.
