# Global scripting migration checklist

Status: canonical feature-level checklist for the Lua migration. This is the
single place to answer "what is implemented, what is partial, what is planned
and what remains in C++".

Snapshot date: 2026-12-09. The domain summary is in [`scope.md`](scope.md);
phase rules and acceptance criteria are in [`migration.md`](migration.md).
Network plan rows `NET-06`..`NET-09` were added on 2026-12-12 and are not yet
reflected in the snapshot counts.

Latest verification: after the EXT phase-1/2/3 item and music slices, the
headless behavior/lua-object/runtime cores, the world/save/recovery
slices and the source-first ACS pause/save slices, MSVC/Ninja has 110 tests and
the full parallel suite passes; the two timing-sensitive p99 gates can still
flake under load and pass separately.
Snapshot: 196 done / 8 partial / 8 planned / 11 out feature rows, plus 8
`MIG-*` inventory rows.

> **Target mod API cross-reference.** This file remains the canonical
> feature-level status of the as-built Lua migration. The target mod API
> (revision 6) is specified in
> [`../../spec/mod-api/README.md`](../../spec/mod-api/README.md); its
> engineering breakdown is
> [`../../spec/mod-api/12-refactoring-checklist.md`](../../spec/mod-api/12-refactoring-checklist.md).
> The closest as-built rows are `MOD-*`, `NET-06`..`NET-09`, `EXT-*` and
> `MIG-08`; P0–P3 tasks update these rows as they land.

| Target area | As-built rows | Target spec | Engineering tasks |
| --- | --- | --- | --- |
| Manifest, loader, mod API | `MOD-01`..`MOD-06` | [01-manifest.md](../../spec/mod-api/01-manifest.md), [02-loading.md](../../spec/mod-api/02-loading.md) | P0-02..P0-04, P0-16 |
| Mod schema and behavior | `EXT-01`..`EXT-06`, `MOD-02` | [03-mod-schema.md](../../spec/mod-api/03-mod-schema.md), [04-behavior.md](../../spec/mod-api/04-behavior.md) | P0-05..P0-15 |
| Network objects and modes | `NET-06`..`NET-09`, `EXT-10` | [06-objects.md](../../spec/mod-api/06-objects.md), [08-multiplayer.md](../../spec/mod-api/08-multiplayer.md) | P2-01..P2-09, S-01..S-12 |
| Namespaces and removal | `MOD-01`, `MOD-04`, `MIG-08` | [10-migration.md](../../spec/mod-api/10-migration.md), [11-global-api.md](../../spec/mod-api/11-global-api.md) | P1-01..P1-10, P3-01..P3-06 |

## How to read and update this checklist

| Mark | Status | Meaning |
| --- | --- | --- |
| `[x]` | done | public Lua behavior exists, is documented, and has tests; no further work is required for this row |
| `[~]` | partial | a foundation or one slice exists, but the target feature is not complete |
| `[ ]` | planned | named in the target plan, not implemented |
| `[-]` | out | remains C++ by design or is outside this project |

Rules:

- A row is not `done` because data is readable or because a single slice works.
  It needs the documented behavior, validation/errors, persistence where
  relevant, tests and documentation.
- IDs are stable. Append new rows; do not renumber existing IDs.
- Update this file first when a feature changes state, then update
  [`scope.md`](scope.md), [`migration.md`](migration.md) and the phase status in
  [`game-logic-scripting-plan.md`](../../../game-logic-scripting-plan.md).
- `Current C++` is the owner while the feature is not fully migrated. A planned
  row may still have C++ code that remains as the fallback.
- `Target Lua/API` is the intended home, not necessarily an implemented or
  stable API. Target module names are sketches from the plan.
- `Tests` lists current coverage; `planned` means no accepted coverage yet.

## A. Runtime, VM and host

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| RT-01 | Lua 5.4.8 vendored and built with `VANGERS_SCRIPTING` | `[x]` | `lib/lua/`, `CMakeLists.txt` | same | build targets | 1 |
| RT-02 | Sandboxed VM: safe standard libraries, no `io`/`os`/`package`/`debug`, no file/process/clock access | `[x]` | `src/script/script_engine.*` | same | `script_engine` | 1 |
| RT-03 | Memory limit, instruction budget, traceback and stats | `[x]` | `src/script/script_engine.*` | same | `script_engine` | 1/2 |
| RT-04 | Text chunk loading, trusted script root, path traversal rejection | `[x]` | `src/script/script_host.*` | same plus module loader | `script_host` | 1 |
| RT-05 | Deterministic module loader, manifests and dependency order | `[x]` | `ScriptHost` | `vangers.api.require` + text manifests | `script_module` | 2 |
| RT-06 | `pre_tick` / `tick` / `post_tick` / C++-only `frame` scheduler | `[x]` | timers + `entity.tick`/`world.tick` | `pre_tick`/`entity.tick`/`world.tick`/`post_tick`; `frame` stays C++ | `script_phases`, live/headless tests | 2 |
| RT-07 | Event bus with subscriptions, ordering and error isolation | `[x]` | `src/script/script_engine.cpp` | `vangers.events` | `script_engine` | 2 |
| RT-08 | Generic typing event catalog and payload schemas | `[x]` | ad-hoc callbacks/switches | `core/events.lua` + `command.result`/`trade.*` payloads | `script_events` | 5/6 |
| RT-09 | Tick timers with catch-up protection | `[x]` | `src/script/script_engine.cpp` | `vangers.timer` | `script_engine` | 2 |
| RT-10 | Named deterministic RNG streams, seed/state | `[x]` | `src/core/rng.*`, `script_engine.cpp` | `vangers.rng` | `script_engine`, `core_rng` | 2 |
| RT-11 | Registered save state with deterministic `VSS1` | `[x]` | `src/script/script_engine.cpp` | `vangers.save` | `script_engine` | 2 |
| RT-12 | Save schema/version hooks and migrations | `[x]` | none | `vangers.save` schema/`migration` | `script_save_schema` | 2/4 |
| RT-13 | Generation-checked `ObjectHandle` and registry | `[x]` | `src/script/object_handle.*` | `vangers.entity` | `script_handle` | 2 |
| RT-14 | Generic validated command buffer and command results | `[x]` | host-specific buffers | `vangers.commands` | `script_command`, `script_commands`, live tests | 2 |
| RT-15 | General snapshots/query layer for world, entity and player | `[x]` | live/headless snapshots | `vangers.world.get`/`actors`/`find`/`player`/`neighbors` and `vangers.world.get`; filtered kind/world/town/radius/limit queries | `script_live_session`, `script_headless` | 2 |
| RT-16 | Lua profiler, console, trace and metrics API | `[x]` | `ScriptStats` only | `vangers.log`/diagnostics | `script_diagnostics` | 2 |
| RT-17 | Host-controlled hot reload for live scripts | `[x]` | `ScriptHost::ReloadAll`; no live entry | live reload/module reload | `script_live_reload` | 1/2 |
| RT-18 | API version, module versions and deprecation policy | `[x]` | `vangers.api.version`/version | `kApiVersion` + manifest `api=N` + `vangers.deprecated` | `script_engine`, `script_module`, `script_diagnostics` | 2 |
| RT-19 | Per-module isolation and safe disable on error | `[x]` | none | `ScriptEngine::ExecuteFileIsolated` per-module environments and cached module values; owner-tagged subscriptions/timers; `ScriptHost::DisableModule` removes a loaded/failed module's callbacks, timers and exports without touching other modules | `script_module` | 6/6 |
| RT-20 | Threading contract: game thread only, no network/audio threads | `[x]` | engine/host/live bridge | same | code review/tests | 1/2 |
| RT-21 | `--scripting=off/shadow/on` and `--script-domain` flags | `[x]` | build flag + live env only | `core::ScriptingConfig` + live bridge modes/domain gates | `core_scripting_config`, `script_live_session` | 2 |
| RT-22 | Full game-core headless without SDL/audio | `[ ]` | `HeadlessWorld` harness only; deferred until a non-test use case exists ([ADR 0003](../../adr/0003-defer-platform-headless-and-server.md)) | `vangers_headless` | deferred | 1/7 |

## B. Data and content

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| DATA-01 | Load `item.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.items/item()` | `script_game_data` | 1/3 |
| DATA-02 | Load `car.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.mechs/mech()` | `script_game_data` | 1/3 |
| DATA-03 | Load `worlds.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.worlds/world()` | `script_game_data` | 1/3 |
| DATA-04 | Load `escaves.prm` and `spots.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.towns/town()` | `script_game_data` | 1/3 |
| DATA-05 | Load `bunches.prm` | `[x]` | `src/script/game_data.cpp` | town cycles/bios | `script_game_data` | 1/3 |
| DATA-06 | Load `passages.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.passages/passage()` | `script_game_data` | 1/3 |
| DATA-07 | Load `price.prm` | `[x]` | `src/script/game_data.cpp` | `vangers.content.data.prices/price()` | `script_game_data` | 1/3 |
| DATA-08 | Read-only proxies, name keys and copy semantics documented | `[x]` | `src/script/game_data.cpp` | `vangers.content.data` | `script_game_data` | 2 |
| DATA-09 | Key gameplay/persistence by item and mech names, not legacy type | `[x]` | data bridge/docs | rules/commands | shadow tests | 2/3 |
| DATA-10 | TOML/Lua content definitions for items, mechs, worlds, quests, screens | `[x]` | `.prm`/`.inc` fallback | `vangers.content` validates/registers Lua or TOML packs for items, mechs, worlds, towns, quests and screens; `scripts/data/content.lua`, `scripts/data/toml.lua` | `script_lua_rules` (`100_content`), `script_mod_content` | 4/6 |
| DATA-11 | One-time legacy converter and content validator | `[x]` | none | `core::ImportLegacyDefines` + `tools/legacy_script_import` convert literal `#define` data into deterministic Lua tables with duplicate/malformed checks | `core_legacy_import` | 6 |
| DATA-12 | Moddable content loading and validation | `[x]` | none | `mod.toml` mods can call `vangers.content.data.define_item`; name/type/range/duplicate validation and `vangers.content.data.item` lookup | `script_mod_content` | 6/7 |
| DATA-13 | Text/localization content bridge for dialogs and UI | `[x]` | `data/diagen*.text` fallback | `vangers.content.text` catalogs (`new`, `from_toml`, `get`, `format`, `merge`, `phrase`) with language fallback and placeholder validation; `scripts/data/text.lua` | `script_lua_rules` (`100_content`) | 6 |

## C. Items, mechs, weapons and rules

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| ITEM-01 | Item definitions and per-instance params exposed read-only | `[x]` | `GameData`, `uvsItemType` | `vangers.content.data.items`/`item` | `script_game_data` | 2/3 |
| ITEM-02 | Mech definitions and stats exposed read-only | `[x]` | `GameData`, `uvsMechosType` | `vangers.content.data.mechs`/`mech` | `script_game_data` | 2/3 |
| ITEM-03 | Item stowage rule | `[x]` | `scripts/rules/items.lua` + shadow | same | `script_rule_shadow` | 3 |
| ITEM-04 | Mech durability rule | `[x]` | `scripts/rules/mechs.lua` + shadow | same | `script_rule_shadow` | 3 |
| ITEM-05 | Trade price/total/affordability rules | `[x]` | `scripts/rules/trade.lua` + core | `vangers.rules.trade` | `script_rule_shadow` | 3 |
| ITEM-06 | Damage formula in Lua | `[x]` | `VangerUnit` combat code | `scripts/rules/weapons.lua` | `script_combat_shadow` | 3/5 |
| ITEM-07 | Armor mitigation/durability rules | `[x]` | `VangerUnit` armor code | `scripts/rules/armor.lua` | `script_armor_shadow` | 3/5 |
| ITEM-08 | Energy/oxygen/fuel rules | `[x]` | `VangerUnit` state code | `scripts/rules/energy.lua` | `script_energy_shadow` | 3/5 |
| ITEM-09 | Device compatibility and slot rules | `[x]` | `CheckInDevice`/`CheckOutDevice` | `scripts/rules/devices.lua` | `script_devices_shadow` | 3/5 |
| ITEM-10 | Item use/effect rules | `[x]` | `src/units/items.cpp` | `scripts/rules/items.lua` timer/scale/weapon selection, charged/empty gun-device timer transitions in `core::PlanGunDeviceTimer`, presence visuals in `core::DeviceArchimedean`/`DeviceModulationForPassenger`/`DeviceCreatesArtefactTarget`, hypnotise expiry in `core::PlanHypnotiseDevice`, gun-device DeviceOut restore/deform in `core::PlanGunDeviceOut`, function expiry/active-phase cleanup in `core::PlanFunctionExpiry`/`PlanFunctionActiveMotion`/`PlanFunctionActiveMechanics`, beeb-nation colors in `BeebBodyColorFromMechos`, energy drop-device regen and Gluek thresholds in `core::PlanEnergyRegen`/`ShouldUseGluek`, shell status packing and mole sensor/trail plans in `core::PackVangerShellStatus`/`PlanMoleSensor`/`PlanMoleTrail`, and the killer loadout table | `script_items_shadow`, `script_lua_rules` | 5/5 |
| ITEM-11 | Loot, rewards and rating rules | `[x]` | `univang.cpp`/results | `scripts/rules/economy.lua` | `script_reward_shadow` | 3/4 |
| ITEM-12 | Mech pricing formula exposed as a Lua rule | `[x]` | `src/core/mech_trade.*` | `scripts/rules/economy.lua` | `script_economy_shadow` | 3/4 |
| ITEM-13 | Live mech purchase/sale | `[x]` | `uvsShop`/`GMechos` | `vangers.world.command.buy_mech`/`sell_mech` | `script_live_session`, `uvs_live_trade` | 4/5 |
| ITEM-14 | Headless mech purchase/sale | `[x]` | `core::Shop` mech assortment | `vangers.world.buy_mech`/`sell_mech` | `core_shop`, `script_headless` | 4 |
| ITEM-15 | Legacy pickup/drop/use lifecycle commands | `[x]` | `VangerUnit`, `items.cpp` | `vangers.world.command.add_item/remove_item/drop_item/attach_device/detach_device/use_item`; drop creates a world device, attach links to the unit, detach returns it, use consumes supported consumables (Gluek) | `script_live_session`, `script_items_shadow`, `script_devices_shadow` | 4/5 |

