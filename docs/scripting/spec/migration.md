# Migration phases, testing and acceptance

Status: target migration tracking, not a description of the current API. The
as-built contract is in the other spec files; the domain coverage is in
[`scope.md`](scope.md). This document turns the phase and quality plan into an
updatable checklist.

Snapshot date: 2026-12-07.

The canonical feature-level status is [`checklist.md`](checklist.md). This
document tracks phases, prerequisites, testing and acceptance.

## 1. Current implementation snapshot

This is what exists on the branch at the snapshot date, independent of the
target:

| Area | State | Notes |
| --- | --- | --- |
| Lua 5.4.8 runtime | done | vendored, sandboxed, limits, traceback, stats |
| Events/timers/RNG | done | tick-based; named streams; no wall clock |
| `vangers.save` | done | `VSS1` v1, deterministic binary state |
| Handles and command buffer | done | generation-checked handles; generic validated `vangers.commands` over host queues |
| `ScriptHost` | done | trusted root, deterministic `vangers.api.require` and manifests, reload clears callbacks/timers |
| Module loader | done | `vangers.api.require`, cache, cycle detection, per-module environments, module return values and text manifests |
| Read-only `.prm` data | done | items, mechs, worlds, towns, passages, prices |
| Headless harness | done | actors, shops, movement, town/travel, async universe orders, save/load, replay |
| Live Lua integration | decision batch done | bootstrap, scalar decision bridge (movement, trade, AI events, bunch/quests, combat, dialogs), main-menu session decision, text bridge, startup mods, save contract and FX/audio sinks; UI renderer and network transport remain (`INT-09`, `INT-13`) |
| Shared RNG and replay | done | `core::rng` shared by Lua/C++; `core::LegacyRandom` + Lua legacy streams; migrated domain call orders use `rules/legacy.lua` |
| Full game-core headless | not started | current harness is not the real game core |
| Core trade/shop | done | prices, stock, demand, mech formula, inventory |
| Live snapshots | done | actors, items, armor/unit state, shop item/mech lists |
| World AI messages | done | `game.lst` `NumMessage` mirrored in `scripts/data/world_messages.lua`; `scripts/ui/panels/world_messages.lua` selects EN/RU lines; C++ applies type/time/color/text to `aiMessageData` and keeps `aciPromptData` rendering with the `game.lst` fallback |
| Live item commands | done | add/remove with box validation, drop/attach/detach, Gluek use and gun fire/reload/mode |
| Live item trade | done | buy/sell on prepared ActInt lists |
| Live bunch stage | done | `set_stage` when shop closed |
| Live movement/travel | done | live-unit `move`/`enter_town`/`travel`; universe `enter_town`/`travel` for sleeping NPCs; arbitrary off-screen waypoints are a post-migration feature (ADR-0002) |
| Live mech trade | done | `buy_mech`/`sell_mech` on prepared ActInt lists; live trade-in/raffa semantics |
| Live mech energy/state | done | unit `has_unit`, energy, oxygen and volume snapshots; `set_energy`/`set_oxygen` commands with unit clamp |
| Live script persistence | done | `VLS1` v2 save-table + shop snapshot + `VRS1` RNG + named `VTS1` runtime schedules appended to `savegame/saveNN.dat`; v1 blobs and fresh VMs restore without a shop snapshot |
| AI, combat rules, quests, dialogs, UI | done | shadow/replay rules for AI reactions/guards, combat, quests, dialog selection, text catalogs, content packs and TOML layouts |
| Mods/manifests | done | `mod.toml` discovery, per-module isolation, safe disable, API checks, trusted-mod policy, content packs and text catalogs; cryptographic signing remains external |
| Profiler/console | done | `ScriptStats`, diagnostics, profiler and console API |
| Cross-platform CI | partial | Windows MSYS2/MSVC verified here; Linux/macOS workflows exist; Android/Emscripten not verified in this workspace |

