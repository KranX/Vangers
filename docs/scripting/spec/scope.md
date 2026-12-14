# Target scripting scope and migration coverage

Status: target scope and gap analysis, not a description of the current API.
This document answers a different question from the rest of
`docs/scripting/spec/`:

- the other documents describe **what is implemented now**;
- this document describes **what the migration plan intends to move to Lua**
  and what is still missing.

The source of the target scope is
[`game-logic-scripting-plan.md`](../../../game-logic-scripting-plan.md),
especially sections 1.3-1.5, 4, 6 and 7. This document does not replace that
plan; it turns its domain list into a coverage matrix that can be updated as
slices land.

Snapshot date: 2026-12-07. Update the status tables when a domain changes
state. The canonical feature-level status is
[`checklist.md`](checklist.md); this document explains the domain boundaries
behind it.

## 0. Relationship to the current API specification

| Document set | Meaning |
| --- | --- |
| [`runtime.md`](runtime.md), [`host-api.md`](host-api.md), [`data-api.md`](data-api.md), [`sim-api.md`](sim-api.md), [`live-api.md`](live-api.md) | as-built contract for the current implementation |
| this document | target domain scope, module map and coverage gaps |
| [`migration.md`](migration.md) | phases, shadow/testing rules, acceptance criteria and legacy removal |

The current API spec is intentionally narrower than the target. In particular,
the current runtime has no general `vangers.world`, `vangers.entity`,
`vangers.ai`, `vangers.quests`, `vangers.ui`, `vangers.audio`, `vangers.fx` or
`vangers.net` modules. Those are target work, not hidden current features. The
deterministic `vangers.api.require` loader and text manifests exist, and each module
runs in its own environment, but versioned manifests do not.

Implemented coverage is split across the as-built documents:

| Current document | Implemented target area |
| --- | --- |
| [`data-api.md`](data-api.md) | read-only items/mechs/worlds/towns/passages/prices |
| [`sim-api.md`](sim-api.md) | deterministic headless actors, movement, town/travel, shops |
| [`live-api.md`](live-api.md) | live snapshots, items, item trade, bunch stage, movement orders |
| [`host-api.md`](host-api.md) | events, timers, RNG, save, log |
| [`runtime.md`](runtime.md) | VM, sandbox, loading, limits, C++ embedding |

Everything outside those rows is target scope, even if a similar C++ system
already exists; the permanent C++ side is listed in section 8.

## 1. Status vocabulary

| Status | Meaning |
| --- | --- |
| `implemented` | public Lua behavior exists, is documented and has tests |
| `partial` | a foundation or one vertical slice exists, but the target domain is not complete |
| `planned` | named in the target plan, but not implemented |
| `out of scope` | remains C++ by design |

A domain is not considered complete merely because data is readable or a
single command exists. Completion requires the domain's rules, commands,
events, persistence, tests and fallback policy.

### 1.1 Runtime integration reality

The live session loads `scripts/live/init.lua`, the enabled modules from
`scripts/live/modules.toml` and optional `mods/`. The scalar decision bridge now
calls Lua from the real C++ rule functions for movement/orders, trade prices,
AI event decisions, bunch/quest transitions, combat damage and dialog phrases.
`road.cpp` asks Lua for the main-menu session decision, `dgFile` asks Lua for
legacy `.text` blobs, and the live tick drains FX/audio intents to host sinks.
Rendering, input, physics, resource IO, object lifecycle, audio playback and
transport still remain C++; FX/audio intents are drained to `EffD`/`StartEFFECT`
in the game bridge. The UI renderer (`INT-09`) and network transport/server
validation (`INT-13`) are still open.

Consequences:

- `implemented` in this document means the Lua module exists and has tests; it
  does not automatically mean the live game calls it;
- `UI-*`, `UNI-*`, `AI-*`, `DLG-*`, `SES-*` and similar rows can be complete as
  headless/shadow models while their runtime integration is still open;