## D. Universe and state machines

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| UNI-01 | Read-only worlds/towns/passages data | `[x]` | `GameData` | `vangers.content.data` | `script_game_data` | 2/3 |
| UNI-02 | Headless actor world/town transitions | `[x]` | `HeadlessWorld`, `core::Universe` | `vangers.world.enter_town/travel/order_*` | `script_headless`, `core_universe` | 3 |
| UNI-03 | Headless world/town save/load (`VANGERS_HEADLESS 5`) | `[x]` | `HeadlessWorld` | same | `script_headless` | 3 |
| UNI-04 | Live world/town snapshots | `[x]` | `uvs/live_bridge.cpp` | `vangers.world.get/actors` | `script_live_session` | 4 |
| UNI-05 | Live movement, enter-town and travel | `[x]` | `VangerUnit`/`uvsVanger` | `vangers.world.command.move/enter_town/travel` and universe fallback; `LiveOrderController` keeps route state and advances after ticks | `script_live_session`, `core_universe` | 5 |
| UNI-06 | Lua world/escave/spot/passage state machines | `[x]` | `univang.cpp` structures | `scripts/universe/state.lua` explicit flying/entering/docked/leaving/in_passage/dead transitions with validated events; existing exit/departure/mech-availability rules | `script_lua_rules` (`102_universe_domains`), `script_world_shadow`, `script_vanger_shadow` | 5 |
| UNI-07 | Full Lua bunch state machine and cycle logic | `[x]` | `uvsBunch`, `set_stage` | `scripts/universe/bunch.lua` tick/next-stage/previous-stage/cirt decay/cirt distribution; dolly-index validation via `core::ValidateBunchDollyIndices`; race wait ticks in `core::RaceWaitTicks` | `script_bunch_shadow`, live stage tests | 5/5 |
| UNI-08 | World generation, resources and crypt updates | `[x]` | `univang.cpp` walks core plans | `scripts/universe/generation.lua` + `core::PlanItemWorlds`/`SelectCryptItem`/`ShouldRestockWeapon` wired into initial item placement and `uvsGenerateItemForCrypt`; passenger wait/Boorawchick/clock rules | `core_world_generation`, `script_lua_rules` (`102_universe_domains`), `script_world_shadow`, `script_clock_shadow` | 4/5 |
| UNI-09 | Cult games and tabutasks | `[x]` | `univang.cpp` | `scripts/universe/quests.lua` + `universe/bunch.lua` game-entry eligibility, game-soon town match, next-game stage scan, real-hunter start, race-start goods, harvest start/farmer spawn, race join/start-goods take, harvest/race delivery, cult-goods waiting, pending tabutask item scan and erase/cycle/activation tabutask plans | `script_bunch_shadow`, `script_quest_shadow`, `script_vanger_shadow`, `script_lua_rules` | 5 |
| UNI-10 | World discovery/availability/transition decisions | `[x]` | `uvsWorld`/`road.cpp` | `vangers.world`; route-hop/cirt chase, multi-hop route planning (`PlanWorldRoute`), jump color/shape reassignment, target lock gate, first-visit dominance, bunch-cycle flag, thief speed roll, order-shift gate and real-hunter lock in `scripts/universe/world.lua`/`vanger.lua` | `script_world_shadow`, `script_vanger_shadow` | 6/6 |
| UNI-11 | Live bunch stage command | `[x]` | `uvs/live_commands.cpp` | `vangers.world.command.set_stage` | `script_live_session` | 4 |
| UNI-12 | Live movement/order layer for NPCs and player | `[x]` | `ActionDispatcher`/units/`uvsVanger::orderT` | `src/uvs/live_orders.*` live unit orders and universe fallback; `core::Universe` order queue is the headless reference | `script_live_session`, `core_universe` | 5 |
| UNI-13 | Off-screen NPC universe travel/enter-town orders | `[x]` | `uvsVanger::orderT` | `universe_enter_town`/`universe_travel`, `order_*`; emu step/arrival in `core::AdvanceEmuStep`/`CheckEmuArrival` + `scripts/universe/vanger.lua` | `core_universe`, `script_headless`, `script_live_session`, `script_vanger_shadow` | 4/5 |

## E. Economy, shops and quests

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| ECO-01 | Base prices from `price.prm` | `[x]` | `core::Shop`, `GameData` | `vangers.content.data.price` | `core_shop` | 3 |
| ECO-02 | Finite stock, demand and trade coefficients | `[x]` | `core::Shop`, `core::trade_rules` | `vangers.shop`/data | `core_shop` | 3 |
| ECO-03 | Headless item buy/sell with atomic validation | `[x]` | `HeadlessWorld`, `core::Shop` | `vangers.world.buy/sell` | `script_headless` | 3 |
| ECO-04 | Live item buy/sell on prepared ActInt lists | `[x]` | `uvs/live_commands`, `live_trade` | `vangers.world.command.buy/sell` | `uvs_live_trade` | 4 |
| ECO-05 | Live shop snapshot with final prices/params | `[x]` | `live_bridge` | `vangers.world.shop` | `script_live_session` | 4 |
| ECO-06 | Bunch-stage price effect | `[x]` | `core::Shop`, live stage | `set_stage`/shop data | `core_shop`, live | 3/4 |
| ECO-07 | Shop assortment generation | `[x]` | `add_goods_to_shop`, `generate_item` | `scripts/universe/shop.lua` stock plan/stock/poponka/tabutask/passenger rules, random bottle selection in `core::SelectRandomPoponkaIndex`, automatic weapon/ammo restock and live `assort_item`; `scripts/universe/world_items.lua` count/placement | `script_shop_shadow`, `script_world_item_shadow`, `uvs_live_trade` | 4 |
| ECO-08 | Theft/shop misuse rules | `[x]` | `univang.cpp`/actint | `core/theft_rules` + `scripts/rules/economy.lua`; thief source guard, arrest match, sell-move source, treasure sale outcome, tabutask sale luck and treasure import rubox/stolen-state plans in `core::PlanTreasureImportItem`/`PlanTreasureImportFinalize` | `script_theft_shadow`, `script_quest_shadow` | 4 |
| ECO-09 | Mech shop slot, assortment and price display | `[x]` | `uvsShop`, `uvsActIntSellMechos` | live shop mech list with slot/stock; `restock_mech`; status-mask sale selection in `core::SelectStatusMechForSale` + `rules/economy.lua` | `script_live_session`, `uvs_live_trade`, `script_economy_shadow` | 4 |
| ECO-10 | Live stock exposure and restock | `[x]` | prepared ActInt lists | `vangers.world.shop`/`restock_item` | `script_live_shadow`, `script_live_session`, `uvs_live_trade` | 4 |
| ECO-11 | Quests, rewards and rating | `[x]` | `univang.cpp` | `core/reward_rules` plus kill-static, cirt score/delivery/gather, tabutask work/erase, home arrival/sneak loss, treasure import, race-end penalty and harvest cleanup plans; `scripts/rules/economy.lua`/`universe/bunch.lua`/`universe/quests.lua` | `script_reward_shadow`, `script_economy_shadow`, `script_bunch_shadow`, `script_quest_shadow`, `script_vanger_shadow`, `script_lua_rules` | 5 |
| ECO-12 | Tabutasks and cult game rewards | `[x]` | `univang.cpp` | `core/quest_rules` (kill/shot/race matchers, delivery completion, counters, harvest/race finish, race-end penalty, harvest-end cleanup, VANGER-target status transitions) + `scripts/universe/quests.lua` | `script_quest_shadow` | 4 |
| ECO-13 | Shop/quest UI flow | `[x]` | `actint.cpp`/`ascr_fnc` | `scripts/ui/screens/shop.lua`/`quests.lua` and `scripts/ui/flow.lua` validate buy/sell/stock/credit/quest accept/complete actions; ActInt pricing/import helpers remain covered by shadow tests | `script_shop_shadow`, `script_quest_shadow`, `script_lua_rules` (`99_shop_flow`) | 5/6 |
| ECO-14 | Shop save/load in the full game | `[x]` | headless save/load; live `VLS1` v2 shop snapshot | game save schema | full-game save appends the shop snapshot (town, stage, items, mechs, owned mechs, revision) to `VLS1`; v1 blobs still load with an empty shop until the next tick | `script_live_session` | 7/7 |
| ECO-15 | Economy formulas as Lua rules | `[x]` | `core::trade_rules`, `core::mech_trade` | `scripts/rules/{trade,economy}.lua` | `core_shop`, `script_rule_shadow`, `script_economy_shadow` | 3/4 |
| ECO-16 | Use live RND price words in the shared economy | `[x]` | `uvsShop`/`core::trade_rules` | `vangers.rng`/economy | `core_shop`, `script_rule_shadow` | 3/4 |

## F. AI and NPC behavior

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| AI-01 | Actor snapshots and per-entity tick events | `[x]` | live/headless bridges | `vangers.events`/snapshots | `script_live_session`, headless | 2/4 |
| AI-02 | Perception and nearest/target queries | `[x]` | `sensor.cpp`, units | `vangers.world.neighbors` live same-world radius query + `vangers.world.neighbors` headless + nearest-visible gun target scan in `core::SelectNearestVisibleTarget`/`rules/weapons.lua` | `script_perception`, `script_live_session`, `core_universe`, `script_items_shadow` | 5 |
| AI-03 | Goal, route and mode decisions | `[x]` | `uvsVanger::Quant`, `uvsDolly` | `scripts/ai/*.lua` destination/role rules; new-escave, killer approach/preparation, respawn world/setup, farmer seed and off-screen emu step/arrival/free-movement plans | `script_ai_headless`, `script_vanger_shadow`, `script_ai_destination`, `script_lua_rules` | 5 |
| AI-04 | Reactions to damage, trade, pursuit, escape, attack | `[x]` | `uvsVanger::Event`, `VangerUnit::GetAllert` | `scripts/ai/reaction.lua` chooses ignore/attack/pursue/flee/trade/call_guards from damage, health, ammo and trade inputs; threat/collision rules remain in `rules/weapons.lua` | `script_lua_rules` (`103_ai_lifecycle`), `script_vanger_shadow`, `script_combat_shadow` | 3/5 |
| AI-05 | Vanger state machine | `[x]` | `uvsVanger` | `scripts/universe/vanger.lua` event table + bunch-slave/caravan/ranger/thief escave/spot sleep decisions + tabutask sleep + spot arrival plan via `core::PlanSpotArrival` | `script_vanger_shadow` | 5/5 |
| AI-06 | Dolly state machine | `[x]` | `uvsDolly` | `core::AdvanceDolly`/`DollyCirtStrength`/`DecideDollyQuant`/`DecideDollyTarget` + `scripts/universe/dolly.lua` | `script_dolly_shadow` | 5/5 |
| AI-07 | Fly farmer state machine | `[x]` | `uvsFlyFarmer` | `core::AdvanceFlyFarmer`/`DecideFlyFarmerQuant`/corn rules + `scripts/universe/fly_farmer.lua` | `script_fly_farmer_shadow` | 5/5 |
| AI-08 | Bunch/guard AI behavior | `[x]` | `uvsBunch`, guards | `scripts/ai/guard.lua` idle/alert/engage/return-home posture and alert propagation; `scripts/ai/profile.lua` InitAI table; bunch game exit/wait-end and game-soon town match | `script_lua_rules` (`103_ai_lifecycle`), `script_ai_profile`, `script_bunch_shadow` | 4/5 |
| AI-09 | Navigation request/command API, C++ keeps A*/raycast | `[x]` | movement/terrain | `vangers.input.commands` validates live move/enter_town/travel and universe requests; `vangers.world.command` applies them through the unit/order layer | `script_lua_rules` (`103_ai_lifecycle`), `script_live_session`, `core_universe` | 5 |
| AI-10 | 1000-NPC replay and AI p99 budget | `[x]` | `core::Universe` orders + shared RNG | replay harness | `core_universe_scale` | 5/7 |