Current tests cover the runtime, host, data, module loader/manifests, shadow
rules, legacy RNG call-order adapters, mech trade pricing, energy/oxygen,
combat damage, armor and device install rules, trap impulse rules, bunch stage
advance, headless neighbor queries, reward/rating and item effect timer rules,
versioned save schemas/migrations, live hot reload, generic command
queue/validation/results, Lua diagnostics/profiler, headless world, core shop,
core universe/orders, shared RNG/order replay, a
1000-NPC AI replay with p50/p99 budgets, deterministic handle/command/save
fuzzing, Lua GC/memory benchmarks, dialog command-effect evaluation, a full CTest CI matrix on the migration branch,
a Lua headless AI destination/order
driver, headless save bundles with automatic RNG state, live session (including
movement, resource and universe order queueing), live inventory, live trade,
live movement/order commands and snapshot/neighbor queries for player and
off-screen NPCs (queue-level coverage), live trade/item and mech restock, the C++/Lua combat replay
mirror, named runtime timer persistence, explicit
tick phases, replay metadata, typed command/trade events, shop stock/poponka and
world item shadow rules, tabutask/cult-game town match, bunch game exit/wait-end, vanger
spot arrival, route and off-screen emu decisions, kill-static/race-start,
rating, theft arrest/sell-move, ActInt treasure import cleanup, device detach,
gun fire/ammo, gun fire/wait phases, Terminator/BEEBBANOZA gates, gun-device
timers/DeviceOut/function expiry, nearest-target scan, insect spawn/touch,
jump-ball quant/touch gating, function active phase, beeb colors, energy regen,
sensor randomize/luck/update gates, weapon range, shell/mole upkeep, vanger
and an authored Lua rule suite in `scripts/tests` covering core, rules,
universe, dialogs, UI/session state, net/player intents and AI modules, AI
destination differentials, live save codec round-trips, FX/audio intent
queues, mod-defined item data, trusted-mod policy, legacy `#define` import,
per-screen UI action flows with textual reference snapshots and p99
performance gates, TOML content packs and text catalogs, static layout parsing
for all nine screens, world/escave/spot/passage state transitions, initial item
world/crypt generation, AI reactions/guards, lifecycle pickup/drop/use plans
and the migration gate checker.
collision, race wait/farmer spawn, spot departure, buy-counter clamps, water
death effects, mech sale selection, harvest cleanup, escave departure,
destroy-phase effect intents, exit
destinations, cirt delivery, dialog command effects, shop import/passenger
target rules, inventory/device visuals, race-end penalty, jump-ball intents,
bullet touch impulse, tabutask erase/cycle/activation rules, race/harvest start
plans, route planning, stocked-slot sampling, race join/start-goods, delivery/
cult-goods rules, pending tabutask items, destroy media, legacy v1 save
bundles, emu tick gates, sensor/door shadow
rules, dialog answer/variant/cell selection, ACCESS composition, grid flow,
phrase expansion, special phrase selection and seeded dialog snapshots, live
trade-rule shadow and live state hash replay. They do not
cover the target
combat/quest/dialog/UI domains or memory/GC budgets.

## 2. Phase plan and status

The phase definitions and estimates come from
[`game-logic-scripting-plan.md`](../../../game-logic-scripting-plan.md),
section 8. Status is relative to this branch, not to the estimate.