- runtime wiring is tracked by the `INT-*` rows in
  [`checklist.md`](checklist.md#s-lua-runtime-integration);
- `MIG-*` rows inventory C++ logic that still has no complete Lua decision
  model. `OUT-*` rows remain C++ and are not migration targets.

## 2. Target principles

The target architecture follows the migration plan:

1. **C++ owns authoritative state; Lua owns decisions.** Scripts receive
   handles/snapshots and submit commands; C++ validates and applies.
2. **Snapshot -> command.** Each phase gets a consistent view; commands are
   applied after the phase.
3. **No pointers or direct memory in Lua.** Use handles, ids and values.
4. **Single-threaded execution on the game thread.** Background work is
   marshalled through events.
5. **Scripts request effects, they do not draw or play directly.**
   `fx.spawn`, `audio.play` and `ui.open` are intents.
6. **Data separate from behavior.** Static parameters live in TOML/Lua data;
   behavior lives in Lua modules keyed by type/id.
7. **Everything is versioned.** API version, module version, save version and
   replay script hash.

The migration is behavior-based, not a line-by-line translation of C++. A
domain keeps its C++ fallback until Lua behavior passes shadow/replay and
acceptance tests.

The current implementation follows principles 1-4 inside its small surface.
Principle 5 is only trivially respected: scripts cannot draw or play audio, but
there is no intent API yet. Principles 6-7 are partially present: `.prm` is
read-only, but there is no TOML/Lua content pipeline, no module manifest and no
replay script hash.

## 3. Target execution model versus current runtime

The plan defines four phases:

| Phase | Target responsibility | Current equivalent | Status |
| --- | --- | --- | --- |
| `pre_tick` | input events, network packets, timers | `UpdateTimers` + `pre_tick` | implemented |
| `tick` | AI, economy, quests, rules; build commands | `entity.tick` + `world.tick` + host-specific command queue | partial |
| `post_tick` | UI events, audio, effects, dialogs | `post_tick` | partial |
| `frame` | C++ render/interpolation/audio only | current C++ loop | out of scope |

The live/headless order is timers, `pre_tick`, entity events, `world.tick`,
`post_tick`, then commands. Phase-specific command application and post-tick
side-effect intents remain target work; the phases themselves are exposed.

The target script context also exposes logical time (`ctx.tick`, `ctx.dt_ticks`)
and a compatibility helper equivalent to `time.legacy(ticks)` for old
`GAME_TIME_COEFF` timers. Current scripts only receive event/timer ticks; there
is no context object or legacy-time conversion.

## 4. Target module namespace

The names below are the plan's Host API v1 sketch. They are **proposed**, not
implemented, and may change before stabilization. Current equivalents are
listed only to show the gap.

| Proposed module | Purpose | Current equivalent | Status |
| --- | --- | --- | --- |
| `vangers.api` | version, config, utilities | `vangers.api.version`, `vangers.api.engine_version` | partial |
| `vangers.world` | worlds, escaves, spots, passages, spatial queries | `vangers.content.data` + live/headless snapshots | partial |
| `vangers.entity` | handles, components, lifecycle | `ObjectHandle`, `get`, `actors`, live ids | partial |
| `vangers.input` | local player, inventory, mech, input intents | player fields in `vangers.world` | partial |
| `vangers.items` | item types, params, transfer, use | `vangers.content.data` + live item commands | partial |
| `vangers.shop` | assortment, prices, buy/sell | `vangers.world.shop`, `vangers.world.buy/sell/buy_mech/sell_mech` | partial |
| `vangers.quests` | tabutasks, cult games, rewards | `vangers.tabutask` hooks/snapshots + pure helpers in `scripts/universe/quests.lua`; task offers and rewards remain | partial |
| `vangers.ai` | perception, goals, navigation requests | none | planned |
| `vangers.events` | event bus + typed catalog | implemented; `core/events.lua` validates `command.*`/`trade.*`/`mech.*` payloads | implemented |
| `vangers.commands` | generic validated command queue | `core/commands.lua` over `vangers.world.command`/`vangers.world` adapters | implemented for existing types |
| `vangers.rng` | named deterministic streams | implemented | implemented |
| `vangers.timer` | tick timers | implemented | implemented |
| `vangers.save` | registered persistent state | implemented (`VSS1`) | implemented |
| `vangers.ui` | screens, actions, UI flow; C++ widgets/render | none | planned |
| `vangers.audio` | music/sound/speech intents | none | planned |
| `vangers.fx` | explosion/particle/deformation intents | none | planned |
| `vangers.net` | high-level network actions | none; `NetworkON` only gates mutations | planned |
| `vangers.settings` | settings screens/actions | none | planned |
| `vangers.log` | logging and metrics | `vangers.log` (logging only) | partial |
| `vangers.content.data` | read-only content parameters | implemented for `.prm` | implemented |

### 4.1 Module loading

The plan examples use `require("vangers.world")` and per-domain module files.
The runtime now provides `vangers.api.require(name)` through `ScriptHost`:
dotted names map to rooted `.lua` files, modules are cached, dependencies load
depth-first in call order, cycles are reported, and text manifests add explicit
paths plus dependency ordering. `package`, directory scanning and implicit
`init.lua` discovery remain unavailable by design.

What is still missing for the target layout:

- versioned manifests and API compatibility/deprecation checks;
- mod signing/trust policy.

Each module runs in its own environment and may return a value through
`vangers.api.require`; `ScriptHost::DisableModule` removes the module's event
subscriptions and timers and leaves other modules running.

### 4.2 Capability gaps behind the module names

Even where a current API has a similar name, the target module implies more:

- `vangers.world` needs queries, distances, positions and navigation requests,
  not just read-only `.prm` tables.
- `vangers.entity` needs lifecycle, component access and stable queries, not
  just snapshots.
- `vangers.commands` covers the existing item/trade/stage/resource/movement
  types; new domains (devices, combat, UI, session) still add their own types.
- `vangers.input` needs input intents and mech/device state, not just credits
  and armor.
- `vangers.ui` needs screen flow and action validation; C++ keeps widgets and
  drawing.

### 4.3 Target C++ components

The plan's target `src/script/` layout is:

```text
engine.cpp/.h        Lua state, loading, sandbox, errors
host.cpp/.h          tick phases, scheduler, event bus
handles.cpp/.h       ObjectHandle, generation, validation
snapshot.cpp/.h      read-only snapshots/queries
commands.cpp/.h      command queue and application
bindings_world.cpp   vangers.world
bindings_entity.cpp  vangers.entity
bindings_items.cpp   vangers.items
bindings_shop.cpp    vangers.shop
bindings_quests.cpp  vangers.quests
bindings_ai.cpp      vangers.ai
bindings_ui.cpp      vangers.ui
bindings_audio.cpp   vangers.audio
bindings_fx.cpp      vangers.fx
bindings_net.cpp     vangers.net
save_registry.cpp/.h persistent script state
diagnostics.cpp/.h   profiler, trace, console
mod_loader.cpp/.h    manifests, mods, API versions
```

The current implementation has only the engine/host/game-data/headless/live
parts and a few bindings. The target layout is a roadmap; filenames may change.
The plan prefers a thin manual C API layer over a large binding framework for
the first version.

### 4.4 Target script layout

```text
scripts/
  core/       init.lua, events.lua, logging.lua
  data/       items.lua, mechos.lua, worlds.lua
  rules/      damage.lua, armor.lua, energy.lua, devices.lua, economy.lua
  universe/   world.lua, escave.lua, spot.lua, passage.lua, bunch.lua,
              vanger.lua, dolly.lua, quests.lua
  ai/         driver.lua, hunter.lua, ranger.lua, thief.lua, caravan.lua
  ui/         main_menu.lua, escave.lua, shop.lua, inventory.lua,
              settings.lua, results.lua
  dialogs/    diagen.lua, condition.lua
  mods/       <mod_name>/mod.toml, *.lua
  tests/      *.lua
```

This layout assumes the `vangers.api.require` loader and optional text manifest.
Today the live entry point is `scripts/live/init.lua`, the enabled gameplay
modules are listed in `scripts/live/modules.toml`, the rules are in
`scripts/rules/`, and the headless scenario is `scripts/headless/`. The old
`data/iscreen/` and `data/actint/` remain legacy sources until conversion.

## 5. Foundation coverage

| Area | Target | Current | Gap | Phase |
| --- | --- | --- | --- | --- |
| Lua runtime | Lua 5.4.8, sandbox, limits | implemented | none for current API | 0/1 |
| File loading | trusted root, deterministic load order | `ScriptHost` explicit loads plus `vangers.api.require` cache/cycles, per-module environments, text manifests and TOML `mod.toml` discovery | versioned manifests | 1/2 |
| Tick phases | `pre_tick`/`tick`/`post_tick` | `pre_tick` + entity/world events + `post_tick`; live typed command/trade events | post-tick side-effect intents and UI/quest event domains | 2 |
| Migration controls | off/shadow/on and domain gates | `core::ScriptingConfig` parses CLI/env; the live bridge applies shadow mode and command-domain gates | config file and per-module gating | 2 |
| Handles | generation-checked entity handles | headless handles; live numeric ids | general entity/component API | 2 |
| Headless core | real game core without SDL/audio, replayable | `HeadlessWorld` harness only | full game-core headless and replay harness | 1/7 |
| Snapshots | consistent read-only domain views | live/headless actor, shop and player snapshots plus neighbor queries | quest/UI views | 2-6 |
| Commands | generic validated command queue | `vangers.commands` batch/validation/results over item/trade/stage/resource/movement host commands | domain command types | 2-5 |
| Persistence | schema/version hooks, RNG state, timers | `VSS1` values + `core/save_schema` versioned records/migrations + `VRS1` RNG + `VTS1` named runtime state and a shop snapshot in headless `VHLS1` and live `VLS1` v2 | automatic migration application | 2/4 |
| RNG/replay | all domains deterministic, replay hashes | named modern/legacy streams; headless byte-identical replay; live state hash/replay; `VRM1` API/source-hash/tick metadata; 1000-NPC replay | domain golden sets and remaining legacy call orders | 2-5 |
| Diagnostics | profiler, trace, console, metrics | `ScriptStats` + `vangers.diagnostics` stats/eval and Lua profile/counter/metric helpers | external telemetry and remote console | 2 |
| Mods | manifests, per-mod isolation, disable on error | `ScriptHost::LoadMods` reads `mod.toml`, runs mods in isolated environments and disables loaded/failed modules by removing their callbacks/timers | API compatibility checks and signing | 6/7 |
| Platform/CI | Windows/Linux/macOS/Android/Emscripten | Windows MSYS2/MSVC verified in this workspace | Linux/macOS/Android/Emscripten smoke | 1/7 |
| Legacy DSL | frozen and removed after conversion | frozen; still present | conversion and deletion | 6 |

## 6. Gameplay domain coverage

The order follows the plan's domain sequence. Status reflects the current
branch, not the desired end state.

### 6.1 Items, mechs, weapons and devices

**C++ today:**

- `src/units/items.cpp` — item behavior, weapons, pickup/drop, effects;
- `src/units/mechos.cpp` — units, `VangerUnit::ItemQuant`,
  `CheckInDevice`/`CheckOutDevice`, slot matrices, armor/energy;
- `data/actint/items.inc`, `mech_prm.inc`, `item_prm.inc`;
- `uvsItemType`, `uvsMechosType`.

**Target Lua:**

- `scripts/rules/items.lua`, `weapons.lua`, `devices.lua`, `armor.lua`,
  `energy.lua`;
- `scripts/data/items.lua`, `mechos.lua`;
- formulas for damage, energy, compatibility, effects and use conditions.

**Current:**

- read-only item/mech data and stowage/durability parity rules;
- mech pricing, energy/oxygen, combat damage, armor repair, device install,
  item effect timers, weapon slot selection and reward/rating rules in Lua with
  core helpers and shadow tests;
- live item add/remove with box capacity;
- live item/mech trade through the prepared ActInt lists;
- armor/energy/oxygen/volume snapshots;
- lifecycle slot-fit/pickup/drop/use plans and validated device/weapon command
  builders (`scripts/rules/lifecycle.lua`, `scripts/player/commands.lua`);
- live `drop_item`, `attach_device`, `detach_device`, `use_item` (Gluek),
  `fire_weapon`, `reload_weapon` and `set_weapon_mode` commands through the
  live unit/device/gun-slot layer.

**Missing:**

- the remaining consumable effect commands and full combat property/golden
  tests.

**Status:** `partial`. **Phase:** 3 and 5.

### 6.2 Economy, shops and quests

**C++ today:**

- `src/uvs/univang.cpp` — shop generation, resources, coefficients,
  `uvsBunch` games, results, tabutasks;
- `src/actint/actint.cpp`, `ascr_fnc.cpp` — shop/inventory event flow;
- `data/actint/*.inc`.

**Target Lua:**

- `scripts/rules/economy.lua` — prices, coefficients, discounts, inflation;
- `scripts/universe/shop.lua`, `quests.lua`, `bunch.lua`, `escave.lua`;
- `scripts/ui/shop.lua`, `quests.lua`.

**Current:**

- renderer-free `core::Shop` with prices, finite stock, demand and trade
  coefficients;
- headless buy/sell, mech buy/sell and bunch stage;
- live item/mech buy/sell, item/mech restock, item assortment creation and
  `set_stage` on prepared ActInt lists;
- stock plan, stock quantity, poponka index, world item count/placement, item
  price formula, tabutask/passenger offer rules and automatic weapon/ammo
  restock shared by `core/shop_rules`, `core/world_item_rules`,
  `scripts/universe/shop.lua` and `scripts/universe/world_items.lua`;
- tabutask kill/shot/race matchers, delivery completion, sale luck, counters,
  harvest/race finish placement, race-end penalty, VANGER-target status
  transitions and cult-game reward helpers shared by `core/quest_rules` and
  `scripts/universe/quests.lua`;
- cirt container sale scoring (good/bad nibbles, current-cycle doubling,
  abort-status suppression) shared by `core::ScoreCirtContainer` and
  `scripts/universe/bunch.lua`;
- race wait ticks and harvest farmer spawning shared by `core::RaceWaitTicks`/
  `PlanHarvestFarmerSpawn` and `universe/bunch.lua`;
- race-end start-item cleanup and destroyed-goods/eleech penalty shared by
  `core::RaceEndClearsStartItem`/`PlanRaceEndPenalty`, harvest-end fly-farmer/
  farmer cleanup in `core::HarvestEndRemovesFlyFarmer`/`HarvestEndResetsFarmer`
  and `scripts/universe/quests.lua`;
- tabutask erase/cycle GOOD/BAD resolution by target/work, activation
  destination/position and tabutask-target demotion shared by
  `core::PlanTabutaskErase`/`PlanTabutaskCycle`/`PlanTabutaskActivation`/
  `PlanTabutaskItemScan` and `scripts/universe/quests.lua`;
- treasure offer/theft/delivery, ActInt treasure import rubox/stolen-state
  cleanup and passenger-sale revenge helpers shared by `core/theft_rules`/
  `core::PlanTreasureImportItem`/`PlanTreasureImportFinalize` and
  `scripts/rules/economy.lua`/`scripts/universe/quests.lua`;
- thief arrest eligibility, non-matching treasure handoff and sell-move
  mech-part/artifact source order shared by
  `core::ArrestSucceeds`/`ArrestTreasureToShop`/`ChooseSellMoveSource` and the
  same Lua module;
- thief source guards and treasure-sale outcomes shared by
  `core::ThiefSourceEligible`/`PlanSellTreasure` and the same Lua module;
- status-mask mech sale selection, random bottle selection and buy-counter
  clamping shared by `core::SelectStatusMechForSale`/`SelectRandomPoponkaIndex`/
  `ClampBuyCounter` and `scripts/rules/economy.lua`/`universe/shop.lua`;
- ActInt shop import constructor decode/encode, constructor export price,
  mech price clamp, goods export coefficient/tabutask cash and item/goods/
  passenger bounty/classification shared by
  `core::DecodeMechosConstructor`/`EncodeMechosConstructor`/
  `ClampMechTradePrice`/`PlanShopImport`/`PlanPassengerBounty`/
  `ApplyExportTradeCoefficient`/`AdjustDeviceExportPrice`/
  `AdjustAmmoExportPrice`/`AdjustExportDominance`/`FinalizeExportPrice` and
  `scripts/universe/shop.lua`;
- passenger offer item/target kind per world shared by
  `core::PassengerItemForWorld`/`PassengerTargetKindForWorld`/
  `PassengerTargetPrefersEscave` and the same Lua module;
- live shop snapshots expose per-item/mech stock counts and mech slots;
- mech pricing, trade coefficient/sell price, reward/rating (luck, goods
  bonus, harvest place, game placement rating/prizes, ranger promotion, home
  arrival outcomes/plans, tabutask luck changes, Mechosoma sneak/lost counters),
  and price-word generation use shared core rules;
- town trade/demand data in `vangers.content.data`.

**Missing:**

- steal/delivery UI flow (theft formulas are extracted), quest state machines,
  quest UI, full reward/rating flow (tabutask kill/luck, cult-game reward and
  rating-promotion formulas are extracted);
- live mech assortment generation (restock only clones existing entries);
- safe mixing of script trade and manual dragging;
- full shop panel/UI flow;
- shadow tests over real world-generation scenarios.

**Status:** `partial`. **Phase:** 4.

### 6.3 Universe, escaves, spots, passages and bunches

**C++ today:**

- `uvsWorld`, `uvsEscave`, `uvsSpot`, `uvsPassage`, `uvsBunch` in
  `src/uvs/univang.cpp`;
- world generation/update, resource and crypt updates, bunch cycles and
  transitions;
- transition decisions in `src/road.cpp`.

**Target Lua:**

- `scripts/universe/world.lua`, `escave.lua`, `spot.lua`, `passage.lua`,
  `bunch.lua`;
- state machines and decisions for discovery, availability, transitions,
  resource state, bunch stages and world events;
- C++ keeps structures, save/load, ID generation, network transport and
  rendering.

**Current:**

- read-only world/town/passage data and town trade/demand data;
- headless `core::Universe` with actor world/town, synchronous `enter_town`/
  `travel` and asynchronous `order_move`/`order_enter_town`/`order_travel`;
- live snapshots of world/town, bunch stage and shop stock, and a bunch-stage
  command;
- race-start branch/goods/luck, harvest-start score, cult-goods waiting and
  harvest/race delivery rules shared by `core::PlanRaceStartBranch`/
  `RaceStartGoodsCount`/`RaceStartLotteryWins`/`PlanHarvestStart`/
  `PlanRaceJoin`/`CanTakeStartGoods`/`CanReceiveCultGoods`/
  `PlanHarvestDelivery`/`PlanRaceDelivery` and `scripts/universe/bunch.lua`;
- next-available bunch stage selection, previous-stage lookup, resource/cirt
  cycle transitions, non-current cirt decay and cirt distribution in
  `scripts/universe/bunch.lua`, shared with
  `core::TickBunchCycle`/`BunchCirtDecay`/`AddCirtToStages`/`PreviousAvailableStage`;
- bunch dolly-index validation shared by `core::ValidateBunchDollyIndices` and
  `scripts/universe/bunch.lua`;
- live `move`, `enter_town` and multi-world `travel` through the unit/order
  layer, for actors with a live `VangerUnit`;
- live `universe_enter_town`/`universe_travel` for sleeping/docked NPCs without
  a unit, using the legacy `uvsVanger::orderT` universe route;
- town passenger-wait resource updates shared by
  `core::AdvancePassengerWait` and `scripts/universe/world.lua`;
- Boorawchick treasure release shared by `core::ShouldReleaseBoorawchick` and
  `scripts/universe/world.lua`;
- the second/minute/hour/day clock and its dominance/resource/mech/tabutask
  events shared by `core::AdvanceClock` and `scripts/rules/clock.lua`;
- cult-game entry eligibility (goods counts, race total cap, town match)
  shared by `core::CanStartCultGame` and `scripts/universe/bunch.lua`, plus the
  forward next-game stage scan (`core::NextGameStage`) and real-hunter start
  with start-goods handoff (`core::DecideRealHunter`);
- bunch game exit and harvest wait-end stage selection shared by
  `core::SelectGameExitStage`/`SelectGameWaitEndStage` and
  `scripts/universe/bunch.lua`;
- cult-game town matching for `game_soon`/`game_now` shared by
  `core::CultTownMatches`/`GameSoonMatches` and the same Lua module;
- escave mech-availability marks shared by `core::MechUsableForQuest` and
  `scripts/universe/world.lua`;
- an explicit world/escave/spot/passage state machine
  (`scripts/universe/state.lua`) with validated enter/arrive/leave/passage,
  death and respawn events;
- initial item-world placement and crypt item selection shared by
  `core::PlanItemWorlds`/`SelectCryptItem` and
  `scripts/universe/generation.lua`, wired into `univang.cpp`.

**Missing:**

- bunch game/result flows beyond the migrated rules;
- live world/bunch save/load and replay coverage beyond the harness.

**Status:** `partial` for the live engine, `implemented` for the headless state and
generation layer. **Phase:** 4-5.

### 6.4 AI and NPC behavior

**C++ today:**

- `uvsVanger::Quant/Event`, `uvsDolly::Quant`, `uvsFlyFarmer::Quant`,
  `uvsBunch`, `ActionDispatcher`, `VangerUnit::SensorQuant`;
- `AutomaticTouchSensor`, `TouchSensor` and sensor code;
- `src/units/sensor.cpp`, `src/units/mechos.cpp`.

**Target Lua:**

- `scripts/ai/*.lua` — target choice, route/mode decisions, damage/trade/flee/
  attack reactions;
- `scripts/universe/vanger.lua`, `dolly.lua`, `fly_farmer.lua` — actor state
  machines.

**Current:**

- live/headless actor snapshots and tick events;
- a direct headless `move` command for harness tests;
- a 1000-NPC replay/p99 harness driven by the shared RNG and universe orders;
- headless and live same-world neighbor queries (`vangers.world.neighbors`,
  `vangers.world.neighbors`) with deterministic distance order;
- a Lua AI destination policy and headless driver (`scripts/ai/universe.lua`,
  `scripts/headless/ai.lua`) that issues enter-town/travel orders, plus killer
  eligibility and caravan cargo rules;
- dolly movement/tail/cirt rules shared by `core::AdvanceDolly`/
  `DollyCirtStrength` and `scripts/universe/dolly.lua`, plus quant status
  guards and active target wander/approach/catch decisions
  (`core::DecideDollyQuant`/`DecideDollyTarget`);
- fly farmer lifetime/corn rules shared by `core::AdvanceFlyFarmer`/
  `CornStackAmount`/`FlyFarmerCanReceiveCorn`/`DecideFlyFarmerQuant` and
  `scripts/universe/fly_farmer.lua` (grow/remove/speed-change decisions);
- ChainMap route-hop decoding, multi-hop route planning and cirt chase decisions
  shared by `core::WorldRouteHop`/`PlanWorldRoute`/`DecideCirtChase` and
  `scripts/universe/world.lua`;
- jump color/shape reassignment shared by `core::DecideJumpColor` and
  `scripts/universe/vanger.lua` (unavailable color stage, bunch-slave to
  ranger, player-slave exception);
- vanger death/respawn setup shared by `core::PlanVangerRespawn`/
  `DestroyCountsAsKill` and `scripts/universe/vanger.lua`;
- jump target lock gate, first-visit dominance/counter, bunch-cycle unable flag,
  thief speed roll, order-shift gate and real-hunter lock shared by
  `core::CanEnterJumpTarget`/`PlanWorldVisit`/`PlanJumpCycle`/`JumpRollsSpeed`/
  `CanShiftVangerOrders`/`CanOfferRealHunter` and `scripts/universe/vanger.lua`;
- shop goods refresh-on-town-change shared by
  `core::ShouldRefreshShopGoods` and the same Lua module;
- escave/spot exit destination order and trade-item purchase guard shared by
  `core::PlanEscaveExit`/`PlanSpotExit`/`ExitBuysTradeItem` and
  `scripts/universe/vanger.lua`;
- delivered cirt strength/END_CYCLE application and world-filtered cirt
  gathering shared by `core::ApplyCirtDelivery`/`ApplyCirtGather` and
  `scripts/universe/bunch.lua`;
- the vanger event decision table shared by `core::DecideVangerEvent` and
  `scripts/universe/vanger.lua` (thief/go/arrival/fatality transitions,
  gamer branches, status and timer choices);
- the `InitAI` action/item/factor profile table shared by
  `core::ChooseAiProfile` and `scripts/ai/profile.lua`;
- the `GetAllert` threat comparison shared by `core::WeaponAllert` and
  `scripts/rules/weapons.lua`;
- bunch-slave escave/spot sleeping decisions shared by
  `core::DecideBunchSlaveEscave`/`DecideBunchSlaveSpot` and
  `scripts/universe/vanger.lua`, with caller-side RND short-circuits;
- caravan/ranger/thief escave/spot sleeping decisions shared by
  `core::DecideCaravanEscave`/`DecideCaravanSpot` and the same Lua module,
  including thief-event rolls and thief-shape skips;
- tabutask spot/escave sleeping choice shared by `core::DecideTabutaskSleep`
  and `scripts/universe/vanger.lua`;
- the spot-arrival branch plan shared by `core::PlanSpotArrival` and
  `scripts/universe/vanger.lua` (tabutask free, bunch-slave list roll, caravan
  sell-move roll, ranger refresh, thief sell-treasure roll, gamer visit);
- new-escave preparation, killer approach and respawn-world selection shared by
  `core::PlanNewEscave`/`DecideKillerApproach`/`ChooseRespawnWorld` and
  `scripts/universe/vanger.lua`;
- the off-screen emu wake/free-movement tick gate shared by
  `core::PlanEmuQuant` and `scripts/universe/vanger.lua`;
- off-screen emu movement and arrival snaps shared by
  `core::AdvanceEmuStep`/`CheckEmuArrival` and `scripts/universe/vanger.lua`,
  with caller-side RND(2)/RND(5) short-circuits;
- kill-static dominance (`core::ApplyKillStatic`) and race-start goods
  (`core::PlanStartRace`) shared with `scripts/universe/vanger.lua`;
- damage/trade/pursuit/escape/attack reaction plans
  (`scripts/ai/reaction.lua`) and guard idle/alert/engage/return-home posture
  with alert propagation (`scripts/ai/guard.lua`).

**Missing:**

- live routing/mode changes in the unit dispatcher; C++ keeps A*, raycast and
  passability.

**Status:** `implemented` for the headless decision layer, `partial` for live AI.
**Phase:** 5.

### 6.5 Player, combat, devices and sensors

**C++ today:**

- `VangerUnit::Action`, `ItemQuant`, `CheckInDevice`, `CheckOutDevice`,
  `ActionDispatcher::Quant`, `SlotIn/SlotOut`, `Prompt*`;
- `src/units/items.cpp`, `src/units/sensor.cpp`.

**Target Lua:**

- device install/remove rules, weapon modes, reload, energy, damage, effects;
- sensor/trap activation conditions;
- "can/cannot", "what effect", "what sound/particle to request" decisions.

**Current:**

- armor, energy, oxygen and cargo-volume snapshots from the active unit;
- station randomize/door-luck/oxygen/armor sensor gates shared by
  `core::PlanSensorRandomize`/`PlanSensorLuck`/`OxygenCheckpointReady`/
  `ArmorSensorRestoreNeeded` and `rules/devices.lua`;
- weapon aggregate rate and the all-slots-empty low-ammo latch shared by
  `core::WeaponRate`/`AllGunsEmpty` and `rules/items.lua`;
- the gun fire gate, fire/wait slot phase, rocket-like target source,
  jump-ball tape count, attack-radius scaling and Speetle/Crustest ammo reload
  selection shared by `core::CanStartGunFire`/`PlanGunSlotTick`/
  `SelectGunTargetSource`/`PlanGunTapeCount`/`WeaponAttackRange`/
  `DecideGunAmmo` and `rules/items.lua`;
- Terminator ground-contact gate/spare-magazine swap and BEEBBANOZA hot-bug
  spend decision shared by `core::CanTerminatorFire`/
  `PlanTerminatorAmmoOut`/`PlanBeebbanozaShot` and `rules/items.lua`;
- charged/empty gun-device timer transitions, DeviceOut restore/deform,
  function-expiry/active-phase cleanup, beeb-nation colors and energy/Gluek
  upkeep shared by `core::PlanGunDeviceTimer`/`PlanGunDeviceOut`/
  `PlanFunctionExpiry`/`PlanFunctionActiveMotion`/`PlanFunctionActiveMechanics`/
  `BeebBodyColorFromMechos`/`PlanEnergyRegen`/`ShouldUseGluek`/
  `PackVangerShellStatus`/`PlanMoleSensor`/`PlanMoleTrail` and
  `rules/items.lua`;
- starting-inventory gates (raffa, radar shapes, copte roll, stocked-slot
  rejection sampling, killer loadout) and device presence/hypnotise visuals
  shared by `core::InventoryGrant*`/`SelectStockedSlot`/`kKillerLoadout`/
  `PlanHypnotiseDevice`/`DeviceArchimedean`/
  `DeviceModulationForPassenger`/`DeviceCreatesArtefactTarget` and the same Lua
  module;
- deterministic handle/command/save-state fuzzing, Lua GC/memory benchmarks
  and a modding guide;
- the nearest-visible-target scan and vanger collision/beebonation gate shared
  by `core::SelectNearestVisibleTarget`/`PlanVangerCollision` and
  `rules/weapons.lua`;
- device install/remove preconditions and the `CheckOutDevice` branch plan
  shared by `core::CheckDevicePreconditions`/`CheckDeviceInstall`/
  `PlanDeviceDetach` and `rules/devices.lua`;
- trap trigger and falloff impulse rules in Lua (`rules/devices.lua`);
- door, tiristor, impulse and sign-play latches, cyclic delay/mode and
  elevator/escave center rules in `core/sensor_rules` and `rules/devices.lua`;
- live item add/remove and live movement/order commands for player and
  off-screen NPCs through the unit/order layer;
- headless damage and item commands;
- a deterministic combat replay mirror (`script_combat_replay`) that ticks the
  same scaled-duel scenario in C++ and Lua and compares state/hash plus golden
  final values;
- no weapon/device fire commands; inventory equip is not a legacy flow
  (ADR-0002).

**Missing:**

- device attach/detach and slot-validation commands for the legacy
  pickup/drop lifecycle; inventory equip is a post-migration feature;
- fire/use/reload commands;
- device state commands beyond the existing energy/oxygen setters.

**Status:** `partial` (snapshots, movement and sensor helpers). **Phase:** 5.

### 6.6 Dialogs

**C++ today:**

- `src/uvs/diagen.cpp`, `data/diagen*.text`, `diagen.h`;
- mood, phrase selection, item/quest reactions.

**Target Lua:**

- `scripts/dialogs/diagen.lua` — phrase generation/selection, conditions and
  effects;
- texts remain data, preferably UTF-8.

**Current:**

- diagen integer comparisons (`==`, `>=`, `>`, `<=`, `<`) shared by
  `core::ParseCompareOp`/`CompareInts` and `scripts/dialogs/condition.lua`;
- diagen `SUCCESS`/`FIASCO` luck checks shared by
  `core::DialogSuccessValue`/`DialogFiascoValue` and the same Lua module;
- diagen answer-level selection for solid and progressive queries shared by
  `core::SelectDialogAnswerIndex` and `scripts/dialogs/diagen.lua`;
- diagen answer variant code/comment lookup shared by
  `core::FindDialogVariantCode` and the same Lua module;
- the active dialog cell scan shared by `core::LocateActiveDialogCell` and the
  same Lua module;
- dialog grid flow (dormant/waiting activation, end-session sweep and
  empty-session scan) shared by `core::ActivateDialogCell`,
  `core::FinishDialogRoom`, `core::HasActiveDialogCell` and the same Lua
  module;
- dialog phrase variable expansion (`$(Name)`, unknown-name fallback,
  too-long/malformed reporting) shared by `core::ExpandDialogPhrase` and the
  same Lua module; the concrete variable values remain C++;
- special dialog phrase selection (prefix/postfix/empty/end/block/out/dead,
  including spummy last-letter) shared by `core::SelectDialogSpecialPhrase`
  and the same Lua module;
- dialog session-start flags (bios level, solid query, V-room empty) shared by
  `core::DialogLevelForBios`/`PlanDialogSessionStart` and the same Lua module;
- ACCESS AND/OR/parenthesis composition shared by
  `core::EvaluateDialogAccess` and the same Lua module;
- the CYCLE_EXIST condition shared by `core::DialogCycleExists` and the same
  Lua module;
- dialog command-effect evaluation (status promotion/degradation, luck penalty,
  weezyk level, race wait scaling, credit gifts/penalties/cap, fury level,
  world-link/crypt/transition actions) shared by
  `core::PromoteDialogStatus`/`DegradeDialogStatus`/`ScaleDialogRaceWait`/
  `ApplyDialogCreditDelta`/`CapDialogCredits`/`IncreaseFuryLevel` and
  `diagen.apply_command`;
- dialog molecule-turn phrase generation, mood/variant handoff and end-phrase
  fallback shared by `core::PlanDialogTurn` and `diagen.plan_turn`;
- a seeded dialog snapshot over answer/variant/phrase/cell/session rules with
  an FNV-1a text hash (`script_diagen_snapshot`);
- UTF-8 dialog/UI text catalogs (`scripts/data/text.lua`) with language
  fallback, placeholder validation and TOML loading.

**Missing:** routing legacy dialog cells to text keys, dialog events/UI and
full localization data checks for the shipped `diagen*.text` files.

**Status:** `partial` (logic and text bridge done; legacy text data still C++).
**Phase:** 6.

### 6.7 UI, menus and inventory

**C++ today:**

- `src/iscreen/*` — widgets, rendering, input, fonts;
- `src/actint/*` — specialized panels, shop, inventory, event flow;
- `data/iscreen` and `data/actint` scripts/layouts.

**Target Lua:**

- `scripts/ui/*.lua` — screen flow, state, action validation, transitions;
- `scripts/ui/layout/*.toml` — static layout if TOML is chosen;
- `vangers.ui` actions; C++ keeps widgets, rendering, focus, scrolling,
  animation, video and localization rendering.

**Current:**

- `scripts/ui/state.lua` provides a headless screen stack, explicit
  transition table and named action validation (`open`, `back`, `replace`,
  `focus`, `select`, `scroll`, `confirm`, `cancel`);
- `scripts/ui/screen.lua` plus `scripts/ui/screens/*.lua` define validated
  actions for main menu, settings, escave, shop, inventory, parameters, dialog,
  quests and results; `scripts/ui/flow.lua` validates shop/quest plans;
- `scripts/ui/snapshot.lua` provides deterministic textual references for
  scenario tests;
- `scripts/ui/layout.lua` parses and validates TOML layouts; nine
  `scripts/ui/layouts/*.lua` modules return TOML for main menu, settings,
  escave, shop, inventory, parameters, dialog, quests and results;
- live shop snapshot only for real widgets.

**Missing:**

- pixel/screenshot rendering tests;
- removal of the old screen DSL and runtime.

**Status:** `partial`. **Phase:** 6.

### 6.8 Session flow and RTO

**C++ today:**

- `src/road.cpp` — `GameQuantRTO`, `MainMenuRTO`, `FirstEscaveRTO`,
  `EscaveRTO`, loading/image/AVI RTOs, `GameQuantReturnValue`,
  `rtoSetNextID`.

**Target Lua:**

- decisions about the next screen/load/transition, completion conditions,
  step order and main menu;
- C++ keeps the runtime loop, timers, rendering, resource loading, video and
  audio.

**Current:** `scripts/session/state.lua` provides the headless decision state
machine (`boot`, menus, game, escave, death, results), save-aware
continue/load decisions and a sequence runner. The C++ RTO loop still owns
loading, timing and transitions. The full-game save hook stores/restores the
live scripting blob through `VLS1` v2 (`EncodeLiveSaveBlob`/
`DecodeLiveSaveBlob`) and legacy saves keep world/actor/shop state.

**Missing:** wiring the state machine into the C++ RTO loop and UI
screens; the logical new-game/escave/death/menu sequence is covered.

**Status:** `planned`. **Phase:** 6-7, session track.

### 6.9 Effects and audio intents

**C++ today:** `src/units/effect.cpp`, audio subsystem and renderer.

**Target Lua:** `vangers.fx` and `vangers.audio` request intents; C++ creates
particles, explosions, sounds and speech.

**Current:** bullet impact effect plans shared by `core::PlanBulletImpact` and
`scripts/rules/bullets.lua`: water deform/splash, dust particles, timed
particles, crater, fireball and laser explosion requests, including the
TNT-hit and GLORX RNG branches. Destroy-phase explosion placement/scale,
environment, model-explosion and crater intents are shared by
`core::PlanDestroyEffect` and `scripts/rules/effects.lua`. Water death splash,
deform, phase-11 explosion/environment and ground crater rolls are shared by
`core::PlanWaterDestroyEffect`/`WaterDestroyCrater` and
`scripts/rules/weapons.lua`. Bullet touch
impulse power/arm (including the crater Z-impulse) and vanger hit gating are
shared by `core::PlanBulletImpulse`/`PlanBulletVangerTouch`. Jump-ball power
decay/disconnect, impact crater/explosion/fireball choice and the palladium
impulse are shared by `core::PlanJumpBallQuant`/`PlanJumpBallImpact`/
`PlanJumpBallTouch`/`PalladiumImpulse` and `scripts/rules/bullets.lua`.
Execution and audio remain in C++. `vangers.fx` and `vangers.audio` provide
validated, bounded transient intent queues drained by the host. `effects.request`,
`effects.collect_destroy_requests` and `effects.audio_request` build validated
canonical effect/audio/deform/crater intents from the plans.

**Missing:** host-side consumption/rate limiting across frames and tests that
scripts cannot play/draw directly. The intent builders and bounded queues are
implemented.

**Status:** `partial`. **Phase:** 5-6.

### 6.10 Network (optional)

**C++ today:** `src/network.cpp`, protocol 6, client/server split, Rust server.

**Target:** `vangers.net` for high-level actions only (not sockets); shared
Lua rules may eventually validate server-side through `mlua`.

**Current:** live mutations are rejected when `NetworkON` is set;
`scripts/net/actions.lua` provides validated high-level chat/respawn/sync/team
intents with a bounded queue; `scripts/net/validate.lua` shares command/event
validation with a future server. State-hash desync detection and save/load
reconvergence are covered by tests.

**Missing:** host transport for the intent queue and the Rust server binding.

**Status:** `partial`, optional after the main migration. Protocol 6 is not
changed by this project.

**Phase:** optional network track after the main migration.

### 6.11 Content definitions and mods

**Current:**

- read-only `.prm` loading in `GameData`;
- no TOML/Lua content pipeline;
- text module manifests exist and `mods/<name>/mod.toml` mod discovery works;
  per-module isolation, API checks, trusted-mod policy and safe disable work;
- mods can add validated item records through `vangers.content.data.define_item`
  without rebuilding;
- `core::ImportLegacyDefines`/`tools/legacy_script_import` convert literal
  legacy `#define` data into Lua tables;
- `vangers.content` validates/registers Lua or TOML packs for items, mechs,
  worlds, towns, quests and screens; `vangers.content.text` provides UTF-8
  localization catalogs.
- data-only item definitions and music tracks are applied to the live game:
  items append to `uvsItemTable` after the base load, and
  `vangers.audio.play_music` starts catalog tracks through the live audio sink.

**Target:**

- static definitions in `data/scripts/*.toml` or Lua tables where computation
  is needed for items, mechs, worlds, quests and screens;
- behavior keyed by type/id in `scripts/items`, `scripts/mechos`,
  `scripts/data`, `scripts/ai`, `scripts/quests`, `scripts/ui`;
- a mod can add an item, quest or screen without rebuilding the game;
- API/version checks and safe disable on mod errors.

**Missing:** cryptographic mod signing and a production content-directory
installer; the validated TOML/Lua pipeline, mods and trust policy are done.

**Status:** `implemented` for the content pipeline, `partial` for signing/install.
**Phase:** 4-7.

Runtime entity *types* (new lua objects, worlds, mechs, items, music and
tabutasks) are a separate proposed scope. They are not part of `MOD-05`; see
[`extensibility.md`](extensibility.md). Rendering, physics, collision, asset
loading and audio playback remain C++.

### 6.12 Gameplay event handling

**C++ today:**

- `actint::EventQuant`, numeric callbacks in `ascr_fnc.cpp` and `iscr_fnc.cpp`;
- UI/shop/inventory switch handlers and implicit event codes;
- event ordering spread across game/UI update loops.

**Target Lua:**

- named gameplay events with typed payloads, subscribed through
  `vangers.events`;
- named UI actions instead of numeric `fncCode`/`eventCode`;
- one documented dispatch order per tick phase, with command results available
  to the next phase.

**Current:**

- `entity.tick` and `world.tick` live events;
- live command results from the previous apply phase;
- `scripts/legacy/actint.lua` named event dispatch and `scripts/ui/state.lua`
  screen events; numeric callback codes are rejected by the bridge.

**Missing:** routing from C++ UI/game code into the named Lua events, shop/
dialog/damage/quest event payloads, and full ordering guarantees.

**Status:** `partial`. **Phase:** 5-6.

## 7. Legacy DSL migration map

| Legacy piece | Current role | Target | Status |
| --- | --- | --- | --- |
| `iscreen` VM (`iscript`, `script`, `script_compiler`) | `.scr` -> `.scb` screens, events, commands | Lua screen flow + TOML layout; delete VM/compiler | replacement screens/layouts done; VM and compiler removed |
| `iscreen` host API (`iscr_fnc`, `iextern`) | settings, network, audio, slots, screens | `vangers.settings`, `vangers.net`, `vangers.audio`, `vangers.ui` | headless replacements done; host routing pending |
| `actint` DSL (`ascript`, `ascr_fnc`, `data/actint/*.inc`) | matrices, items, menus, event codes | data conversion + Lua behavior; delete DSL | data conversion + named bridge done; DSL sources removed |
| `actint` runtime (`actint.cpp`, `aci_scr.cpp`) | UI rendering and event flow | rendering stays C++; event flow moves to Lua | named Lua flow done; C++ routing pending |
| `diagen` | dialog generation | Lua logic; texts remain data | done for logic; legacy text files remain C++ |
| Numeric `fncCode`/`eventCode` callbacks | implicit old API | named Lua functions/events | closed by `LEG-08`: typed `ActIntAction` registry; numeric only in generated data and the legacy item API boundary |
| `*.scr`, `*.scb`, old `.inc` | legacy scripts/data | converted data; legacy removed after acceptance | removed; read-only fixture in `tests/fixtures/legacy_iscreen` |

Policy: freeze the old DSL, convert data and screens one at a time, keep a
legacy flag for old saves/screens, and delete the interpreter/compiler only
after the replacement is accepted.

## 8. Out of scope

These remain in C++ permanently or until a separate project changes them:

- renderer, UI widgets, drawing, fonts, video, animation, camera;
- porting the game to another engine/browser or changing the renderer model;
- input, focus, scrolling, window/platform integration;
- physics, collision, terrain, pathfinding primitives, projectile flight;
- high-frequency sensor geometry and collision checks;
- audio/video playback and speech; Lua may only request intents;
- resource loading, file IO and save-file format;
- object pools, lifecycle, serialization and network transport/protocol 6;
- direct access to C++ pointers, containers or memory;
- new features in `iscreen`/`actint` DSLs; they are frozen.

`vangers.fx` and `vangers.audio` are intent APIs, not replacements for the
renderer or audio engine. `vangers.net` is a high-level action API, not a
socket API.

## 9. Coverage summary

| Status | Areas |
| --- | --- |
| `implemented` | Lua runtime/sandbox, module loader/manifests, live module bootstrap (`live/modules.toml`, domain gates, isolated module failures), live scalar decision bridge for movement/orders, trade prices, AI events, bunch/quests, combat damage and dialog phrases, main-menu RTO decision, live text bridge, startup mods with item definitions, module save contract, live hot reload, events, timers, RNG (modern and legacy), `vangers.save` with versioned schemas/migrations, diagnostics/profiler, handles, generic validated `vangers.commands`, read-only `.prm` data, headless harness and RNG save bundle with neighbor queries, mech pricing, trade coefficient/sell price, live-style price words, energy/oxygen, combat damage, armor repair, device install, item effect timer, trap/door/impulse/sign-play sensor latches and reward/rating rules, `--scripting=off/shadow/on` and command-domain gates, live item/mech trade/stage/restock/assort/resource/movement/unit-state slices with live shop stock/stage and mech slots, live state-hash replay, live script/RNG save-load, named timer/subscription `VTS1` persistence, `VRM1` replay metadata, typed
  `command.result`/`trade.*`/`mech.*` events, 1000-NPC replay/p99 harness and an
  authored `scripts/tests` Lua rule suite, data-only pack content (`EXT-04`;
  items, main/raffa/constructor mechs, music, sounds, messages, existing-slot
  world/town replacement and full-save reapply), base type catalog (`EXT-01`;
  items, mechs, worlds, towns, passages, bunches, music, effects, sounds,
  bullets, tabutask works and `game.lst` models) |
| `partial` | cross-platform smoke (`TEST-09`), CI matrix (`GATE-09`), headless behavior/lua-object runtime with live spawn/save for object/sensor/engine/bullet/device categories (`EXT-05`; rendered lua objects, touch volumes, projectiles and dropped device proxies; richer engine/attachment semantics remain), `object.spawn` capability-gated spawn/despawn (`EXT-09`; server grants remain), type-aware save headers and recoverable type migrations (`EXT-10`; network handshake remains), comprehensive example pack and full-game base catalog hash goldens (`EXT-12`; gameplay replay parity remains), behavior-host instruction/wall-clock budgets and an internal security review (`EXT-11`; external audit remains), effect aliases and lua effect lifecycle (`EXT-06`; touch-volume/projectile/device proxies; richer engine/attachment semantics remain), pack passages, template-based new towns with cloned bunches and appended pack worlds with versioned saves (`EXT-07`; ActInt compass generation beyond the 13-world map cap remains), tabutask work names, mid-list concrete offers and pack work ids with bounded Lua notification/condition hooks (`EXT-08`) |
| `planned` | UI renderer (`INT-09`), network transport/server validation (`INT-13`), full game-core headless (`RT-22`), legacy DSL/interpreter removal (`UI-14`, `LEG-07`, `LEG-08`), remaining EXT phases (`EXT-05`..`EXT-12`) |
| `out of scope` | renderer, physics, terrain, input, audio/video playback, resource/IO, object lifecycle, network transport/protocol |

The current API specification is complete for the `implemented` row. It is not
a complete specification of the target migration; this document and
[`migration.md`](migration.md) are the missing target view.

## 10. Runtime integration backlog

The `INT-*` rows in [`checklist.md`](checklist.md#s-lua-runtime-integration)
turn the “Lua exists but is not used” gap into work items. `INT-01`, the scalar decision batch (`INT-02..INT-08`, `INT-10`, `INT-11`,
`INT-14`) and FX/audio drain (`INT-12`) are done. The remaining wiring is the UI
renderer (`INT-09`) and network transport/server validation (`INT-13`).
Android/Emscripten smoke and the full headless core are deferred; server
validation waits for a canonical server source. See
[ADR 0003](../../adr/0003-defer-platform-headless-and-server.md).

| Order | Domain | Lua today | Missing live wiring | Checklist |
| --- | --- | --- | --- | --- |
| 1 | UI screens and layouts | headless actions, TOML layouts | C++ widget renderer, input/focus binding, named actions | `INT-09`, `MIG-01` |
| 2 | Session/RTO | headless session state machine | `road.cpp` asks Lua for menu/load/new-game/escave/death/results decisions | `INT-08`, `MIG-06` |
| 3 | Live world/bunch/quests | shadow rules and state machines | `uvsWorld`/`uvsBunch`/`uvsVanger` call Lua decisions; C++ mutates | `INT-05`, `MIG-03` |
| 4 | Live AI | profile/reaction/guard/destination plans | live AI tick calls Lua; C++ keeps sensors, A*, raycast | `INT-04`, `MIG-02` |
| 5 | Combat/items/devices | formulas, plans, narrow live command slice | live combat/device gates call Lua; C++ executes | `INT-06`, `MIG-04` |
| 6 | Dialogs and text | mirror logic and text catalogs | diagen runtime uses Lua; renderer uses `vangers.content.text` | `INT-07`, `INT-10`, `MIG-05` |
| 7 | Content/mods | validated TOML/Lua packs and mod loader | game startup loads packs/mods and applies them | `INT-11`, `MIG-07` |
| 8 | FX/audio | bounded intent queues | live bridge drains queues; playback remains C++ | `INT-12` |
| 9 | Network | action and shared validator modules | transport drain and server `mlua` binding | `INT-13`, `MIG-08` |
| 10 | Save/reload | `VLS1` registry/RNG/shop/timers | save contract for wired module state | `INT-14` |

`OUT-*` areas are not in this backlog. Renderer, input, physics, audio
playback, resource IO, object lifecycle and network transport remain C++.