## G. Player, combat, devices and sensors

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| PLR-01 | Player identity, credits, armor, unit state and inventory snapshots | `[x]` | `live_bridge` | `vangers.world.get`/`player` | `script_live_session` | 4 |
| PLR-02 | Item add/remove commands | `[x]` | `live_commands` | `vangers.world.command` | live tests | 4 |
| PLR-03 | Headless damage command | `[x]` | `HeadlessWorld` | `vangers.world.damage` | `script_headless` | 3 |
| PLR-04 | Max armor/mech type snapshots | `[x]` | `live_bridge` | `vangers.world` | `script_live_session` | 4 |
| PLR-05 | Device attach/detach and slot validation | `[x]` | `CheckInDevice`/`CheckOutDevice` | `vangers.world.command.attach_device/detach_device` with slot validation; `core::CheckDevice*`/`PlanDeviceDetach` + `rules/devices.lua` cover install/detach gates | `script_live_session`, `script_devices_shadow` | 4/5 |
| PLR-06 | Weapon modes, fire and reload commands | `[x]` | `VangerUnit`/`items.cpp` | `vangers.world.command.fire_weapon/reload_weapon/set_weapon_mode` on the legacy GunSlot; headless rate/ammo/gate rules in `rules/items.lua` | `script_live_session`, `script_items_shadow` | 5/5 |
| PLR-07 | Energy/oxygen/fuel state and commands | `[x]` | `VangerUnit::Energy/OxigenResource` | `vangers.world.command.set_energy/set_oxygen` | `script_live_session`, `script_live_replay`, `uvs_live_resources` | 5 |
| PLR-08 | Sensor/trap activation rules | `[x]` | `sensor.cpp` | `core/sensor_rules` trap/door/cyclic/state, elevator-escave/impulse/sign-play/tiristor rules, randomize-station action, door/tiristor luck outcome, oxygen/armor update gates + `scripts/rules/devices.lua` | `script_sensor_shadow` | 5 |
| PLR-09 | Effect/audio requests from combat | `[x]` | `effect.cpp`, audio | bullet impact effect plans in `core::PlanBulletImpact`, bullet impulse and vanger-touch gates, jump-ball touch/quant/impact and palladium impulse, destroy-phase explosion/environment/crater intents, water destroy splash/deform/explosion and crater, water/land destroy media + `rules/bullets.lua`/`rules/weapons.lua`/`rules/effects.lua`; validated `effects.request`/`collect_destroy_requests`/`audio_request` host-request builder; engine effects remain C++ | `script_bullet_shadow`, `script_effect_shadow`, `script_lua_rules` | 5/5 |
| PLR-10 | Live movement/order commands | `[x]` | `ActionDispatcher` | `vangers.world.command.move/enter_town/travel` plus `vangers.input.commands` validation; live order controller advances routes | `script_live_session`, `core_universe`, `script_lua_rules` (`103_ai_lifecycle`) | 5 |
| PLR-11 | Combat replay and golden scenarios | `[x]` | none | deterministic C++/Lua duel mirror in `script_combat_replay` | `script_combat_replay` | 5 |
| PLR-12 | Player input intents and local action requests | `[x]` | input/units | `scripts/player/input.lua` `vangers.input` validated 16-entry queue for move/turn/fire/use/interact/jump/brake/target | `script_lua_rules` (`80_player`) | 5 |

## H. Dialogs

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| DLG-01 | Dialog logic and phrase selection | `[x]` | `uvs/diagen.cpp` | `scripts/dialogs/diagen.lua` answer level selection, variant code lookup, active-cell scan, grid activation/sweep/empty-session scan, phrase variable expansion, special phrase selection, session-start level/solid/empty flags and molecule-turn phrase generation/end fallback via `core::PlanDialogTurn`/`diagen.plan_turn` | `script_diagen_shadow`, `script_lua_rules` | 5/6 |
| DLG-02 | Mood/condition/effect rules | `[x]` | `diagen.cpp`, quests | `scripts/dialogs/condition.lua` comparisons + success/fiasco luck; ACCESS AND/OR/parenthesis composition via `core::EvaluateDialogAccess`; promotion/degradation/luck/wait/credit/fury command effects via `core::PromoteDialogStatus`/`DegradeDialogStatus`/`ScaleDialogRaceWait`/`ApplyDialogCreditDelta` + `scripts/dialogs/diagen.lua` command-effect evaluator (`diagen.apply_command`) with event/action results | `script_dialog_shadow`, `script_diagen_shadow` | 6/6 |
| DLG-03 | Dialog text/localization data | `[x]` | `data/diagen*.text` fallback | `vangers.content.text` dialog/UI catalogs with language fallback, placeholders and missing-key errors; `scripts/data/text.lua` | `script_lua_rules` (`100_content`) | 6 |
| DLG-04 | Dialog UI and events | `[x]` | `actint`/`iscreen` | `scripts/dialogs/session.lua` validates start/phrase/answer/command/end events and keeps history; rendering stays C++ | `script_lua_rules` (`90_dialog_session`) | 6 |
| DLG-05 | Snapshot tests for seed/state and localization | `[x]` | none | seeded dialog snapshot over answer/variant/phrase/cell rules with FNV-1a text hash | `script_diagen_snapshot` | 6 |

## I. UI, menus and inventory

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| UI-01 | Live shop data snapshot | `[x]` | `live_bridge` | `vangers.world.shop` | `script_live_session` | 4 |
| UI-02 | Screen flow and state machine | `[x]` | `iscreen`/`actint` | `scripts/ui/state.lua` headless screen stack, explicit transition table, push/pop/replace/current, copy isolation | `script_lua_rules` (`60_ui`) | 6 |
| UI-03 | TOML static layout pipeline | `[x]` | `iscreen` renderer/widgets | `scripts/ui/layout.lua` parses/validates TOML; nine `scripts/ui/layouts/*.lua` TOML screens; focus/hit-test/snapshot helpers | `script_lua_rules` (`101_layout`) | 6 |
| UI-04 | Main menu flow | `[x]` | `road.cpp`/iscreen | `scripts/ui/screens/main_menu.lua` new_game/continue/load/settings/quit validation and save-aware continue/load | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-05 | Settings screen | `[x]` | `iscreen`/`iextern` | `scripts/ui/screens/settings.lua` volume/fullscreen/back validation | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-06 | Escave screen | `[x]` | `iscreen`/actint | `scripts/ui/screens/escave.lua` shop/inventory/parameters/leave/buy/sell/repair actions | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-07 | Shop screen | `[x]` | `actint`/iscreen | `scripts/ui/screens/shop.lua` buy/sell/restock/mech trade/close actions | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-08 | Inventory screen | `[x]` | `actint`/iscreen | `scripts/ui/screens/inventory.lua` use/drop/equip/unequip/close actions | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-09 | Parameters screen | `[x]` | `actint`/iscreen | `scripts/ui/screens/parameters.lua` mech selection/close actions; the escave PARAMETERS overlay rows come from `ui/layouts/parameters_panel`/`ui/panels/parameters` with the legacy InfoPanel renderer | `script_lua_rules` (`96_ui_screens`, `103_ui_parameters`), `script_live_decisions` | 6 |
| UI-10 | Dialog screen | `[x]` | `iscreen`/`diagen` | `scripts/ui/screens/dialog.lua` answer/advance/command/close actions | `script_lua_rules` (`96_ui_screens`) | 6 |
| UI-11 | Results screen | `[x]` | `iscreen`/`actint` | `scripts/ui/screens/results.lua` next/restart/menu actions; the live `ui/layouts/results_chrome`/`results_detail` models draw the Place/Prm/NumStr rows, title and OK/Back row with `native_text`/`native_center` while the iscreen keeps running the row/back events | `script_lua_rules` (`96_ui_screens`, `101_layout`, `114_ui_results`) | 6 |
| UI-12 | UI action validation/commands | `[x]` | numeric callbacks | `vangers.ui.apply` validates named actions, payload types and screen transitions; passive focus/select/scroll/confirm/cancel actions are recorded | `script_lua_rules` (`60_ui`) | 6 |
| UI-13 | UI tests and reference screenshots | `[x]` | none | headless per-screen action tests plus deterministic textual reference snapshots (`ui/snapshot.lua`) | `script_lua_rules` (`96_ui_screens`, `97_ui_snapshots`) | 6 |
| UI-14 | Remove old screen DSL and compiler | `[x]` | none | Parser/compiler and `.scr`/`.scb`/`.inc` sources are gone; the native `iScreen` graph is built from the generated `scripts/data/iscreen/{oftr_en,oftr_ru}.lua` TOML at startup and keeps its existing C++ drawing, geometry, palette and timing, while the layout renderer owns the visible pages; the complete ActInt object graph is built from the generated `scripts/data/actint` TOML files. All `.uib` containers are removed. Runtime callbacks are named (`LEG-08`). The escave pause (`ACS_PAUSE_SCREEN2`, `ui/layouts/pause`) and in-game pause (`ACS_PAUSE_SCREEN1`, `ui/layouts/pause_game`) are source-first: the layouts carry the complete ACS object graph, `BuildAcsScreen` constructs the native objects without reading the pause `.uib`, and `LayoutUiRenderer::StartPause`/`QuantPause` route the named actions with initial/action/exit goldens. The save screens (`ACS_SAVE_SCREEN0..2`, `ui/layouts/save`, `save_scr01`, `save_scr02`) are source-first too: `LayoutUiRenderer::StartSave`/`QuantSave` build the title, slot fields and OK/Cancel base objects with their frame sequences, reuse `acsPrepareSlotName`/`PrepareInput`, and `ui_save` covers the initial frame plus saved/cancelled slot edits. The runtime `--scripting=off` path reads the same pause/save TOML through `ui/layout_source.cpp` (toml11) and routes the C++ pause/save actions without Lua; `script_ui_acs_parity` checks the C++ and Lua models match for all five screens in EN/RU. The in-game inventory overlay is layout-driven through `ui/layouts/inventory` + `LayoutUiRenderer::StartInventory`/`QuantInventory`: the layout owns the pickup/inventory buttons, matrix, counter, InfoPanel and IBS surfaces, validates `pickup_weapons`/`pickup_items`/`toggle_inventory` through Lua, and lets the original ActInt press/flush events run. The escave shop ActInt overlay is layout-driven through `ui/layouts/shop_actint` + `StartShopActInt`/`QuantShopActInt`: the layout owns the matrix/menu/panel/AVI surfaces, C++ checks the native shop mode while ActInt keeps drawing and running list/AVI/buy/sell events. The escave dialog is layout-driven through `ui/layouts/dialog_actint` + `StartDialogActInt`/`QuantDialogActInt`: the layout owns the phrase and answer surfaces, C++ checks the native InfoPanel/qMenu readiness while ActInt keeps drawing the phrase/menu rows and running `next_phrase`/`ask_quest`. The in-game world message uses `ui/layouts/world_message` + `StartWorldMessage`/`QuantWorldMessage`: the layout owns the message surface and C++ checks the native prompt visibility, while ActInt keeps the typed text and line timer. The in-game surface HUD is layout-driven through `ui/layouts/hud` + `StartHud`/`QuantHud`: the layout owns the indicator/menu/button/panel/IBS surfaces and the three function menus as `actint_menu` widgets (native menu type, `.bmo`/IBS chrome, visible rows and source rows), C++ validates the live menus and the native info mode while the function-menu draw implementation is renderer-owned (`ui/actint_menu_draw.cpp`) and the native menu objects supply the live rows; the InfoPanel draw implementation is renderer-owned too (`ui/actint_panel_draw.cpp`) with the native panels supplying the rows; the button/counter/indicator draw bodies are renderer-owned in `ui/actint_widget_draw.cpp`. The multiplayer main/detail results pages are layout-driven through `ui/layouts/results_chrome`/`results_detail` + `StartResults`/`QuantResults`: the layout draws the ten Place/Prm/NumStr rows, title and OK/Back row with `native_text` + `native_center`, while the native iscreen keeps running the row/back events. `VANGERS_UI_TEST_RESULTS=1` seeds deterministic rows and the EN/RU A/B goldens cover both pages. The escave chrome and shop chrome carry their l0..l6 buttons as explicit `[[widgets.variants]]` selected by `curLocData->ID`, so no layout uses `legacy_*` bindings any more. The ActInt tutorial prompt strings come from `ui/panels/tutorial_prompts` and the shared catalog when scripting is on, with the source-built prompts kept as the scripting-off fallback; the ActInt containers are removed and the remaining native overlays draw from the source-built object graph. The identification screens draw their title/labels/prompts from `ui/layouts/identification`; the name/password inputs and color trigger use `native_text` for the live native strings while the native iScreen keeps running the text input/connect events. The multiplayer entry page uses `ui/layouts/lan` the same way on the 800-offset "Multiplayer screen": the layout owns the Join/Create/Port/Main Menu hit boxes and named actions, the native iscreen keeps drawing and running the row/press/transition events, and `MainMenuRTO::Quant` preserves the page offset while it is active. The join-server page uses `ui/layouts/server` for its Back/LAN/Internet rows, including the English/localized Back positions. The network flow uses one native row map per page: `server_create`, `server_search`, `server_isearch`, `server_searching`, `server_player`, `server_player2`, `server_failed`, `server_register`, `server_config_failed`, `server_info`, `server_chat`, `server_select_game`, `server_hall_of_fame`, `server_game_params` plus `server_game_params1`..`server_game_params4`, `server_host` and `server_port`. `server_register` and the five game-parameter pages are layout-drawn with their English and localized columns and bind visible strings with `native_text`; triggers use `native_center` so the native element X is kept. The server-info, chat, select-game and Hall of Fame pages are layout-drawn too (Hall of Fame cells use `native_text`/`native_center` and keep the native draw order). The Internet host page is layout-drawn too (`native_text` values, `native_center` on the proxy trigger, `native_terrain` on the proxy server/port rows). The LAN/Internet list pages are layout-drawn too: the five rows bind to `List00`..`List04` with `native_text` + `native_center` so the live `ServerStr0`..`ServerStr4` names update in place. All native pages keep running the list/input/trigger/back/network events, and `MainMenuRTO` walks a `NativeMapPage` table. The native iScreen compatibility graph is therefore `runtime`-owned (`iscreen_runtime`) and source-built; no user-facing screen is legacy. The global menu `Bug*` decorations are a shared `ui/layouts/menu_decorations` panel merged into every menu page: the image widgets keep the original geometry/bitmaps and scale/smooth animation, the decoration hit test runs before the page rows on the Main Screen, and the native copies are no longer drawn. The eight ActInt ML datasets are source-first too: `scripts/data/ml/escaves.lua` is generated from the pinned `aci_ml.scr` + `ml_data*.inc` sources, `vangers::ui::LoadSourceMlDatasets` builds the native `aciML_*` graph with toml11 at startup and installs it, and `ui_hud` reports `ml_source=source` plus `ml_parity=ok`; the dev-only generator keeps the B-Zone unlock repair so regenerated data stays identical. The ActInt item/mech parameter tables are source-first too: `scripts/data/actint/parameters.lua` is generated from `item_prm.inc`/`mech_prm.inc`, `LoadSourceActIntParameters` validates and applies the fixed `pData` slots at startup, and `ui_hud` reports `prm_source=source` plus `prm_parity=ok`. The whole ActInt `fncMenu` graph is source-first too: `scripts/data/actint/menus/{low,high}_{en,ru}.lua` is generated from `main_l.inc`/`main_h.inc`, `actint.inc` and `aci_iscr.inc`; it covers the seven game `menuList` entries (three surface menus and the Protractor, Mechanic Messiah, worlds and Boot Sector item submenus with their up-menu items and events), the two iScreen `i_menuList` menus (shop and quest/location) and the four menus attached to iScreen item prototypes. `LoadSourceActIntMenus` builds the native menus from source before the layout pass, and `ui_hud` reports `menu_source=source` plus `menu_parity=ok`. The eight iScreen escave locations are source-first too: the generated `scripts/data/actint/locations/{low,high}_{en,ru}.lua` static fields (localized names, map/palette/screen/sound paths, exclusion lists, save screen and world ids, location index bytes, object-id maps and gate/matrix shutter definitions) are built from source before ActInt init, while resolved object pointers, loaded shutter pixels and map data stay runtime state; `ui_hud` reports `location_source=source` plus `location_parity=ok`. The camera bitmap menus are source-first too: the generated `scripts/data/actint/bitmaps/{low,high}.lua` static `aciBitmapMenu`/`aciBitmapMenuItem` fields are built from source before ActInt init, while BML size/state data, loaded pixels, camera option states and the submenu owner stay runtime state; `ui_hud` reports `bitmap_source=source` plus `bitmap_parity=ok`. The four HUD indicators (`IND_LOAD`, `IND_SPIRAL`, `IND_DVC`, `IND_NRG`) are source-first too: their static fields are generated into `scripts/data/actint/hud_indicators/{low,high}_{en,ru}.lua`, `LoadSourceActIntIndicators` builds them from source, and `ui_hud` reports `indicator_source=source` plus `indicator_parity=ok`; values and value pointers stay runtime state. The inventory and iScreen credits counters are source-first too: their static fields are generated into `scripts/data/actint/hud_counters/{low,high}_{en,ru}.lua`, `LoadSourceActIntCounters` builds them from source, and `ui_inventory` reports `counter_source=source` plus `counter_parity=ok`; values/value pointers and the IBS object stay runtime state. The four top-level HUD buttons are source-first too: their static fields and BML frame headers are generated into `scripts/data/actint/hud_buttons/{low,high}_{en,ru}.lua`, `LoadSourceActIntButtons` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `button_source=source` plus `button_parity=ok`; frame buffers, scan keys and the pressed/animation counters stay runtime state. The seven ActInt InfoPanels (the main HUD panel, inventory info, time, parameters and the iScreen main, answer and shop time/price panels) are source-first too: their static fields are generated into `scripts/data/actint/info_panels/{low,high}_{en,ru}.lua`, `LoadSourceActIntPanels` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `panel_source=source` plus `panel_parity=ok`; text rows, the BML/IBS objects and the iScreen owner stay runtime state. The game and iScreen `invMatrix` prototypes are source-first too: their static fields and cell grids are generated into `scripts/data/actint/matrices/{low,high}_{en,ru}.lua`, `LoadSourceActIntMatrices` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `matrix_source=source` plus `matrix_parity=ok`; placed items, parameter data and live UVS pointers stay runtime state. The 78 game and 78 iScreen `invItem` prototypes are source-first too: their static fields are generated into `scripts/data/actint/items/{low,high}_{en,ru}.lua`, `LoadSourceActIntItems` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `item_source=source` plus `item_parity=ok`; live item state, placed matrix items, parameter data, menu links, loaded frames and UVS pointers stay runtime state. The world map, map name table and 10 world nodes are source-first too: their static fields are generated into `scripts/data/actint/world/{low,high}_{en,ru}.lua`, `LoadSourceActIntWorld` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `world_source=source` plus `world_parity=ok`; runtime world ids, UVS ids, loaded shapes and the redraw buffer stay runtime state. The BML/IBS surfaces and the two ActInt color schemes are source-first too: their static fields are generated into `scripts/data/actint/surfaces/{low,high}_{en,ru}.lua`, `LoadSourceActIntSurfaces` builds them from source before ActInt init, and `ui_hud`/`ui_inventory` report `surface_source=source` plus `surface_parity=ok`; loaded frames, XBM images, resolved background pointers and runtime geometry stay runtime state. Removal plan: `docs/scripting/spec/ui-uib-removal-plan.md`; `scripts/ui/content.toml` is the empty guard against reintroducing compiled UI content, and CI artifacts verify the generated iScreen TOML is present and no `.uib` remains. `scripts/ui/ownership.toml`, `ui_screen_ownership`, `ui_legacy_budget` and `ui_no_duplicate_definitions` enforce the single-owner model and prevent a parallel content tree. The iScreen `redraw` bodies live in `src/ui/iscreen_draw.cpp`; the row-map pages still call them from the native screen. | `ui_harness` (menu/start-game), `ui_escave_pause`, `ui_game_pause`, `ui_save`, `script_ui_acs_parity`, `ui_inventory`, `ui_shop`, `ui_dialog`, `ui_hud`, `ui_hud_desktop`, `iscreen_cancel_timing`, `ui_content_manifest`, `ui_screen_ownership`, `ui_legacy_budget`, `ui_no_duplicate_definitions`, `migration_gates` | 7/7 |
| UI-15 | Bilingual layout text (English/Russian) | `[x]` | `scripts/ui/text.lua` keeps `en`/`ru` catalogs; `renderer.set_language` selects them from `lang()` and invalidates cached models; `LayoutUiRenderer` converts labels to CP866 before measuring/drawing | `text_en`/`text_ru` catalogs selected by `lang()`, UTF-8→CP866 conversion, language-aware labels and centering, EN/RU reference screenshots | `script_ui_renderer` (en/ru), `ui_harness` (EN/RU main-menu/options goldens) | 6 |
| UI-16 | World AI message text | `[x]` | `game.lst` `NumMessage`/`aiMessageData`/`aciPromptData` | `scripts/data/world_messages.lua` mirrors the 52 legacy messages; `scripts/ui/panels/world_messages.lua` selects EN/RU and returns type/time/color/text per line; C++ keeps selection and prompt rendering with the `game.lst` fallback | `script_lua_rules` (`113_ui_world_messages`), `script_live_decisions` | 6 |