| Phase | Target deliverables | Exit criterion | Current status |
| --- | --- | --- | --- |
| **0. Audit and spike** | runtime ADR, Lua/QuickJS benchmarks, domain map, baseline metrics, headless plan | runtime chosen, budgets and risks known | partial: Lua chosen and ADR exists; benchmark/baseline artifacts are not in this workspace |
| **1. Runtime and build** | `lib/lua`, engine, CMake options, sandbox, hot reload, logging, tests, platform builds; extract `vangers_core`/headless target | module loads and runs on Windows/Linux/macOS/Android/Emscripten; headless test passes | partial: runtime/engine/sandbox/core/headless pass on Windows; live hot reload exists, non-Windows smoke is missing |
| **2. Host API v1** | handles, snapshots, commands, event bus, timers, RNG, save registry, profiler, API docs | API stable and tested; domains can be written against it | partial: handles, events, timers, RNG, save, module loader, diagnostics/profiler, generic validated commands, migration controls, failed-module cache/disable, per-module environments, runtime callback removal, filtered live queries and docs exist; quest/UI snapshots remain |
| **3. Rules and data** | Lua prices/damage/armor/energy/device compatibility; data modules; shadow comparison | 100% golden tests; zero shadow differences; `rules=on` | done for migrated rule/data domains; live device/weapon execution remains |
| **4. Economy and quests** | Lua shops, assortment, tabutasks, cult games, rewards; shop/quest UI | buy/sell/mech trade/quest scenarios pass; save/load; shadow | partial: basic shops, item/mech trade, item restock, demand, stage, shop stock plan/poponka, world item, tabutask/passenger offer, rating and theft helpers; full quest flow remains |
| **5. AI and combat** | Lua AI/NPC behavior, device/weapon/sensor rules | 1000-NPC replay; p99 within budget; no regressions | partial: 1000-NPC replay/p99, headless Lua AI reactions/guards and a destination/order driver pass; live AI routing remains C++ |
| **6. UI and legacy DSL** | Lua/TOML screens, dialogs, inventory; remove `iscript`/`ascript`/`script_compiler` and `.scb` | all screens work; old DSL unused; compiler removed | partial: Lua screens/TOML layouts, named event bridge and diagen logic exist; the parser/compiler, `.scr`/`.inc` sources and `.uib` containers are removed, native widgets are built from generated TOML, and runtime callbacks dispatch through the named action registry. Layout migration of the remaining native drawing is open |
| **7. Stabilization** | remove legacy C++, docs, modding guide, profiling, platform sign-off | all success criteria; release candidate | partial: docs, profiling, gates and content pipeline exist; legacy removal and platform sign-off remain |

### 2.1 What "partial" means for Phase 2

The current API is not yet the target `Host API v1`:

- no full versioned manifest or API compatibility checks;
- no full live/headless save parity for every domain.

Those are API work, not gameplay content.

### 2.2 What "partial" means for Phase 3-4

The existing slices are foundations, not completion:

- trade formulas are shared through C++ `vangers_core` and exposed in headless
  and live flows;
- shadow parity rules exist for items, mechs, trade, combat, armor, energy,
  devices, rewards, sensors, economy, shop stock and quest formulas; the legacy
  C++ implementations remain authoritative;
- damage, armor mitigation, energy, devices and item effects are not switched
  to Lua decisions yet;
- full shop assortment generation, steal/delivery UI flow (theft formulas are
  extracted), quest state machines, full quest/rating flows are not in Lua;
- quests and their UI do not exist.

## 3. Domain order

The planned order and current state:

| Order | Domain | Current state | Notes |
| ---: | --- | --- | --- |
| 1 | Rules and data: prices, damage, armor, energy, compatibility, item/mech params | partial | prices/trade and shadow rules exist; Lua decisions are not enabled |
| 2 | Economy and quests: shops, assortment, tabutasks, cult games, rewards, rating | partial | basic shop/trade, stock plan/poponka, world item, tabutask/passenger offer, rating and theft helpers; full quest flow remains |
| 3 | AI and active actors: vangers, dolly, fly farmer, bunch, guards, world/escave/spot state machines | partial | vanger/dolly/farmer rules plus reactions, guards and headless world state; live routing remains C++ |
| 4 | Player and combat: devices, weapons, abilities, sensors; physics stays C++ | partial | snapshots, item/resource/move commands, lifecycle/device/weapon rules and shadow tests; live device/weapon execution remains |
| 5 | UI and dialogs: screens, menus, shop, inventory, dialogs; replace old DSL | not started | no UI action API |
| 6 | Session flow: RTO transitions, load, main menu decisions | not started | C++ loop stays |
| 7 | Network (optional): server-side validation with shared Lua modules | partial | protocol 6/port pinned and shared Lua command/event validation exists; Rust server binding remains external |

## 4. Prerequisites before domain work

The following must land before the target domain modules can be written
cleanly. Without them, domains will either depend on host-specific APIs or
recreate them:

1. **Module loader.** `vangers.api.require`, text manifests, TOML `mod.toml`
   discovery and per-module environments provide deterministic dependency
   order, API checks and isolation; content definitions remain.
