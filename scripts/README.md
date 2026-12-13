# Gameplay scripts

Lua modules loaded by the Vangers Script Host. The engine exposes the
`vangers` table; gameplay code must use its modules rather than Lua's `io`,
`os`, `package` or `debug` libraries.

## Runtime status

The running game loads `live/init.lua`, the enabled gameplay modules listed in
`live/modules.toml` and optional `mods/` (domain-gated, with per-module failure
isolation). Live scripting and ext types are on by default; `--scripting=off`
and `--ext-types=off` restore the legacy paths. The bridge auto-detects this
scripts directory and the `.prm` data root, so a normal launch needs no
environment variables. The scalar `live/decisions.lua` bridge is called from the
real C++ movement, trade, AI, bunch/quest, combat and dialog rules with a C++
fallback; the main-menu session decision, `.text` bridge, FX/audio drain and save
contract are wired too. UI rendering, game playback sinks and network transport
remain open; see the `INT-*` rows in
[`docs/scripting/spec/checklist.md`](../docs/scripting/spec/checklist.md#s-lua-runtime-integration).

## Layout

```text
scripts/
  live/         live entry point and module plan (loaded by the game)
  rules/        gameplay formulas, combat, items, trade and resources
  core/         shared helpers: events, commands, save schema, diagnostics
  data/         content, text and TOML helpers
  universe/     world, escave, vanger, quest and generation decisions
  ai/           AI profile, reaction, guard and destination decisions
  session/      session/RTO state machine
  ui/           screen flow, layouts and action models
  dialogs/      dialog condition/session models
  player/       local command builders and input intents
  net/          network action and validation modules
  headless/     headless simulation scenarios
  mods/         user mods (planned)
```

## Current conventions

- A script executes in a sandboxed VM and may extend the `vangers` namespace
  (for example `vangers.rules.items`).
- Use `vangers.require("rules.trade")` for modules with dependencies. The
  loader caches by name, loads dependencies depth-first and reports cycles.
  Text manifests can register explicit paths and dependency order.
- Item and mech data is read-only via `vangers.data`; key items and mechs by
  name, not by `type` (legacy types are classes, not unique IDs).
- Use `vangers.rng` for randomness. Modern rules use named streams; a ported
  legacy domain uses `vangers.rng.legacy` with the original `RND()` call order
  and seed. `math.random` and wall-clock functions are disabled.
- Use `vangers.events` and `vangers.timer` for scheduling; timers are driven by
  the game tick.
- Keep rules free of direct C++ pointers/handles until the command API lands.
- Each migrated rule must have a C++ shadow/reference test before its old C++
  fallback can be removed.

## Current files

- `rules/items.lua` — item stowage, effect timer and hypnotise scale rules.
- `rules/mechs.lua` — mech durability parity rule.
- `rules/trade.lua` — town price lookup, purchase affordability, live
  shop-snapshot shadow helpers (stock/stage/coefficient) and legacy
  price-word/stock call-order helpers.
- `rules/legacy.lua` — RND call-order adapters for starting mechs, passengers,
  fly-farmer corn and crypt items.
- `rules/economy.lua` - mech trade bracket, luck win/penalty, goods bonus and
  harvest placement parity rules.
- `rules/energy.lua` - oxygen add/use, energy damage spill and regen rules.
- `rules/weapons.lua` - bullet scaling, energy-first spill and collision damage.
- `rules/armor.lua` - alarm threshold, low-armor check and repair rules.
- `rules/devices.lua` - CheckInDevice preconditions, install decisions and
  trap trigger/impulse rules.
- `core/diagnostics.lua` - instruction profiler, counters, metrics, trace and
  console helpers on top of `vangers.diagnostics`.
- `core/save_schema.lua` - registered save schema versions and one-step
  migrations over `vangers.save`.
- `universe/bunch.lua` - next available bunch stage selection.
- `headless/scenario.lua` — movement, enter-town and purchase scenario for the
  headless harness.
- `headless/replay.lua` — RNG draw order and RNG-driven order replay scenario.
- `headless/auto_rng.lua` — replay scenario that relies on the `VHLS1` bundle to
  restore RNG streams without manual bookkeeping.
- `ai/universe.lua` — deterministic destination policy for sleeping NPCs.
- `headless/ai.lua` — headless AI driver with cooldowns and universe orders.
- `live/init.lua` — live-game snapshot listener and item/mech/trade/movement
  command examples for `VANGERS_LIVE_SCRIPTING=1`.
- `live/modules.toml` — ordered live module plan with optional `--script-domain`
  gates and per-module failure isolation.
- `live/decisions.lua` — scalar bridge used by C++ movement, trade, AI, bunch,
  combat, dialog and session decisions.
- `live/text.lua` — raw `.text` blob source on top of `vangers.text` catalogs.
- `mods/` — optional startup mods loaded by `ScriptHost::LoadMods`.

See the [bilingual Lua and modding manual](../docs/scripting/manual/README.md)
for a complete task-oriented guide to the runtime, mods, content packs, scripted
drivers and UI layouts. See
[`docs/scripting/core.md`](../docs/scripting/core.md) for the extracted
`vangers_core` trade/shop domain,
[`docs/scripting/data.md`](../docs/scripting/data.md) for the `vangers.data`
API and the manual probe,
[`docs/scripting/headless.md`](../docs/scripting/headless.md) for the headless
loop, [`docs/scripting/live.md`](../docs/scripting/live.md) for the live
bridge, and [`docs/scripting/state.md`](../docs/scripting/state.md) for
`vangers.save`. The complete language and API contract is in
[`docs/scripting/spec/README.md`](../docs/scripting/spec/README.md); target
domains, the global checklist and phases are in
[`scope.md`](../docs/scripting/spec/scope.md),
[`checklist.md`](../docs/scripting/spec/checklist.md) and
[`migration.md`](../docs/scripting/spec/migration.md).