## J. Session flow and RTO

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| SES-01 | Live scripting tick hook | `[x]` | `road.cpp`/`live_bridge` | `world.tick`/live events | live smoke | 4 |
| SES-02 | Session decision API for screens/load/transitions | `[x]` | `road.cpp` RTOs | `scripts/session/state.lua` `plan/apply/new/run` with explicit states, actions and validation | `script_lua_rules` (`70_session`) | 6/7 |
| SES-03 | New game -> escave -> exit -> death -> menu refresh | `[x]` | C++ RTO flow | session sequence `boot_done -> new_game -> start -> enter_escave -> leave_escave -> die -> return_to_menu` covered end to end | `script_lua_rules` (`70_session`) | 6/7 |
| SES-04 | Load/continue/main-menu decisions in Lua | `[x]` | `road.cpp` | `continue_game` requires `has_save`, `open_load -> load` requires a save, `cancel` returns to the menu | `script_lua_rules` (`70_session`) | 6/7 |
| SES-05 | Full-game save/load integration | `[x]` | legacy world/shop save + `uvsLiveScriptingSave/Load` in `ascr_fnc` | `VLS1` v2 blob (script values, RNG, runtime, metadata, shop) through `EncodeLiveSaveBlob`/`DecodeLiveSaveBlob`; headless bundles remain separate | `script_live_save`, `script_live_session`, `script_headless_save` | 4/7 |
| SES-06 | Old save compatibility across migration | `[x]` | legacy save containers in `vangers/bin/savegame` | script bundle versions v1-4, live `VLS1` v1/v2, unknown magic and future versions rejected | `legacy_data_compat`, `script_headless`, `script_headless_save`, `script_live_session` | 6/7 |

## K. Effects and audio

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| FX-01 | Effect request intent API | `[x]` | `effect.cpp`, renderer | `vangers.fx.request/pending/clear` and `ScriptEngine::EffectRequests()` | `script_fx`, `script_effect_shadow`, `script_lua_rules` | 5/6 |
| FX-02 | Effect validation/rate limits | `[x]` | none | `vangers.fx` kind/name/placement/coordinate/power/id validation and a 64-request queue cap | `script_fx` | 5/6 |
| AUD-01 | Audio/music/speech request intents | `[x]` | audio subsystem | `vangers.audio.request/pending/clear`, `vangers.audio.play_music`, data-only music catalog and `ScriptEngine::AudioRequests()`; the live sink starts Ogg tracks, other audio playback stays C++ | `script_fx`, `script_live_decisions` | 5/6 |
| AUD-02 | Audio validation/rate limits | `[x]` | none | `vangers.audio` name/distance validation with default distance and a 32-request queue cap | `script_fx` | 5/6 |
| FX-03 | Scripts cannot draw/play directly | `[x]` | sandbox has no renderer/audio API | intent-only policy | docs/review | 1/6 |

## L. Network

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| NET-01 | Reject live mutations when `NetworkON` is set | `[x]` | `uvs/live_commands.cpp` | command policy | live tests | 4 |
| NET-02 | High-level network actions (not sockets) | `[x]` | `network.cpp` | `scripts/net/actions.lua` `vangers.net` validated chat/respawn/sync/team queue; transport stays C++ | `script_lua_rules` (`80_net`) | optional |
| NET-03 | Server-side rule validation with shared Lua | `[x]` | Rust server/C++ | `scripts/net/validate.lua` reuses `core/commands`/`core/events` for command/event/batch validation; server can load the same module via `mlua` | `script_lua_rules` (`98_net_validate`) | optional |
| NET-04 | Desync/network regression tests | `[x]` | existing network tests | duplicate-session live state-hash replay, first-divergent-tick detection and save/load reconvergence for a reconnecting peer | `script_live_replay`, `script_net_desync` | 7 |
| NET-05 | Preserve protocol 6 and Rust server compatibility | `[-]` | `network.cpp` | no change | network tests | out |
| NET-06 | Capability negotiation and mod manifest | `[x]` | fixed protocol-6 handshake; no feature list | `VANGERS-MODS/2`, `VANGERS-OBJECTS/4`, `VANGERS-GAMECONFIG/4` probe over `SERVER_TIME_QUERY`; pre-attach `MOD_MANIFEST`/`MOD_MANIFEST_ACK` with `package_hash`, `flags`, sorted `requires`/`dependencies` and aggregate `manifest_hash`; per-game frozen manifest/registry; attach/restore reject missing capabilities and mismatch with named mod/object/field; server no longer recognizes old capability strings | `network_mod_manifest`, `script_module`, `script_live_session`, Rust `mod_manifest`/`server_time_query`/`attach_to_game`/`restore_connection` | 7 |
| NET-07 | Extensible game configuration | `[x]` | fixed `ServerData`/`Config` union | structured `VANGERS-GAMECONFIG/4` (`multiplayer_mode_name`, `multiplayer_mode_version`, `slots`, `access`, `default_access`, `settings_schema`, `settings_values`, `mod_schema_hash`, `behavior_hash`) replaces the typed `fields` and the reserved `mode_schema_hash`/`authority.*` fields; schema 2 modes compile slots/access/settings from `mod_schema`, and `mode:set_setting_default` supplies initial setting values through `CompileModSchema`; base game modes encode `ServerData` values as settings (RNG seed stays in `ServerData`); join rebuilds the config from the server values with local aggregate mod hashes and rejects missing modes or schema/behavior/setting mismatches (`rules_hash` is derived locally and not on the wire); the server configuration screen lists content and schema 2 mod modes, and `VANGERS_GAME_MODE` remains a headless fallback | `network_game_settings`, `script_game_mode`, Rust `game_config`/`set_game_data`/`entity_create` tests | 8 |
| NET-08 | Generic mod entities | `[x]` | `Game.vanjects` and opaque `Vanject` | `VANGERS-OBJECTS/4`: type registry carries `visible_to`, `team`, `properties` (`min`/`max`/`max_text` nullable by type) and validated `content_hash`; create/update/record/snapshot use `properties` plus top-level `visible_to`/`team`; `OBJECT_REJECTED` (`0xE7`) carries operation/client_seq/object_id/code/message; schema 2 types join content types; `ctx.net.objects` checks active `VANGERS-GAMECONFIG/4` slots/access/default_access; server implements sealed symbol ids, server-assigned `entity_id` + generation, idempotent `(owner, client_seq)` create, snapshot replay and access/visibility/limits; `ObjectCreation` stays pending until `ENTITY_CREATED` (u32 client_seq + record) binds the server id, and `OBJECT_REJECTED` is drained through `LiveScriptSession::QueueNetworkRejection` to `on_rejected`; server capability cutover and golden wire/hash interop are complete | `network_object`, `network_object_store`, `network_game_mode_runtime`, `script_lua_runtime`, `script_live_session`, `script_game_mode`, Rust `mod_entity`/`snake_acceptance` | 8 |
| NET-09 | Two-client modded mode `example:snake` | `[x]` | none | `scripts/mods/example` declares the fourth Passembloss-like mode with declarative `kind = "checkpoint_race"` rules (roles, progress field, pass radius, chain-complete win), 9 numbered checkpoints laid out as `1 2 3 / 6 5 4 / 7 8 9`; they are passed in numeric order (`1→…→9`), labels and `checkpoint_scale_percent` come from the mode, `spawn_radius`/`spawn_ring_slots` place both players on the ring, and world entry shows `This is snake game. Grab checkpoints as zig-zag`; the mode appears automatically in the Select Game menu (paged, no fixed mode count), the host creates checkpoints, joins get ring spawns, and a two-client server relay test advances the joiner progress entity; verified in a live two-game GUI run | `script_game_mode`, Rust `snake_acceptance` | 9 |