2. **Phase scheduler.** `pre_tick`, `entity.tick`, `world.tick`, `post_tick` with
   per-phase command application and a C++-only `frame`; post-tick side-effect
   intents remain.
3. **General world/entity query surface.** Positions, distances, nearest
   queries, stable handles and component access, with C++ navigation
   primitives.
4. **General command surface.** `vangers.commands` for movement, combat,
   devices, trade, UI and session transitions, with per-command validation and
   results.
5. **Content pipeline.** TOML/Lua definitions, conversion tooling and a
   validator against the existing `.prm`/`.inc` tables.
6. **Persistence schema.** Registered save keys, version/migration hooks, RNG
   and timer state where needed, and replay metadata (API version, script
   hash, seed).
7. **Diagnostics and mod isolation.** Profiler/console and diagnostics exist;
   `ScriptHost` runs modules in isolated environments and `DisableModule`
   removes their callbacks/timers safely. Versioned/API compatibility checks
   remain.
8. **Migration controls.** `--scripting=off|shadow|on` and
   `--script-domain=items,trade` are implemented in `core::ScriptingConfig` and
   applied by the live bridge. Supported domains are `items`, `trade`,
   `movement`, `universe` and `resources`; an empty list enables all. Shadow
   mode records validated commands without applying them.
   `--legacy-screens=on|off` (or `VANGERS_LEGACY_SCREENS`) keeps the legacy
   screen/save fallback during the transition and defaults to on.

The current spec documents the subset that exists; it must not be used as a
reason to skip these prerequisites.

## 5. Shadow mode and fallback

Every migrated domain follows the same process:

1. Capture characterization/golden values from the current C++ behavior.
2. Extract a pure C++ decision function with no side effects.
3. Implement the same decision in Lua.
4. Run both in shadow mode and compare results/state.
5. Log differences with seed, tick, handle/id and input context.
6. After zero differences over the replay set, enable Lua by default.
7. Remove the C++ fallback only after stabilization and release acceptance.

For stateful domains (AI, quests), use replay: record inputs, seed and ticks;
run C++ and Lua; compare hashes of key fields at checkpoints. Keep the fallback
until the domain is accepted. A Lua error must not crash the game; the host
disables the module or falls back according to policy.

The host now exposes the migration controls: `--scripting=shadow` runs scripts
without applying their commands, and `--script-domain=items,trade` limits which
command categories a script batch may submit during a stepwise rollout.

## 6. RNG, replay and determinism

The target rules:

- no `math.random`, `os.time` or `os.clock` in scripts;
- use named `vangers.rng` streams: `world`, `ai`, `combat`, `economy`, `fx`,
  `ui`, `net`;
- map Lua streams to existing C++ `RND()` call order during migration when
  behavior must stay identical;
- do not expose the global `RNDVAL` directly;
- state that affects the world must enter save/replay;
- iterate entities by sorted handles, never by Lua hash order;
- prefer integer arithmetic; document floating-point tolerances;
- use the same Lua version/build flags without JIT for deterministic runs;
- replay metadata includes API version, script hash and seed.

Implemented mapping: `vangers.rng.legacy_*` and `vangers.rng.legacy(name)`
reproduce the original 31-bit `RND()` update and zero/limit behavior. A ported
domain sets the captured `RNDVAL` with `legacy_set_state` and consumes its named
stream in the original call order. Shop price (`RND(3)`, `RND(2)`) and stock
(`RND(5)`) are mapped and covered by `core_rng` and `script_engine`; the live
bridge exposes `vangers.world.state_hash()` and `script_live_replay` compares
per-tick hashes, script state, RNG state and world snapshots.

UI/dialog streams may be separate if they cannot affect world state. Any
accepted behavior change must update golden tests explicitly.

Cross-platform replay rules:

- replay hashes are FNV-1a over integers, booleans, strings and save blobs;
  wall-clock time, audio, rendering and allocation addresses are excluded;
- gameplay decisions that use floating point are shadow-compared with the
  documented tolerance in their rule tests, not folded into the bit hash;
- integer-only paths (`core`, shop, save, RNG streams, command queues) are
  expected to be byte-identical on Windows, Linux and macOS;
- platform-specific differences are recorded here rather than hidden by
  loosening hashes.