Target artifacts and wire semantics: `VANGERS-MODS/2`,
`VANGERS-OBJECTS/4`, `VANGERS-GAMECONFIG/4` in
[08-multiplayer.md](../../spec/mod-api/08-multiplayer.md); engineering
tasks P2-01..P2-09 and server tasks S-01..S-12 in
[12-refactoring-checklist.md](../../spec/mod-api/12-refactoring-checklist.md).

## M. Persistence, replay and determinism

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| SAVE-01 | `vangers.save` values and `VSS1` format | `[x]` | `src/script/script_engine.cpp` | `vangers.save` | `script_engine` | 2 |
| SAVE-02 | Headless world save `VANGERS_HEADLESS 5` | `[x]` | `HeadlessWorld` | same | `script_headless` | 3 |
| SAVE-03 | Schema/version hooks and migration callbacks | `[x]` | none | `vangers.save` schema | `script_save_schema` | 2/4 |
| SAVE-04 | Automatic RNG stream state in save/replay | `[x]` | `VRS1` engine container; `VHLS1` headless bundle; live `VLS1` | headless/live save integration | `script_engine`, `script_headless_save`, `script_live_session` | 2/4 |
| SAVE-05 | Timer/subscription persistence | `[x]` | named timers/subscriptions | `VTS1` runtime state | `script_runtime_state`, `script_live_session`, `script_headless_save` | 2 |
| SAVE-06 | Live script state persistence | `[x]` | `VLS1` save-table blob in `ascr_fnc.cpp` | `vangers.save` round-trip | `script_live_session` | 4/7 |
| SAVE-07 | Replay metadata: API version, script hash, seed | `[x]` | script source hash | `VRM1` metadata | `script_replay_metadata`, bundle tests | 2/7 |
| RPL-01 | Byte-identical headless replay | `[x]` | headless script state/world save | same | `script_headless`, `script_replay` | 3 |
| RPL-02 | C++/Lua differential replay per domain | `[x]` | shared RNG core, live shadow/replay rules | per-domain shadow differentials plus duplicate-session live state-hash replay and desync reconvergence | `core_rng`, `script_live_shadow`, `script_live_replay`, `script_net_desync` | 3-5 |
| RPL-03 | Live replay and state hash | `[x]` | `LiveScriptSession::StateHash` | `vangers.world.state_hash` | `script_live_replay` | 5/7 |
| RPL-04 | Map Lua RNG streams to existing C++ `RND()` call order | `[x]` | `core::LegacyRandom` + Lua legacy streams | shop restock/start mech/passenger/farmer/crypt plus random-world and respawn adapters with caller-side short-circuits; migrated domains use `rules/legacy.lua` | `core_rng`, `script_engine`, `script_legacy_rules`, `script_replay` | 3-5 |

## N. Mods and content pipeline

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| MOD-01 | `vangers.api.version` and version string | `[x]` | `script_engine.cpp` | `vangers.api`/version | `script_engine` | 2 |
| MOD-02 | Mod manifest (`mod.toml`) and loader | `[x]` | none | `mods/<name>/mod.toml` discovery with name/entry/api/depends/enabled, deterministic dependency order, duplicate/API/traversal errors and per-module load isolation | `script_module` | 6/7 |
| MOD-03 | Per-mod isolated environment and safe disable | `[x]` | none | `ScriptEngine::ExecuteFileIsolated`, owner-tagged callbacks/timers, `ScriptHost::DisableModule` and `LoadMods` per-mod environments | `script_module` | 2/6 |
| MOD-04 | Mod API compatibility/deprecation checks | `[x]` | none | `mod.toml api=N` and text-manifest `api=N` reject newer hosts; `vangers.api.version`/`kApiVersion` and `vangers.deprecated` record/announce replacements once | `script_module`, `script_diagnostics` | 2/7 |
| MOD-05 | Mod adds item, quest or screen without rebuild | `[x]` | none | `mods_data/example` adds a validated item through `vangers.content.data.define_item` and is visible by name/type without a rebuild; mod manifest + isolated module | `script_mod_content` | 6/7 |
| MOD-06 | Mod signing/trust policy | `[x]` | none | schema 2 `mod.toml` has no `trusted` field; server/user policy flags live outside the manifest (`ScriptModInfo.trusted` / wire flags) and cryptographic signing remains a separate hardening step | `script_module` | 7 |

> Runtime entity types have their own `EXT-*` section in this checklist and
> [`extensibility.md`](extensibility.md). Phase 1 provides the sealed registry
> and read-only `vangers.content.types`; the object/effect/sensor/engine/bullet/device
> drivers and behavior hooks are implemented, while network replication remains
> deferred.

Target mod format: schema 2, `mod:init(mod_schema)` / `mod:start(ctx)`,
`add_object_type` / `add_multiplayer_mode`; see
[01-manifest.md](../../spec/mod-api/01-manifest.md) and
[03-mod-schema.md](../../spec/mod-api/03-mod-schema.md). Engineering tasks:
P0-02..P0-16, P1-07.

## O. Legacy DSL migration

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| LEG-01 | Freeze new features in `iscreen`/`actint` DSLs | `[x]` | policy/docs | none | review | 1 |
| LEG-02 | Legacy converter `legacy_script_import` | `[x]` | none | `tools/legacy_script_import` plus `core::ImportLegacyDefines`; literal data defines convert to Lua tables with validation | `core_legacy_import` | 6 |
| LEG-03 | `iscreen` screens as Lua + TOML | `[x]` | `iscript`/`script` runtime until UI-14 | headless `scripts/ui/screens/*.lua` plus validated TOML layouts (`scripts/ui/layout.lua`, `layout.load`) | `script_lua_rules` (`96_ui_screens`, `101_layout`), `script_lua_rules` (`99_shop_flow`) | 6 |
| LEG-04 | `actint` DSL data/logic conversion | `[x]` | `ascript`/`ascr_fnc` runtime until UI-14 | `legacy_script_import` converts literal defines; `scripts/legacy/actint.lua` exposes named define/action tables; rules live in `scripts/rules/*` | `core_legacy_import`, `script_lua_rules` (`103_ai_lifecycle`) | 6 |
| LEG-05 | `actint` runtime event flow in Lua | `[x]` | `actint.cpp` runtime until UI-14 | `scripts/legacy/actint.lua` named `dispatch`/`screen_actions` (numeric codes rejected) plus `scripts/ui/state.lua`/`flow.lua` event flow | `script_lua_rules` (`103_ai_lifecycle`) | 6 |
| LEG-06 | `diagen` logic in Lua | `[x]` | `diagen.cpp` fallback | `scripts/dialogs/condition.lua`, `diagen.lua`, `session.lua`; `core::PlanDialogTurn`/`EvaluateDialogAccess` shadow helpers | `script_diagen_shadow`, `script_diagen_snapshot`, `script_lua_rules` (`90_dialog_session`) | 6 |
| LEG-07 | Remove `iscript`, `ascript`, `script_compiler`, `.scb` | `[x]` | none | Deleted `iscript.*`, `ascript.cpp`, `sscript.cpp`, `script_compiler.*`, `vangers_iscreen_compiler`, the compiler target and every `.scr`/`.scb`/`.inc` UI source. `LoadSourceIScreen`/`LoadSourceActInt*`/`LoadSourceAcsScreens` build the native widgets from the generated `scripts/data` TOML; the old loaders are dev-tool-only; `migration_gates` rejects new legacy scripts | `iscreen_cancel_timing`, `ui_harness`, `migration_gates` | 6/7 |
| LEG-08 | Remove numeric `fncCode`/`eventCode` callbacks | `[x]` | none; typed action registry | `src/actint/action.h` defines `ActIntAction` and stable names; `aButton`/`invItem`/`actEvent` store the typed action; `EventQuant` dispatches `kActIntActionBindings` through the same handlers. Generated TOML fields decode once at load and the legacy item API validates its int at the boundary. `fncMenuItem::fnc_code` remains an item/function identity, not a callback | `actint_action`, `iscreen_cancel_timing`, `script_ui_renderer`, `ui_harness`, `migration_gates` | 6 |
| LEG-09 | Keep legacy flag only for old saves/screens during transition | `[x]` | none | `ScriptingConfig::legacy_screens` defaults on and is controlled by `--legacy-screens=on|off` / `VANGERS_LEGACY_SCREENS` | `core_scripting_config` | 6/7 |

## P. Testing, CI and performance

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| TEST-01 | C++ unit tests for engine, host, handles, commands, save | `[x]` | `tests/script_engine_test` etc. | same | CTest | 1/2 |
| TEST-02 | Data loader and shadow-rule tests | `[x]` | `tests/script_game_data_test`, `script_rule_shadow_test`, `script_live_shadow_test` | same | CTest | 2/3 |
| TEST-03 | Headless integration, save/load and replay | `[x]` | `tests/script_headless_test`, `script_replay_test` | same | CTest | 3 |
| TEST-04 | Live session, inventory, trade, movement and replay tests | `[x]` | `tests/script_live_session_test`, `script_live_replay_test`, `uvs_live_*` | same | CTest | 4 |
| TEST-05 | Unit tests for every Lua rule/domain | `[x]` | shadow parity tests only | authored Lua suite under `scripts/tests` with a deterministic harness and per-domain files (core, rules, universe, dialogs, AI) | `script_lua_rules` | 3-6 |
| TEST-06 | C++/Lua differential tests for every domain | `[x]` | shared RNG/replay, live shadow and live replay tests | shadow differentials for armor/bullets/clock/combat/devices/dialogs/economy/effects/energy/items/legacy/quests/rewards/sensors/shop/theft/vanger/world/world-items/bunch/dolly/fly-farmer/AI profile and AI destination + live replay | `core_rng`, `script_replay`, `script_live_shadow`, `script_live_replay`, `script_ai_destination` | 3-5 |
| TEST-07 | UI scenario/reference screenshot tests | `[x]` | none | headless scenario tests with textual reference snapshots for screen stack, actions and payloads | `script_lua_rules` (`97_ui_snapshots`) | 6 |
| TEST-08 | p50/p99/memory/GC benchmark suite | `[x]` | 1000-NPC tick p50/p99 harness | memory/GC benchmarks | `core_universe_scale`, `script_gc_benchmark` | 7 |
| TEST-09 | Cross-platform smoke: Windows/Linux/macOS/Android/Emscripten | `[~]` | Windows MSYS2/MSVC, Linux, macOS green; Android/Emscripten deferred by [ADR 0003](../../adr/0003-defer-platform-headless-and-server.md) | CI matrix | partial/deferred | 1/7 |
| TEST-10 | Fuzz tests for handles/commands/data | `[x]` | none | deterministic handle/command/save fuzz harness | `script_fuzz` | 7 |
| TEST-11 | CI runs Lua/headless/replay suites | `[x]` | Windows CTest in MSYS2/MSVC workflows | full CTest on `master`, `alpha` and `refactoring` | workflow `ctest --output-on-failure` | 1/7 |
| TEST-12 | Modding guide and API docs | `[x]` | current docs | `docs/scripting/spec/modding.md` plus API docs | docs present | 7 |
| TEST-13 | Live UI harness and golden screenshots | `[~]` | `--ui-test=<scenario>` drives `LayoutUiRenderer` by named actions, saves deterministic 800x600 BMPs and textual state dumps; `ctest ui_harness` runs EN and RU with deterministic save and settings fixtures, compares main-menu/options/graphics/sound/controls/credits/intro/load-menu goldens, checks the measured lower-half text hover, left-press and `smooth_obj` dissolve/hide dumps including the ten-frame fully hidden hold, clicks the legacy Bug00 global object and checks its scale animation/restore, runs a desktop-resolution `mouseprobe` through the real `XGR_MouseFnc` conversion, then hover/click/rclick/key paths in 800x600 iscreen coordinates, including key capture, rebinding, clearing and reset, drives the credits logo animation/navigation plus every credits page text block and back path, and pages the intro reader with Right/Prev and the Prehistory-to-Genesis transition; `ui_escave_pause` loads a real escave fixture save, opens the ActInt pause screen through `VANGERS_UI_TEST_PAUSE`, and compares the exact ACS object/scroller/input-field dump plus the 800x600 BMP golden for the initial frame and after toggling sound, moving the sound scroller and pressing S; it also clicks Resume and Abort and checks the exit markers. `ui_game_pause` leaves the escave to the surface, waits sixty frames for the palette, then repeats the same dump/BMP/raw and action/exit coverage for `ACS_PAUSE_SCREEN1`; the in-game pause now enters the layout renderer after the first native ACS frame in normal play too, with `acsQuant()` kept as the fallback. `ui_inventory` leaves the escave, enters `AS_INV_MODE` through the original fullscreen Enter events, compares the initial/action BMP+raw+dump (pickup flags, button frames, every matrix cell/item, counters, indicators and InfoPanel rows) after clearing the animated world/HUD backdrop and pinning the gauge/clock indicators, then clicks the inventory-mode button and checks the return to `AS_INFO_MODE`. `ui_shop` enters the 800-offset shop page through the original `Button04` event, compares the initial/action BMP+raw+dump (owned matrix, category/list menus, Price/Info panels and Avi00) while the `shop_actint` layout is active, switches the items category through `Button08`, then leaves through `Button09` and checks the return to `ScreenOffs` 0. `ui_dialog` switches the dialog dispatcher to the real Lampasso `Kernowar Waiting?` molecule (the Podish fixture introduction is complete), waits for the native answer `qMenu`, compares the initial BMP+raw+dump (answer panel rows, qMenu groups/rows/selection), selects the second answer and compares the still-open action dump, asks the answer, advances the phrase, closes the escave and then re-asserts `AI_MESSAGE_INCOMING_MESSAGE` until the typed prompt stabilizes and compares the in-game world message BMP+raw+dump. `ui_hud` leaves the escave, waits for the surface palette, pins the time/gauge/camera state, hides nearby prompts and moving map markers, compares the initial BMP+raw+dump (indicators, native info menus, the layout-owned function-menu rows, surface buttons, time panel and IBS) with the `hud` layout active, then exits; `ui_hud_desktop` repeats the run at `1280x720` and requires the layout to stay active while the native menus anchor to the widened surface. All Windows harnesses launch with `VANGERS_TEST_HEADLESS=1`, `SDL_AUDIODRIVER=dummy` and a hidden process window, so the automated UI runs do not map a game window, steal focus or produce sound. The page harness calls `prepare()` like a normal `show_screen()` and `StartEscave` recaptures the native object backgrounds after `ivMap->accept`, so the page goldens use the real selected/engraved rows instead of the hidden scales and stale background of a non-current screen; `VANGERS_UI_TEST_NATIVE_PAGE=1` forces the native drawing path for an A/B pixel check. `ui_lan_page`, `ui_identification_page` and `ui_server_pages` select native pages via `VANGERS_UI_TEST_PAGE` and compare their `NativeMapPage` dumps/BMPs; `ui_page_ab` covers layout/native and EN/RU page goldens, `VANGERS_UI_TEST_SERVERS=1` seeds the Internet list and `VANGERS_UI_TEST_RESULTS=1` seeds both results pages. The live network data flow still needs a real network fixture | `--ui-test` mode with deterministic startup, named UI actions, frame stepping, built-in screenshot/state dump and EN/RU golden comparisons | `ui_harness` (EN/RU main menu/options/graphics/sound/controls/credits/intro, load menu model), `ui_escave_pause` (pause initial/action ACS dump and BMP, resume/abort exits), `ui_game_pause` (in-game pause initial/action dump, BMP/raw and exits), `ui_inventory` (inventory initial/action dump, BMP/raw and close path), `ui_shop` (shop initial/action dump, BMP/raw and leave path), `ui_dialog` (dialog initial/action/advance dump, BMP/raw, world message dump and close path), `ui_hud` (surface HUD dump, BMP/raw), `ui_lan_page` (LAN page dump/BMP), `ui_identification_page` (identification page dump/BMP), `ui_server_pages` (all static server-flow page dumps/BMPs) | 6/7 |

## Q. Out of scope

These rows are intentionally not migration targets. They are listed so the
checklist is exhaustive about the boundary.

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| OUT-01 | Renderer, UI widgets, fonts, video, animation, camera | `[-]` | renderer/UI | none | n/a | out |
| OUT-02 | Input, focus, scrolling and platform/window integration | `[-]` | input/platform | none | n/a | out |
| OUT-03 | Physics, collision, terrain, pathfinding primitives and projectile flight | `[-]` | physics/terrain | none; Lua requests decisions | n/a | out |
| OUT-04 | Audio/video playback and speech execution | `[-]` | audio/video | intent only (`vangers.audio`) | n/a | out |
| OUT-05 | Resource loading, file IO and save-file container | `[-]` | resource/IO/save | schema only | n/a | out |
| OUT-06 | Object pools, lifecycle, serialization and network transport | `[-]` | core/network | none | n/a | out |
| OUT-07 | Protocol 6 and Rust server wire compatibility | `[-]` | `network.cpp`/Rust server | no protocol change | network tests | out |
| OUT-08 | Direct C++ pointers, containers or memory access from Lua | `[-]` | all bindings | none | review | out |
| OUT-09 | New features or extensions in legacy `iscreen`/`actint` DSLs | `[-]` | legacy DSL | none; frozen | review | out |
| OUT-10 | Porting the game to another engine or browser runtime | `[-]` | platform | none | n/a | out |

## R. Acceptance and release gates