## 7. Save compatibility

- C++ owns the save container, file IO and schema/version mechanics.
- Lua registers state and migration hooks; it does not write raw save files.
- Old saves must load; new saves must round-trip.
- The present `VSS1` (script values), `VRS1` (RNG streams), `VTS1` (named
  timers/subscriptions), `VRM1` (API/source hash/tick metadata), `VHLS1`
  (headless world+script+RNG+runtime+metadata bundle) and `VANGERS_HEADLESS 5`
  (harness world) are current formats, not the final full-game save schema.
- Live script persistence appends an optional `VLS1` v2 blob after the normal
  save sections. It carries `VSS1` values, a `VRS1` RNG stream snapshot, a
  `VTS1` named runtime state and a shop snapshot (town, stage, items, mechs,
  owned mechs, revision). v1 blobs without the shop section still load; the
  next live tick republishes the legacy shop.
- Save state should include only what is needed for gameplay, not caches,
  per-tick snapshots or live actor ids.

## 8. Testing matrix

| Level | Target | Current coverage |
| --- | --- | --- |
| Unit C++ | bindings, handles, commands, save, sandbox limits | runtime/host/live/core tests exist |
| Unit Lua | pure rules, AI decisions, data parsers | small parity rules only |
| Golden/characterization | prices, damage, assortment, phrases, UI states | trade/data shadow and probe; no combat/dialog/UI |
| Replay/differential | C++ vs Lua over recorded inputs/seeds | headless byte-identical replay; live state-hash replay; legacy shop RNG call order; no C++/Lua differential for combat/quests |
| Integration | new game, escave, shop, combat, death, save/load | headless harness and live smoke; not full game |
| UI | screen scenarios, focus/hotkeys, reference screenshots | none |
| Performance | p50/p99, memory, GC pauses, binary/assets | 1000-NPC tick p50/p99 harness; no memory/GC or full-scene budget harness |
| Platform smoke | Windows/Linux/macOS/Android/Emscripten | Windows builds verified here |
| Fuzz | random handles/commands/data; no crash/UB | none |

The required budgets from the plan are: p99 logical script tick **<= 3 ms**
at 20/60 Hz, and **<= 1 ms** per frame for frame-driven UI/animation hooks at
60 FPS on reference hardware.

## 9. CI and platform targets

The plan requires:

- Lua and headless builds on Linux, macOS and Windows;
- `ctest` plus Lua tests;
- short replay scenarios without rendering;
- performance thresholds (non-blocking early, then p99);
- `clang-format` for C++ and `stylua`/`selene` for Lua if adopted;
- Emscripten and Android smoke jobs (at least build and `--script-self-test`).

Current status: Windows MSYS2 and MSVC builds/tests are verified in this
workspace; the remaining platform matrix is target work.

## 10. Legacy DSL removal

Policy:

1. freeze: no new features in `iscreen`/`actint` DSLs;
2. convert data and screens one at a time;
3. keep a legacy flag for old saves/screens during transition;
4. after acceptance, delete `iscript`, `ascript`, `script_compiler`, `.scb`
   and the old numeric callback tables;
5. keep only C++ widget/rendering code needed by the replacement.

Conversion tooling from the plan:

- `tools/legacy_script_import` converts `data/iscreen/scripts/*.inc` to Lua
  screens + TOML layout and `data/actint/*.inc` to Lua data/behavior, with a
  report of manual work;
- a validator compares ids/names/sizes/strings against `uvsItemTable`,
  `uvsMechosTable` and `WorldTable`;
- converted originals stay under `legacy/` until acceptance, then are removed.

The old DSL is a data source and migration reference, not a second target
runtime.

## 11. Acceptance criteria

From the migration plan:

- at least **80% of "decision" code** (rules, AI, economy, quests, UI flows)
  is in Lua, measured by the domain/decision registry, not line count;
- no new gameplay code in C++ after Phase 3 except bindings and system
  functions;
- no new or modified `*.scr`/`*.inc` gameplay files; old DSL files are
  decommissioned;
- 20 Hz and 60 Hz modes work; p99 logical tick **<= 3 ms**; frame-driven UI
  hooks **<= 1 ms** at 60 FPS on reference hardware;