These are not features; they are the gates that make the checklist meaningful.
They are repeated from [`migration.md`](migration.md#11-acceptance-criteria).

| ID | Gate | Status | Evidence | Phase |
| --- | --- | --- | --- | --- |
| GATE-01 | At least 80% of decision code in Lua by domain registry | `[x]` | registry/metrics | `scripts/core/domains.lua` weighted registry; 24 built-in rule/universe/dialog/AI domains report 100% | `script_lua_rules` (`95_domains`) | 7 |
| GATE-02 | No new gameplay C++ after Phase 3 except bindings/system | `[x]` | review/metrics | `tests/migration_gates.cmake` fails on changes under gameplay source directories after the frozen baseline; reviewed rule-binding seam `src/uvs/univang.cpp` is allowlisted | `migration_gates` | 3/7 |
| GATE-03 | No new/modified `.scr`/`.inc` gameplay files | `[x]` | review | `tests/migration_gates.cmake` fails on `.scr`/`.inc` changes after the frozen baseline | `migration_gates` | 6/7 |
| GATE-04 | 20/60 Hz with p99 logical tick <= 3 ms | `[x]` | `core_universe_scale` 1000-NPC logical tick p99 assert | 7 |
| GATE-05 | Frame-driven UI hooks <= 1 ms at 60 FPS | `[x]` | `script_perf_gate` 120 UI actions per frame p99 assert | 6/7 |
| GATE-06 | Deterministic replay with documented cross-platform differences | `[x]` | replay suite | 7 |
| GATE-07 | Old saves load; new saves round-trip | `[x]` | legacy save container + headless v1-4 + live v1/v2 | 6/7 |
| GATE-08 | Protocol 6/Rust server compatibility | `[x]` | `src/network_protocol.h` pins protocol 6/port 2197; client/server use the shared constant and network tests cover control/cancel/socket behavior | `network_protocol`, `network_control_flags`, `network_cancel`, `xsocket_loopback` | 7 |
| GATE-09 | Green Windows/Linux/macOS CI and Emscripten/Android smoke | `[~]` | Windows/Linux/macOS CI green at `e9027095`; Emscripten/Android deferred by [ADR 0003](../../adr/0003-defer-platform-headless-and-server.md) | 7 |
| GATE-10 | Mod can add item/quest/screen without rebuild | `[x]` | mod example | 7 |

## S. Lua runtime integration

These rows are post-headless work. A row is done only when the normal live game
tick actually calls the Lua module and consumes its decision. Shadow tests,
headless scenarios and unit tests alone do not close an `INT-*` row.

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| INT-01 | Live bootstrap loads enabled gameplay modules | `[x]` | `LiveScriptSession` loads `live/init.lua` and the `live/modules.toml` plan through `vangers.api.require` | TOML plan with ordered modules, optional domains, `enabled`, API check; `--script-domain` gates modules; structural errors fail startup, per-module errors are cached and isolated | `script_live_bootstrap` (domain gate, broken/disabled module, missing/malformed plan, production plan smoke) | 5 |
| INT-02 | Live movement and order decisions | `[x]` | `core::PlanEmuQuant`, `PlanEscaveExit`, `PlanSpotExit` and `CanShiftVangerOrders` route to Lua; the live command sink and physics stay C++ | Lua decides movement/order rules; C++ keeps positions, pathfinding and order execution | `script_live_decisions` (Lua override + C++ fallback) | 5 |
| INT-03 | Live shop/trade decisions | `[x]` | `core::AdjustMechTradePrice` and `ClampMechTradePrice` route to Lua; prepared shop lists and transactions stay C++ | Lua decides mech trade price/clamp rules; C++ owns the shop UI, stock lists and atomic moves | `script_live_decisions` | 5 |
| INT-04 | Live AI decisions | `[x]` | `uvsVanger::Event` calls Lua `decide_vanger_event` through `core::DecideVangerEvent`; sensors/movement stay C++ | Lua decides vanger event action/status/timer; C++ owns perception, A*, raycast and movement | `script_live_decisions` | 5 |
| INT-05 | Live world/bunch/quest decisions | `[x]` | `uvsBunch::Quant`, cult-goods and tabutask paths call Lua through `TickBunchCycle`, `CanReceiveCultGoods` and `AdvanceTabuTask` | Lua decides bunch/quest transitions; C++ applies mutations and owns structures/save | `script_live_decisions` | 5 |
| INT-06 | Live combat/item/device decisions | `[x]` | `VangerUnit::BulletCollision` and `DestroyCollision` route damage to Lua; projectile flight/collision stay C++ | Lua decides bullet/collision damage; C++ executes weapons, effects and collision | `script_live_decisions` | 5 |
| INT-07 | Live dialogue decisions | `[x]` | `uvs/diagen.cpp` calls Lua `SelectDialogSpecialPhrase`; dialog data/render remains C++ | Lua selects special phrase/condition actions; C++ keeps dialog files, render and legacy fallback | `script_live_decisions` | 6 |
| INT-08 | Live session/RTO decisions | `[x]` | `MainMenuRTO::Quant` asks Lua `PlanMainMenuExit` for quit/new-game; RTO loading/timing stays C++ | Lua returns the main-menu session decision; C++ keeps RTO timing, loading, video and transitions | `script_live_decisions` | 6 |
| INT-09 | UI renderer consumes Lua/TOML screens | `[~]` | `LayoutUiRenderer` renders the main menu, options, graphics, sound, controls, credits and save-slot list from `scripts/ui/layouts` over `ivMap`/`i_terrPutStr`; sound uses the legacy `snd_shp` scroller; controls fills `kind = "key"` labels from the live `iGetControlCode` table and supports capture/clear/reset; the credits hub and nine pages keep the legacy `iS_StringElement` text columns and raw terrain bitmap logos through `kind = "text"`/`kind = "image"`, including the original scale/smooth press animation; the New Game intro keeps the three lore texts in a fifteen-line `kind = "text_reader"` pager with live titles and Next/Prev/Play bitmap buttons in the original `TERRAIN4` palette so the Play bug stays red; the save-slot screen keeps the `LOAD GAME`/`ПРОДОЛЖИТЬ ИГРУ` title and the original left-name/right-time columns; the escave location page stays on the native iScreen renderer because its shutter/window open-close animations are terrain overlays that depend on native object order and `fon` capture; `ui/layouts/escave_chrome` remains the canonical six-button definition and is used with the shop handoff once the layout renderer owns those terrain layers; the offset shop page uses `ui/layouts/escave_shop_chrome` for its ten `Button06`..`Button15` buttons with the same variants, hiding the mechos sign where the source object is absent, while ActInt keeps drawing the AVI/matrices/list chrome; the identification screens use `ui/layouts/identification` as an interactive row map while the native iScreen keeps drawing and running the text input/connect events; the multiplayer entry page draws its title and Join/Create/Port/Main Menu text from `ui/layouts/lan`, binding each row to its native object for the live height/smooth state while the native screen runs the selection/press/transition events; the join-server page, the static create/searching/failed/config-failed/port pages and the two player-settings pages draw their text from layouts (the name/color and port rows use `native_text` for the live strings, and Configuration screen 2 uses the small-font variant); the shop mech/item/weapon list contents come from `ui/panels/shop_list`, the PricePanel and right InfoPanel rows from `ui/panels/shop_price`/`ui/panels/shop_info` with the legacy InfoPanel pixels and a C++ fallback; the inventory item InfoPanel rows come from `ui/panels/inventory_info` with the same legacy renderer and fallback and the pickup on-off actions from `ui/panels/inventory_pickup`; the in-game inventory overlay is a live `ui/layouts/inventory` model that owns the pickup/inventory buttons and overlay surfaces and validates the `pickup_weapons`/`pickup_items`/`toggle_inventory` actions before the original ActInt press events run, while ActInt keeps drawing the overlay; the escave shop ActInt overlay is a live `ui/layouts/shop_actint` model that owns the overlay surfaces while C++ checks the native shop mode and ActInt keeps drawing and running list/AVI/buy/sell events; the escave dialog answer menu content (prefix/questions/postfix and answer codes) comes from `ui/panels/dialog_answers` while the live `ui/layouts/dialog_actint` model owns the phrase/answer surfaces and ActInt still renders the native panel and menu; the game/shop time InfoPanel rows come from `ui/panels/time_info` with the legacy special time color; world AI message type/timing/color/text come from `ui/panels/world_messages` while `ui/layouts/world_message` owns the message surface and C++ only checks the native prompt visibility so ActInt keeps the typed rendering; the surface HUD is a live `ui/layouts/hud` model that owns the indicator/menu/button/panel/IBS surfaces and the `actint_menu` function-menu model (type, chrome, visible rows, labels) while C++ validates the live menus and the native info mode and the function-menu draw implementation is renderer-owned (`ui/actint_menu_draw.cpp`) with the native menu objects supplying the live rows; the escave PARAMETERS overlay takes its five InfoPanel rows from `ui/layouts/parameters_panel` and the live session while the legacy InfoPanel still draws them; non-selectable triggers are centered in their widest state and `x_ru` overrides the localized X column; the native-menu subpages hand the frame to `NativeMapPage` row maps (lan, server, identification and the server search/create/config/info/chat flow); focused selectable buttons rise from the legacy unselected height scale over seven frames, focus changes play `SOUND_SELECT`, the first left click selects a resting row and the second lowers it before the action, right click runs the legacy `smooth_obj` dissolve and then hides the row before activating it, hit testing uses the measured terrain-text box while ignoring non-interactive labels, the scaled renderer converts window mouse coordinates into the 800x600 iscreen space once so cursor/hit testing/legacy objects share one system, and main-menu `Bug*` images come from the shared `ui/layouts/menu_decorations` panel merged into every menu page, keep their original animation and are no longer drawn from the native global copies | C++ widget renderer consumes every `scripts/ui/layouts` screen, dispatches named actions to `scripts/ui/screens`/`state`; input/focus/rendering stay C++ | `script_ui_renderer`, `101_layout`, `102_ui_renderer`, live screenshot comparison | 6 |
| INT-10 | Text/localization runtime bridge | `[x]` | `dgFile::load` consults `core::TextBridge` for legacy `.text` files; `live/text` serves raw blobs from `vangers.content.text` catalogs with file fallback | Lua owns catalog lookup/fallback; C++ keeps file IO, CP866 rendering and the legacy fallback | `script_live_decisions` (text bridge hit/miss/bytes) | 6 |
| INT-11 | Content/mod runtime loading | `[x]` | live startup calls `ScriptHost::LoadMods("mods")`; mod-defined items are applied through `vangers.content.data.define_item`, other content stays in the validated Lua registry | startup loads validated mods, applies item definitions and reports structural errors without aborting; mech/world runtime remains C++ | `script_live_bootstrap` (mod item + live module plan) | 4/7 |
| INT-12 | FX/audio host drain | `[x]` | `LiveScriptSession::Tick` drains `vangers.fx`/`vangers.audio` into sinks; `live_bridge` maps supported effects to `EffD.CreateExplosion` and named audio to `StartEFFECT`, with per-tick limits/statistics | game sink invokes existing effect/audio APIs; playback stays C++ | `script_live_decisions` (drain/rate limit), `vangers` build | 5/6 |
| INT-13 | Network intents and shared validation | `[ ]` | C++ sockets/protocol; `net/actions.lua` and `net/validate.lua` are test-only; canonical server is `vangers-srv` (`refactoring`) | live bridge drains high-level net actions; server binds the same Lua command/event validator through `mlua`; first slices are `NET-06`/`NET-07` | `98_net_validate`, transport smoke | planned; server chosen, tracked as `NET-06`..`NET-09` | 7 |
| INT-14 | Save/reload of wired live module state | `[x]` | `VLS1` saves registry/RNG/shop/timers; the module contract is `vangers.save` plus named timers | modules persist required state in `vangers.save`; save/load and module reload restore it | `script_live_decisions` (module state round-trip), `script_live_save` | 5/7 |

## T. Remaining logic inventory

These rows inventory C++ logic that still lacks a complete Lua decision model.
They are not a second feature status: a `MIG-*` row closes when its linked
`INT-*` or legacy row closes. Rows marked `[x]` are retained as an audit trail;
only `[~]`/`[ ]` rows are actionable. `OUT-*` rows are intentionally excluded
and stay C++.

| ID | Status | Logic still in C++ | Lua state / closure | Linked row | Tests |
| --- | --- | --- | --- | --- | --- |
| MIG-01 | `[~]` | Screen/widget/event runtime (menus, shop, HUD, parameters, results) | UI content, panels, lists and actions are now Lua (`INT-09`); the parser/compiler and `.scr`/`.inc` sources are gone, native widgets are built from generated TOML, and events dispatch through named actions. Pause, the in-game inventory overlay, the escave shop ActInt overlay, the escave dialog, the world message, the surface HUD and the multiplayer results pages are layout-driven. The iScreen pixel bodies now live in `src/ui/iscreen_draw.cpp`; the multiplayer entry page, the join-server page, the static create/searching/failed/config-failed/port pages, both player-settings pages, the identification screens, the full network flow and the multiplayer results pages draw from layouts; every `NativeMapPage` entry is layout-drawn and the native call sites remain only for the events and live state. Remaining: real network data fixtures and review/splitting of the migration PR (`UI-14` follow-up) | INT-09, UI-14, LEG-07, LEG-08 | live UI + reference snapshots |
| MIG-02 | `[x]` | Live AI sensor/target/mode/order state | closed by `INT-04`: Lua owns profile/reaction/guard/destination/event decisions; sensors, A*, raycast and movement stay C++ by design | INT-04 | `script_live_decisions`, `script_ai_profile`, `script_ai_headless`, `script_ai_destination`, `script_perception` |
| MIG-03 | `[x]` | World/bunch/quest/tabutask/cult-game runtime | closed by `INT-05`: Lua owns bunch/quest/tabutask transitions; C++ applies mutations and keeps structures/save | INT-05 | `script_live_decisions`, `script_live_replay`, `script_world_shadow`, `script_bunch_shadow`, `script_quest_shadow` |
| MIG-04 | `[x]` | Combat/device/item effect execution state | closed by `INT-06`: Lua owns damage/formula/plan decisions; C++ executes weapons, effects and collision | INT-06 | `script_live_decisions`, `script_combat_shadow`, `script_combat_replay`, `script_bullet_shadow`, `script_devices_shadow`, `script_items_shadow`, `script_effect_shadow` |
| MIG-05 | `[x]` | Diagen cell/query/condition/effect runtime | closed by `INT-07`/`INT-10`: Lua owns special-phrase/condition actions and text catalogs; C++ keeps dialog files, render and fallback | INT-07, INT-10 | `script_live_decisions`, `script_diagen_shadow`, `script_diagen_snapshot`, `script_dialog_shadow` |
| MIG-06 | `[x]` | Session/RTO flow and screen transitions | closed by `INT-08`: Lua owns main-menu/session decisions; C++ keeps RTO timing, loading, video and transitions | INT-08 | `script_live_session`, `script_live_replay`, `script_lua_rules` |
| MIG-07 | `[x]` | Content/mod/localization runtime | closed by `INT-10`/`INT-11`: Lua owns validated catalogs/mods/item definitions; C++ keeps file IO, CP866 rendering and mech/world runtime | INT-10, INT-11 | `script_mod_content`, `script_live_bootstrap`, `script_live_decisions` |
| MIG-08 | `[ ]` | Network intent transport and server validation | blocked by `INT-13`; the canonical server is `vangers-srv`; `net/actions.lua` and `net/validate.lua` remain test-only | INT-13, `NET-06`..`NET-09` | transport + server smoke |

## U. Extensible entity types

The `EXT-*` rows follow [`extensibility.md`](extensibility.md) and
[ADR 0004](../../adr/0004-extensible-type-registry.md). They are separate from
the UI migration and are not closed by `UI-14`.

Target network object types: `object_type`; runtime instances: `object`;
`properties`, `visible_to`, `access`, `settings`; see
[06-objects.md](../../spec/mod-api/06-objects.md) and
[03-mod-schema.md](../../spec/mod-api/03-mod-schema.md). Engineering tasks:
P0-05..P0-15, P2-01.

| ID | Check | Status | Current C++ | Target Lua/API | Tests | Phase |
| --- | --- | --- | --- | --- | --- | --- |
| EXT-01 | Type registry, stable names/IDs, base catalog | `[x]` | `src/script/type_registry.*`, `GameData::LoadBaseModels` | sealed `TypeRegistry` with canonical names, base aliases, deterministic legacy/runtime ids, sim/content hashes; base catalog covers items, mechs, worlds, towns, passages, bunches, music, named particle effect/sound aliases, base bullets, tabutask work handlers and `game.lst` models | `script_types` | 1 |
| EXT-02 | Content pack schema, validation, hashing | `[x]` | C++ `GameData::LoadContentPacks` + Lua `vangers.content` test registry | `mods/<name>/mod.toml` `content` array, TOML pack sections, version/name/path validation, per-pack rollback and warnings, pending registry sealed with `SealTypes`; `vangers.content.types.register` and `vangers.content.register` type sections work before seal; deterministic `depends` ordering and `capabilities` validation; mutation smoke covers malformed packs; driver-field cross-reference checks arrive with `EXT-05`/`EXT-06` | `script_types`, mutation smoke | 2 |
| EXT-03 | Read-only `vangers.content.types` in live/headless | `[x]` | `GameData::RegisterLua` | `get`/`list`/`exists`/`count`/`legacy_id`/`sim_hash`/`content_hash`/`sealed`/`categories`; read-only records; `--ext-types=on|off` / `VANGERS_EXT_TYPES`, default on (`--ext-types=off` keeps the legacy save shape) | `script_types`, `script_lua_rules` (`115_types`), `core_scripting_config` | 1 |
| EXT-04 | Data-only music/sound/message/item/mech/world/town definitions | `[x]` | legacy `.prm` loaders + `uvs/live_content` live adapters | `[[items]]` definitions append to the live `uvsItemTable` after the base load; `[[mechs]]` main/raffa definitions insert before shop distribution and constructor definitions append to the constructor group, preserving base constructor ids and reusing an existing model; base music catalog plus `[[music]] file` packs and `vangers.audio.play_music` live intent are wired; `[[sounds]]` data-only `.wav` effects resolve through the sealed catalog, cache their samples and play through `vangers.audio.play` with legacy effect fallback; `[[messages]]` entries append lazy type/time/color/en/ru messages to the live world-message catalog; `[[worlds]] replace` patches an existing `uvsWorld` slot's size powers before town positions are validated, keeping base indices and the legacy fallback; `[[towns]] replace` repositions an existing escave/spot in the linked arrays without changing its world or trade lists; `uniVangLoad` reapplies item/mech/world/passage/town definitions before saved inventories and counters are read, so ext saves rebuild the same pack indices (same pack set; the `VSH1` script-state gate remains) | `uvs_live_content`, `script_types`, `script_live_session` | 3 |
| EXT-05 | Lua object core and behavior host | `[x]` | `src/script/behavior_host.*`, `src/script/lua_object.*`, `src/script/lua_runtime.*`, `src/units/scripted_world_object.*`, `LiveScriptSession` | headless `BehaviorHost` with canonical object types, spawn/tick/touch/destroy hooks, bounded plain-data contexts and isolated Lua errors; sealed `TypeRecord.behavior` metadata drives `RegisterFromRegistry`; `LuaObjectRuntime` factory binds a sealed catalog to behaviors and the store; live sessions create and tick one runtime per lua category (object/effect/sensor/engine/bullet/device), expose `LastScriptedError`, apply `spawn_object`/`despawn_object`/`spawn_lua`/`despawn_lua` with result ids, and append the object `VSO1` plus the `VSM1` multi-category snapshot to live script state (effects remain transient); `LuaObjectStore` with monotonic ids, limits, category-aware registry validation, spawn/tick/touch/despawn, failed-spawn rollback and transactional snapshots; object types with a `model` create a rendered legacy `Object` through the bounded physical sink, restore it on load and remove it on despawn/world close; sensor/engine touch volumes, rich engine state machines and device attachment/use proxies are covered by the same sink; engine mode/timer/touch state is saved in the physical `VSE1` section, and lua device item prototypes carry `device_in`/`device_out`/`device_active`/`device_deactive`/`device_quant`/`device_empty` hooks | `script_behavior`, `script_lua_object`, `script_lua_runtime`, `script_live_session` | 4 |
| EXT-06 | Lua effect/sensor/engine/bullet/device drivers | `[x]` | `GameData` effect definitions, category-aware `LuaObjectRuntime`, `GameEffectSink` | `[[effects]]` data-only aliases map a sealed name to an existing `EFF_*` particle id and can carry behavior hooks; `spawn_effect`/`despawn_effect` run the spawn/tick/destroy lifecycle under `effect.spawn`, with the alias particle emitted at spawn when a live effect sink exists; `spawn_lua` drives headless sensor/engine/bullet/device stores under `object.spawn`; sensor types spawn a legacy touch volume, engine types with `model` create a `ScriptedEngine: LocationEngine` with mobile-location animation and door/cyclic state, elevator engines attach to a town `EnterCenter` and reuse the legacy escave/spot teleport path, bullet types with `template` spawn a real legacy projectile, and device types with `template` spawn a dropped legacy device with bounded energy/cooldown/ammo rules and attachment hooks; data-only items can enter legacy shop lists with `shop`/`price`/`sell_price`; base-id `default` rejection remains | `script_types`, `script_behavior`, `script_live_session`, `uvs_live_content` | 5 |
| EXT-07 | Dynamic world/town/passage/bunch runtime | `[~]` | fixed `WORLD_MAX` array, ActInt 13-world map cap | `[[passages]]` entries add a passage between existing worlds before the per-world arrays are linked, with world/duplicate/bounds validation; `[[towns]] template` entries add a new escave/spot before the arrays are linked by cloning the template's shop/trade/item lists (escaves clone the template bunch with independent cycle tables), with existing names skipped on save load; `[[worlds]] add` appends pack worlds before towns/passages, copies the template color/light tables, starts with empty crypt/location data, and switches extra-world saves to version 15 (base saves stay version 14/10-int shape); `vangers.worlds` exposes a read-only world list, main towns, passages and a deterministic passage-graph route; ActInt compass-map generation beyond the 13-world map cap remains | `script_types`, `uvs_live_content`, `script_live_session` | 6 |
| EXT-08 | Tabutask work/condition registry | `[x]` | `core/tabutask_names.h`, `src/script/tabutask_host.*`, `uvs/live_content` task offers, `uvs/live_bridge` event queue | base work and target names; `[[tabutasks]]` offers are inserted after the matching base task town before `TabuTable` is built, shifting later town ids without moving base task ids, with town/world/target/work/item/race validation; pack works (`<pack>:tabutask_work/<name>`) get deterministic ids after the base range and resolve through the hook host; `vangers.tabutask.on` activate/resolve/erase/cycle notifications keyed by canonical work or `*`; `vangers.tabutask.condition` completion hooks evaluated per live tick with a 32-call cap; active snapshots; hooks are budgeted, cleared on reload and ignored in shadow mode | `script_tabutask`, `script_live_session`, `uvs_live_content` | 7 |
| EXT-09 | Spawn/despawn commands and mod capabilities | `[~]` | `LiveScriptSession`, `LuaObjectRuntime`, `GameData` capabilities | `object.spawn` pack capability is validated and recorded; live `spawn_object`/`despawn_object` commands apply to the lua runtime only when the source mod grants `object.spawn`; object types with a `model` also render through the physical sink, and sensor/engine/bullet/device types have physical drivers; server-side capability grants remain deferred with the network protocol | `script_types`, `script_live_session` | 4 |
| EXT-10 | Save/network type hashes, migrations, unknown-type policy | `[~]` | `LiveScriptSession::SaveScriptState`/`LoadScriptState`, `uvsLivePreflightSave` | ext-type saves append a `VSH1` header with sim/content hashes and the content-pack list, plus a fixed `VSP1` footer after the live blob; `acsLoadData` validates the footer before `uniVangLoad` mutates the legacy tables, while legacy/no-footer saves keep the existing `VSH1` check; base saves with ext off keep the legacy byte shape; lua rows use `VSO2` with the type version (`VSO1` accepted), full-game loads enable recovery so a catalog/pack mismatch or missing type drops unknown lua objects with warnings, and type-version changes are accepted while strict `LoadScriptState` still rejects them; the network handshake remains deferred | `script_live_session`, `script_live_save`, `script_lua_object` | 8 |
| EXT-11 | Performance, determinism and security gates | `[~]` | `ScriptEngine::CallWithBudget`, `BehaviorHost`, content pack validators | host behavior, UI model, decision and file/module calls now run under the engine instruction budget and error hook, nested host calls keep the outer budget, and a runaway `while true` hook or decision is rejected without affecting later calls; asset paths, mech model names and behavior module names are validated by the pack loader, as are capabilities; content paths reject absolute/drive, `..`, backslash and colon forms; manifest/content file size, pack directory count, content-list length and per-pack definition caps bound startup; an optional wall-clock budget stops expensive C-level work and is covered by a spin test; the deterministic mutation smoke covers current pack sections and resource limits, and a seeded manifest/content fuzzer checks that rejected packs leave no definitions or types; `docs/scripting/security-review.md` records the internal review and residual risks; independent external review remains | `script_behavior`, `script_types`, `script_pack_fuzz` | 9 |
| EXT-12 | Mod fixture, docs and base-parity acceptance | `[~]` | `tests/script_fixtures/type_packs/mods/example`, `tests/script_fixtures/mods/behaviorpack`, `tests/script_full_game_catalog_test.cpp`, `script_types`, `script_live_session` | one example pack and one live-session pack add an object, item, mech, music track, sound, effect, world replacement/addition, passage and town replacement; the live session exposes every definition through `GameData` after sealing; an ext-on live state matches the ext-off values/RNG/runtime/shop sections (replay source hash excluded because behavior files are loaded); `script_full_game_catalog` loads the shipped `vangers/bin` data and pins base counts plus sim/content hash goldens; gameplay replay parity and rendered-world goldens remain | `script_types`, `script_live_session`, `script_full_game_catalog` | 9 |

## Current summary

At the snapshot date the feature table has **197 done**, **13 partial**, **2
planned** and **11 out-of-scope** rows (223 rows total; the legend is not
counted). These counts include the `INT-*` rows; the `MIG-*` inventory rows are
not status-marked and are not counted.

Last full verification: MSVC/Ninja `ctest` now has 100 tests. The two
timing-sensitive p99 gates (`core_universe_scale` and `script_perf_gate`) can
flake under parallel or repeated load and pass when re-run separately; all
other tests pass in the full run. `ui_escave_pause`/`ui_game_pause` load the
real escave fixture, compare the initial and post-action ActInt pause ACS
dump/BMP (plus raw indices for the in-game screen), and check the Resume/Abort
exits. `ui_inventory` uses the same fixture, enters `AS_INV_MODE` through the
original fullscreen Enter events, compares the initial/action BMP+raw+dump and
checks the inventory-mode close path; its capture clears the animated
world/HUD backdrop and pins the gauge/clock indicators so the goldens are
stable. `ui_shop` enters the 800-offset shop page through the original
`Button04` event, compares the initial/action BMP+raw+dump with the
`shop_actint` layout active, switches the items category and leaves through
`Button09`. `ui_dialog` forces the real Lampasso question into the Podish
fixture, compares the initial/action/advance dialog BMP+raw+dump while the
`dialog_actint` layout is active, closes the escave and compares the in-game
`AI_MESSAGE_INCOMING_MESSAGE` prompt with the `world_message` layout active.
`ui_hud` leaves the escave, pins the time/gauge/camera state, hides nearby
prompts and moving minimap markers, and compares the surface HUD BMP+raw+dump
with the `hud` layout active. MSYS2 UCRT64 last passed 86/86 before the
`actint_action`, pause, inventory, shop, dialog and HUD tests were added; the
desktop CI matrix is green at `e9027095`.
Android/Emscripten smoke is still not set up.

Important: the live session now loads `scripts/live/init.lua`, the enabled
modules from `scripts/live/modules.toml` and optional `mods/`. The scalar
decision bridge calls Lua from the real `core` rule functions for movement,
trade, AI events, bunch/quests, combat damage and dialog phrases; `road.cpp`
asks Lua for the main-menu decision, `dgFile` asks Lua for `.text` blobs, and
`LiveScriptSession::Tick` drains FX/audio intents to `EffD`/`StartEFFECT`.
`LayoutUiRenderer` now renders the main menu, options, graphics, sound,
controls, credits, intro and save-slot screens from `scripts/ui/layouts/` over
the existing heightmap and terrain font, with EN/RU catalogs selected from
`lang()`, localized X columns, the original segmented volume scrollers, live
key-binding capture, the legacy credits text/bitmap elements and the paged
intro reader; focus changes play the legacy selection sound, clicks run the
seven-frame press or the legacy `smooth_obj` + eight-frame hide sequence before
switching, hit boxes follow the measured terrain text, scaled-window mouse
events are converted into the 800x600 iscreen space once for the cursor, hit
testing and legacy objects, main-menu `Bug*` images run their layout image
animation from the shared `menu_decorations` panel, and layout screens pin
`iScreenOffs` to zero; the network pages are native row maps while the native
page drawing remains, and the per-player results pages are bound through
`results_chrome`/`results_detail`. The escave PARAMETERS overlay is the first
in-game panel: its rows come from TOML/Lua while actint's InfoPanel keeps the
pixels. Rendering, input, physics, resource
IO, object lifecycle and audio playback remain C++ by design. `INT-09` stays
partial, legacy removal is blocked on it, and the full headless core, network
transport and platform CI remain open.

- **done:** runtime/sandbox/events/timers/RNG/save, live module bootstrap plan,
  live scalar decision bridge (movement/orders, trade prices, AI events, bunch/
  quests, combat damage, dialog phrases), main-menu session decision, live text
  bridge, startup mods with item definitions, module save contract, phases,
  typed events, deterministic RNG, handles/commands, read-only `.prm`,
  headless harness,
  replay, core trade/shop, mech/item rules, energy/oxygen, combat/armor/device
  rules, rewards, save schemas, diagnostics/profiler, module loader/manifests,
  live hot reload, live snapshots, item/mech trade, stage/restock/assort,
  movement/order and item/device/weapon commands, live replay hashes, script/
  RNG save-load, timer/subscription persistence, replay metadata, perf/tests;
- **partial:** layout UI renderer (`INT-09`) — main menu/options/graphics/
  sound/controls/credits/intro/save slots are live from Lua/TOML with the
  original heightmap/font look, focus-rise animation, segmented volume bars,
  live key-binding capture, legacy text-column/bitmap credits pages and the
  paged intro reader; selection sound, press and smooth/hide animations and
  measured text hit boxes are in place; the save screen keeps its localized
  title and two columns, the intro buttons use the original `TERRAIN4` palette;
  the escave location and shop chrome are live button models with explicit
  l0..l6 variants selected by `curLocData->ID`, the shop Price/InfoPanel rows,
  list menu content,
  inventory item InfoPanel rows, inventory pickup actions, dialog answer
  menu content, time InfoPanel rows and world AI message content come from Lua,
  and the PARAMETERS overlay content is live from TOML/Lua while actint still
  draws its InfoPanel; the in-game inventory overlay has a live layout that
  binds the native pickup buttons, matrix, counter, InfoPanel and IBS
  background and validates pickup/toggle actions before ActInt presses them;
  the shop ActInt overlay has a live layout that owns the matrix/menu/panel/AVI
  surfaces while C++ checks the shop mode and ActInt keeps drawing and running
  list/AVI/buy/sell events; the escave dialog and world message own their
  surfaces and C++ checks the native qMenu/InfoPanel/prompt readiness while
  ActInt keeps drawing and timing them; the surface HUD uses a live layout that
  owns the indicator/menu/button/panel/IBS surfaces while C++ checks the native
  info mode; the multiplayer results pages use
  `ui/layouts/results_chrome`/`results_detail` for their row/title/back surfaces
  while the native iscreen keeps drawing and handling the rows, and live network
  verification is deferred with the network scope; live UI harness
  (`TEST-13`) —
  EN/RU main-menu/options/graphics/sound/controls/credits/intro/load-menu
  goldens, deterministic save and settings fixtures, hover/click/rclick/key
  paths, rebind/clear/reset checks, credits animation/navigation, intro paging
  and a desktop-resolution `mouseprobe` conversion check exist, remaining
  screens pending;
  cross-platform smoke (`TEST-09`) and CI matrix (`GATE-09`) —
  Android/Emscripten deferred, desktop matrix green;
- **planned/deferred:** full game-core headless (`RT-22`) — deferred until a
  non-test use case; network transport/server validation (`INT-13`) — blocked
  on server choice; native widget drawing migration (`UI-14` follow-up) —
  retire the remaining native drawing code;
- **integration:** `INT-01..INT-14`; bootstrap, movement, shop, AI, world,
  combat, dialogs, session, text, content, save and FX/audio sinks are wired;
  the layout UI renderer covers the menu screens and the escave PARAMETERS
  overlay; remaining screens and network transport/server validation are open;
- **remaining logic:** `MIG-01` (UI runtime; remaining `UI-14` layout/widget
  work) and `MIG-08` (network transport/server validation; blocked on
  `INT-13`).
  `MIG-02..MIG-07` are closed by `INT-04..INT-11` and retained as an audit trail;
- **out:** renderer, physics, terrain, input, audio/video playback, resource
  IO, object lifecycle, network transport/protocol 6.

Deferred decisions are recorded in
[ADR 0003](../../adr/0003-defer-platform-headless-and-server.md): Android/
Emscripten smoke and the full headless core are not current blockers, and
server validation waits for a canonical server source.

Use the row statuses, not this paragraph, as the authoritative state. When a
row changes, update its tests and the linked domain summary.