- deterministic replay: same seed/input gives the same state hash on one
  platform; cross-platform differences are documented;
- old saves load; new saves round-trip;
- protocol 6 and the Rust server remain compatible; no network regressions;
- green CI on Windows/Linux/macOS; smoke builds for Emscripten and Android;
- a mod can add an item, quest or screen without rebuilding the game;
- every closed `INT-*` row has a live-path test (not only a shadow/headless
  test), and the normal tick calls the Lua decision;
- `OUT-*` areas remain C++ and are not counted as migration debt.

## 12. Open decisions

These are not settled by the current implementation or by this document:

| Decision | Current position | Status |
| --- | --- | --- |
| Lua vs QuickJS-ng | Lua 5.4.8 chosen and vendored | resolved for now; Phase 0 benchmark gate not recorded in this workspace |
| server-side scripts | no tracked server source; `vange-rs/bin/server` is an untracked Rust prototype | deferred by [ADR 0003](../../adr/0003-defer-platform-headless-and-server.md) |
| Android/Emscripten smoke | Windows/Linux/macOS CI is green; mobile/wasm not critical now | deferred by [ADR 0003](../../adr/0003-defer-platform-headless-and-server.md) |
| full game-core headless | only a testing use case; `HeadlessWorld` covers current tests | deferred by [ADR 0003](../../adr/0003-defer-platform-headless-and-server.md) |
| UI layout | TOML static layout + Lua behavior; `LayoutUiRenderer` is live for main menu, options, graphics and save slots over `ivMap`/terrain fonts; remaining screens still hand off to legacy `iScreen` | partial - `INT-09` |
| UI language | `scripts/ui/text.lua` keeps EN/RU catalogs, `renderer.set_language` follows `lang()`, and the C++ renderer converts labels to CP866 | done - `UI-15` |
| live UI automation | `--ui-test` scenario drives named actions plus hover/click/key input, saves 800×600 BMPs and state dumps; `ctest ui_harness` compares main-menu/options/load-menu goldens in EN and RU with fixture saves | partial - `TEST-13` |
| save compatibility horizon | proposal: load all versions while `uvsVersion` is supported; test migrations | open |
| mod signing | proposal: sandbox + manifest first, signatures later | open |
| reference hardware for p99 | Steam Deck / mid laptop / wasm browser still to be fixed | open |
| `iscreen` widgets | proposal: keep as the C++ rendering layer, not a scripting language | open |

## 13. Risks and update checklist

Key risks from the plan: scope creep, Lua/GC performance, RNG-order changes,
save breakage, server desync, old-DSL coupling, mod crashes, platform limits,
API leakage and permanent C++/Lua mixing. Mitigations are domain flags, shadow
tests, budgets, versioned API/save, replay and fallback removal only after
acceptance.

When a slice lands, update:

- [ ] row status in [`checklist.md`](checklist.md);
- [ ] status in [`scope.md`](scope.md);
- [ ] phase/domain status in this document and the master plan;
- [ ] as-built API docs (`runtime`, `host`, `data`, `sim`, `live`);
- [ ] tests and replay coverage;
- [ ] `vangers.api.version` if an existing script can break;
- [ ] save/migration version if persisted state changes;
- [ ] fallback/shadow status and accepted behavior changes;
- [ ] performance numbers if the slice touches a budget.

A domain is complete only when its behavior, commands, events, persistence,
tests, documentation and fallback policy are all addressed.

## 14. Runtime integration and remaining logic

The repository now has a live scalar decision bridge: `LiveScriptSession`
installs `core::GameplayDecisions` hooks that call `scripts/live/decisions.lua`
from the real C++ rule functions. Movement/order, trade prices, AI events,
bunch/quests, combat damage and dialog phrases use Lua with a C++ fallback;
`road.cpp` asks Lua for the main-menu decision, `dgFile` uses the live text
bridge, startup loads `mods/`, and `LiveScriptSession::Tick` drains FX/audio
intents to host sinks. `INT-09` (final UI acceptance) and `INT-13` (network
transport/server validation) remain. `MIG-02..MIG-07` are closed by their
linked `INT-04..INT-11` rows; `MIG-01` waits on `UI-14`/`LEG-07`/`LEG-08`,
and `MIG-08` waits on `INT-13`.

### 14.1 Phase A — UI and session

1. Build the C++ widget renderer that consumes `scripts/ui/layouts` and
   dispatches named actions to `scripts/ui/screens`/`state`.
2. Move `MainMenuRTO`, escave, shop, inventory, parameters, dialog, quests and
   results decisions to Lua; C++ keeps rendering, input, focus and animation.
3. Route `road.cpp` session decisions (new game/load/continue/death/results)
   through `scripts/session/state.lua`.
4. Wire `vangers.content.text` into the renderer/dialog text path; keep legacy
   `diagen*.text` as fallback only.
5. Acceptance: the game runs all screens with the Lua/TOML path; `iscreen`/
   `actint` runtime is no longer required for normal play. The replacement
   must be 1:1: reuse the original bitmaps/AVI/palettes/fonts, anchors,
   coordinates, `ScreenOffs`, scaling, frame counts and animation timings.
   Deterministic EN/RU goldens plus live 800x600/1280x720 comparisons must
   pass before `UI-14`/`LEG-07`/`LEG-08` delete the parser, compiler and numeric
   callbacks.

### 14.2 Phase B — world, AI, combat

1. Wire `scripts/universe/*` decisions into `uvsWorld`/`uvsBunch`/`uvsVanger`
   ticks: stage, cult game, quest, tabutask, resource and departure decisions.
2. Wire `scripts/ai/*` into the live AI tick for profile, reaction, guard and
   destination decisions; C++ keeps perception, A*, raycast and movement.
3. Wire `scripts/rules/*` into live combat/device/item gates; C++ keeps
   projectile flight, collision and device execution.
4. Acceptance: per-domain live differential replay matches C++; p99 gates stay
   green; no shadow-only path remains for the wired domains.

### 14.3 Phase C — dialogs, content, network, FX

1. Move diagen condition/phrase/effect selection to Lua; keep data/render in
   C++ and legacy text as fallback.
2. Load validated content packs, mods and text catalogs at game startup.
3. Drain `vangers.net` actions in the live bridge and bind
   `scripts/net/validate.lua` in the server.
4. Drain `EffectRequests`/`AudioRequests` in the live bridge; playback remains
   C++.
5. Define and test a save contract for wired module state (`VLS1` extension or
   `vangers.save` registry).
6. Acceptance: live startup with a mod works; network intents are validated by
   the shared Lua module; FX/audio queues are bounded and applied; save/reload
   restores wired module state.

### 14.4 Non-goals

`OUT-*` rows remain C++ and are excluded from `INT-*`/`MIG-*`:
renderer/widgets/fonts/video/animation/camera, input/focus/platform, physics/
collision/terrain/pathfinding/projectiles, audio/video playback, resource IO,
object lifecycle/serialization, network transport/protocol 6, direct pointer
access and new legacy-DSL features.

## 15. Extensible entity types

A separate follow-up changes the content boundary without moving rendering or
physics into Lua: add a sealed type registry, C++ driver classes and bounded
Lua behavior hooks so mods can add new object/effect/sensor/engine types,
worlds, towns, mechs, items, music, sounds and tabutasks. Phase 1 (registry,
base catalog and read-only `vangers.content.types`, on by default with
`--ext-types=off` as the legacy opt-out) is
implemented; C++ TOML content packs and Lua type registration are implemented,
while lua drivers and the remaining data-only live-loader wiring
(mech/world/town/sound) remain planned. Data-only items and music are wired
into the live game.

The plan deliberately narrows `OUT-06`: C++ keeps object pools, lifetime,
serialization containers and network transport; Lua only defines type metadata
and lifecycle hooks for registered lua types. `OUT-01` (renderer),
`OUT-03` (physics), `OUT-04` (audio playback) and `OUT-05` (resource IO) stay
C++.

See [`extensibility.md`](extensibility.md) for the architecture, schemas,
phases, risks and acceptance gates. It is not part of `UI-14`/`LEG-07`/
`LEG-08` and must not start before those are accepted unless explicitly
prioritized.
