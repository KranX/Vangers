# Removing the compiled `.uib` UI resources

Status: completed for the `.uib` removal (UI-14); kept as the migration record.

Related documents:

- `docs/scripting/ui.md` — layout renderer, native widgets and known gaps
- `docs/scripting/spec/checklist.md` — UI-14, LEG-07, LEG-08
- `docs/scripting/spec/migration.md` — phase 6 (UI and legacy DSL)
- `docs/scripting/spec/ui-content-conversion-plan.md` — converting the legacy
  DSL sources into the existing layout/TOML/Lua content
- `docs/scripting/spec/ui-content-file-map.md` — old source files to new
  layouts/data, with migrated/partial/pending status and follow-up tasks
- `scripts/ui/content.toml` - the empty guard against compiled UI content

## Goal

Make Lua/TOML the only authored source of UI content and behavior:

- no `*.uib` files;
- no `BIN_SCR_1_00` reader;
- no `native_*_loader.cpp` / `native_ui_stream.*` in the game build (they stay
  in the dev-only `vangers_ui_content_ir` importer);
- no `_BINARY_SCRIPT_` / `BINARY_SCRIPT` build path;
- every screen and widget drawn through `LayoutUiRenderer`, with no
  `legacy_*` bindings left.

C++ keeps rendering, input, focus, scrolling, animation, AVI playback,
palettes, fonts, localization conversion, physics and asset IO. Lua/TOML owns
screen models, geometry, labels, actions, navigation, validation and content
tables.

## Current state

No compiled `.uib` resources remain. The native iScreen dispatcher graph is built
at startup from the generated `scripts/data/iscreen/oftr_en.lua` and
`oftr_ru.lua` TOML (produced from the pinned `data/iscreen/oftr*.scr` sources at
`9f37f69d^`), the four ActInt containers are replaced by the generated
`scripts/data/actint` TOML, and the two `acs_low*.uib` pause/save containers are
replaced by the source-first ACS loader.

`data/resource` also contains 88 tracked BMP/BMO/SVS/TXT assets that are
referenced by the layouts and native widgets. Those assets are not the target
of this plan; only the `.uib` container and the native widget graph are.

The iScreen drawing ownership is split the same way as the ActInt widgets: the
`iScreenElement`, `iScreenObject`, `iScreen` and `iScreenDispatcher` `redraw`
bodies live in `src/ui/iscreen_draw.cpp`, while the native classes keep parsing,
layout, state and event handling. The multiplayer entry page and the static
searching/failed/config-failed server pages now draw their text from layouts;
the identification and the remaining network row-map pages still call the
native redraw through their page renderer. Replacing those call sites with
layout-owned widget drawing is the remaining INT-09/MIG-01 work.

Screens already driven by layouts (native widgets still draw or run events):

- main menu, options, graphics, sound, controls;
- credits and intro;
- load menu;
- escave chrome and escave shop chrome;
- inventory;
- shop / shop ActInt;
- dialog / dialog ActInt;
- world message;
- surface HUD;
- multiplayer results;
- parameters panel;
- server search/create/config/info/chat flow (search, iSearch, create,
  configuration, failed/config-failed, server config/info, chat, select game,
  game parameters, Hall of Fame, INet host and port).

Remaining native-only screens:

- `fncMenu` drawing: the function-menu chrome (menu type, geometry, `.bmo`/IBS
  assets, visible rows and row labels) is described and validated by
  `ui/layouts/hud` through `kind = "actint_menu"` widgets. The draw
  implementation now lives in `ui/actint_menu_draw.cpp` and `fncMenu::redraw`
  delegates to it, so the renderer layer owns the pixels; the live native menu
  objects still own the call site, but the whole `fncMenu` graph is now built
  from generated source data before the layout pass, so their rows and geometry
  are source-first too.
- HUD/InfoPanel drawing: the `InfoPanel::redraw` body now lives in
  `ui/actint_panel_draw.cpp` and the renderer layer owns its pixels; the live
  native panels still supply the rows. The button, counter and indicator draw
  bodies live in `ui/actint_widget_draw.cpp` the same way.
- ActInt data blocks: every compiled ActInt table is now source-first. The
  `fncMenu` graph, camera bitmap menus, game/iScreen items, matrices, panels,
  counters, buttons, indicators, world data, BML/IBS surfaces, color schemes and
  the eight iScreen escave locations (`scripts/data/actint/...`) are built from
  the generated TOML sources before ActInt init; nothing is compared with or
  copied from compiled tables. The loaders report `*_source=source` and
  `*_parity=ok` (the parity field is a fixed success marker now that the
  compiled comparison scaffolding is gone). The four ActInt `.uib` containers
  are removed; the native iScreen graph is built from
`scripts/data/iscreen/oftr_{en,ru}.lua`.
- ActInt item/mech parameters are source-first: `scripts/data/actint/parameters.lua`
  is generated from the legacy `item_prm.inc`/`mech_prm.inc` sources with
  `vangers_ui_content_ir --emit-lua prm actint/aci_low.scr scripts/data/actint/parameters.lua`,
  and `vangers::ui::LoadSourceActIntParameters` validates the fixed `pData` slots
  and applies the source values at startup. `ui_hud` records `prm_source=source`
  and `prm_parity=ok`; the compiled `.uib` tables are removed.

The identification screens are layout-drawn in `ui/layouts/identification`:
the layout owns the title, labels and prompt rows; the name/password inputs
and color trigger read their live visible string from the native object with
`native_text`, while the native iScreen keeps running the text input/connect
events. The multiplayer entry page is layout-drawn in `ui/layouts/lan`: the
layout owns the title and row text, each row binds to its native object for the
live selection/press state, and the native 800-offset page still runs the
Join/Create/Port/Main Menu events. The join-server page owns its title and
Back/LAN/Internet text in `ui/layouts/server`, with the localized Back geometry
in `x_ru`/`y_ru`. The static `server_create`, `server_searching`,
`server_failed` and `server_config_failed` pages use the same `native_object`
binding and draw their text from their layouts; the port page also reads its
live input value with `native_text`. The two player-settings pages
draw their title/labels from `server_player`/`server_player2`; the name input
and color trigger use `native_text` to read the live native string, the trigger
uses `native_center` for the native element X, and the second page keeps the
small HD font. The host-configuration page (`server_register`) owns its
title/labels and the live name/game strings; the native page keeps the input,
game list and OK/disconnect events. Each of the five game-parameter variants
has its own layout (`server_game_params`, `server_game_params1`..
`server_game_params4`) with the English `x`/`y` and localized `x_ru`/`y_ru`
columns; the trigger/number fields use `native_text`, triggers also use
`native_center`, and the native page keeps the trigger/input/OK/Cancel events.
The server-info, chat, select-game and Hall of Fame pages are layout-drawn too:
`server_info` owns its labels and live server/game rows, `server_chat` owns the
title and the localized option positions, `server_select_game` owns the title
and three live game rows, and `server_hall_of_fame` owns the title and the ten
place/name/rating rows (`native_text` + `native_center` for each cell, with the
native front-to-back order kept for the overlapping placeholder columns). The
Internet host page (`server_host`) owns its title/labels and live host/IP/proxy
values; the proxy server/port rows read the live element terrain so the proxy
trigger switch between terrain and palette text stays native. The LAN/Internet
list pages (`server_search`, `server_isearch`) own their title and controls and
bind the five live rows to `List00`..`List04` (`native_text` +
`native_center`). The native iScreen keeps running the list/input/trigger/back/
network events; the layouts
own the source rows, the language-specific Back/OK positions and the named
actions, and forward the click. `MainMenuRTO` drives them through the
`NativeMapPage` table. The native iScreen compatibility graph
is therefore `runtime`-owned (`iscreen_runtime`) rather than a user-facing
`server_flow` screen.

The ActInt tutorial prompt texts are no longer screen content: they
resolve from `ui/panels/tutorial_prompts` and the shared catalog when scripting
is on, with the compiled strings kept only as the scripting-off fallback. The
`actint_*` containers stay `runtime`-owned because the other native overlays
still draw from them.

Current layout bindings that must reach zero:

| Binding | Count |
| --- | --- |
| `legacy_object` | 0 |

The escave chrome and shop chrome reached zero through explicit
`[[widgets.variants]]` for l0..l6: the layouts now carry the source geometry,
bitmap paths and null levels, and `LayoutUiRenderer::SetLocation` applies the
variant selected by `curLocData->ID`. The native iscreen objects still run the
events, but no layout property is copied from them.

`legacy_acs`/`legacy_acs_object` are already gone: the pause and save screens
are built from source-first ACS content. `ui/layout_source.cpp` reads the same
TOML with toml11, `script_ui_acs_parity` checks the C++ and Lua models match
for all five screens in EN/RU, and `ui/acs_source_screens.cpp` builds the five
dispatcher screens at startup without reading `acs_low*.uib`. The
`acs_runtime` ownership record and the `acs_en`/`acs_ru` manifest entries are
removed with the files. The runtime `--scripting=off` fallback uses the same
source path.

## Strategy

Treat the migration as two layers:

1. **Content source**: replace `.uib` with Lua/TOML data.
2. **Renderer**: replace native widgets with layout-rendered widgets.

Layer 1 can land first. It removes the binary container and makes the data
reviewable, but keeps the native widget code. Layer 2 closes UI-14.

Layer 1 must reuse the existing `scripts/ui/layouts` and `scripts/ui/screens`
files, not create a second screen tree. Each logical screen has exactly one
owner: `legacy` (`.uib`), `transitional` (layout with `legacy_*` bindings),
`layout` (fully converted) or `runtime` (source-built native graph or a
compiled resource loaded by a native subsystem). The conversion plan in
[`ui-content-conversion-plan.md`](ui-content-conversion-plan.md) defines the
ownership registry, the deduplication rules and the tests that keep the two
systems from diverging.

Do not remove the `.uib` fallback until both layers pass the parity and golden
tests for every screen and locale.

## Phase 0 — artifact packaging and manifest (implemented)

- CI runtime artifacts now copy `data/resource` into the game directory
  (`artifacts/bin/resource` on Linux/macOS, `artifacts/resource` on Windows).
- `packaging/msys2/run-msys2.sh` and `packaging/msvc/run-msvc.ps1` copy the
  tracked native UI resources for local staging.
- `scripts/ui/content.toml` is the empty guard against compiled UI content.
- `tests/ui_content_manifest_test.cpp` (`ui_content_manifest`) fails when:
  - a listed file is missing;
  - a `.uib` file exists under `data/resource` but is not listed;
  - a record has an unknown kind/locale or an empty path.
- Workflows verify that the uploaded artifact contains the generated iScreen TOML
  and no `.uib` files.

This makes the absence of compiled UI content explicit and prevents “the game
requires `.uib` but the artifact does not contain it” regressions.

## Phase 1 — convert the legacy DSL sources to the existing layout/TOML/Lua content

The full conversion plan is
[`ui-content-conversion-plan.md`](ui-content-conversion-plan.md). It replaces
the earlier "recover the generator and emit Lua/TOML" idea with a source-first
conversion into the existing `scripts/ui/layouts` schema.

The short version:

1. Pin the source/parser baseline for iScreen, ActInt and ACS. The old
   `.scr`/`.inc` files are the source of truth. iScreen and ACS happen to
   compile byte-identically to the current `.uib`; ActInt needs the
   post-`3cf449e9` parser plus a quote-aware preprocess and is verified
   against the old parser object graph, not the `.uib`.
2. Build the baseline compiler as a development-only tool.
3. Add `--emit-ir` to walk the parsed object graph. Do not dump the binary
   `.uib` stream.
4. Normalise and deduplicate includes/macros: one text catalog, one asset
   table, one item/mech/map/ML entry, one template per shared fragment.
5. Merge the result into the existing `scripts/ui/layouts` and
   `scripts/ui/screens` files for screens that already have layouts; create
   layouts only for screens that do not.
6. Add a single-owner registry (`legacy` / `runtime` / `transitional` /
   `layout`) and make
   sure no screen is defined twice and no new `legacy_*` binding is added.
7. Apply post-baseline data fixes (B-Zone ML, item/mech/map/text changes)
   after the main conversion; do not port parser-only changes.
8. Remove `.uib`, `legacy_*` and the native loaders only after source-graph
   parity and EN/RU goldens pass.

The compiler and parser are development tools only. They must not be linked
into the game or shipped in runtime artifacts.

## Phase 2 — Lua/TOML content loader

1. Add a content loader that reads the generated Lua/TOML and constructs the
   same native widget objects as the `.uib` loader.
2. Make `scripts/ui/content.toml` (or its generated successor) the single
   source of resource paths; remove hardcoded `resource/...uib` strings from
   `src/iscreen/iscr_fnc.cpp` and `src/actint/ascr_fnc.cpp`.
3. Add a switch (`VANGERS_UI_CONTENT=uib|lua`, default `uib` during the
   transition) and keep the `.uib` path as a fallback.
4. Run the full UI harness and the full CTest suite with both backends.
5. Flip the default to Lua/TOML after parity, then remove the `.uib` fallback.

## Phase 3 — port the remaining screens and widgets

Order by dependency and risk:

1. `escave_chrome` / `escave_shop_chrome`: done through explicit
   `[[widgets.variants]]`, `LayoutUiRenderer::SetLocation` and
   `ApplyUiWidgetVariants`; the layouts carry the l0..l6 geometry/art and no
   `legacy_object` remains.
2. Pause screens (`ACS_PAUSE_SCREEN1/2`): done through the source-first
   `acs_input`/`acs_scroller` content and `BuildAcsScreen`; the pause `.uib`
   screens are no longer read. Save screens (`ACS_SAVE_SCREEN0..2`): done
   through `save`/`save_scr01`/`save_scr02`, `StartSave`/`QuantSave` and the
   native slot-name/input/save helpers; `ui_save` covers the initial frame, an
   edited slot name and both exit paths.
3. HUD/InfoPanel/indicator widgets: add layout kinds for indicators, matrices,
   counters, AVI, prompt and `fncMenu`; remove `legacy_actint_*` bindings.
4. Shop/inventory/dialog native drawing: move the remaining `legacy_actint`
   bindings to layout-rendered widgets while keeping the existing C++ drawing
   primitives where they are still needed.
5. Server flow: add layouts, actions and navigation (identification, the
   multiplayer entry and the join-server pages are already mapped).
6. Tutorial: add a layout and headless action tests.
7. Main-menu global decorations: done through the shared
   `ui/layouts/menu_decorations` panel merged into every menu page; the eleven
   `Bug*` objects are image widgets with their original geometry/bitmaps and
   click animation, and the native copies are no longer drawn. The logo
   objects on the credits pages are already layout images.

Acceptance for this phase:

- `legacy_*` count in `scripts/ui/layouts` is zero;
- every screen is layout-driven;
- EN/RU goldens pass at 800x600 and 1280x720;
- the UI harness covers every screen and action.

## Phase 4 — ML datasets

`ml_data_set` is not a layout. It contains dialogue animation events, commands,
channels, timers, speech keys and lock/unlock sequences.

1. Define a Lua/TOML schema for the eight datasets.
2. Convert the datasets and validate them at load time.
3. Add frame/event/timer parity tests against the current `.uib` data.
4. Remove `repair_bzone_speech_unlocks()` once the B-Zone dataset is correct in
   the new source.

Progress: the schema and the source-first data are generated into
`scripts/data/ml/escaves.lua` (eight datasets; 401 events, 1785 commands, 67
items and 74 sequences). `vangers_ui_content_ir --emit-lua ml
actint/aci_ml.scr scripts/data/ml/escaves.lua` emits the embedded TOML from the
pinned `.scr`/`.inc` sources, including the upstream `a58af3ac` B-Zone unlock
fix. `scripts/tests/122_ui_ml_source.lua` pins the schema, counts and the
B-Zone unlocks. `vangers::ui::LoadSourceMlDatasets` loads the same file with
toml11 at ActInt startup (scripting off included), validates every field and
replaces the active `ml_data_set` graph as one step; a bad file leaves the
previous graph active and logs `source ML datasets failed`. The `ui_hud` dump
records `ml_source=source` when the source-first data is active and
`ml_parity=ok`; the compiled comparison scaffolding is gone now that no compiled
ML block remains. The eight datasets currently live in one generated file; the
per-escave split is tracked as `ML-01` in
`docs/scripting/spec/ui-content-file-map.md` and is intentionally deferred.

## Phase 5 — remove the binary path (completed)

- `resource/iscreen/oftr.uib`/`oftr2.uib` are deleted; the native iScreen graph
  is built from `scripts/data/iscreen/oftr_{en,ru}.lua`.
- `vangers_ui_content_ir --emit-lua iscreen <source.scr> <output.lua>` parses the
  pinned `data/iscreen/oftr*.scr` sources from `9f37f69d^`; run it from a parse
  root that also contains `data/actint` headers and `resource/iscreen/fonts`.
  The text parser and
  `native_screen_loader.cpp`/`native_ui_stream.*` are compiled only into that
  development tool, never into the game.
- The `BINARY_SCRIPT` CMake option and `_BINARY_SCRIPT_` definition are removed.
- The `.gitignore` exception for `.uib` is removed.
- `content.toml` is empty; `ui_content_manifest` and `ui_screen_ownership` guard
  the empty list and the source-built `iscreen_runtime` graph.
- UI-14 is marked `[x]` in `docs/scripting/spec/checklist.md`, and the manual
  and `docs/scripting/ui.md` describe the generated data.

## Acceptance criteria

- `ui_content_manifest` passes with an empty resource list after Phase 5 (or
  is removed together with the manifest).
- No `.uib` file is required by a clean checkout or by any runtime artifact.
- All screens render without `native_*_loader.cpp`.
- Full CTest suite passes on Windows MSVC, Windows MSYS2, Linux and macOS.
- Save compatibility is unchanged.
- The Lua/TOML content can be edited without recompiling C++.

## Risks

- **ML timing**: dialogue animations are frame/timer sensitive; parity tests
  must cover events, not only static screens.
- **Native widget quirks**: palettes, scaling, `ScreenOffs`, AVI, focus,
  scrolling and press/hide timing must be reproduced exactly.
- **Localization**: EN/RU geometry (`x_ru`) and CP866 conversion must remain
  byte-identical.
- **Save/load state**: save screens depend on runtime slot state; use the
  existing headless save fixtures.
- **`fncMenu` conditions**: the layout names each function menu's native type,
  chrome assets and source rows, and validates every row the live menu
  exposes. Availability still depends on game state (for example the
  Parameters row is removed in network games), and a stale shipped `.uib` can
  omit a source row; regenerate the compiled resource before switching the
  drawing.
- **Artifact packaging**: no `.uib` files remain; CI checks that the generated
  iScreen TOML ships in the artifact and that the resource tree contains no
  compiled UI container.

## File map

| Area | Files |
| --- | --- |
| `.uib` reader | none in the game; `src/ui/native_ui_stream.cpp/.h` is dev-tool-only |
| `.uib` consumers | none in the game; `native_screen_loader.cpp`, `native_actint_loader.cpp` and `native_actint_screens.cpp` are dev-only `vangers_ui_content_ir` sources |
| entry points | `src/ui/iscreen_source.cpp`, `src/ui/acs_source_screens.cpp`, `src/actint/ascr_fnc.cpp` |
| generated data | `scripts/data/iscreen/`, `scripts/data/actint/`, `scripts/data/ml/` |
| build flag | removed; `BINARY_SCRIPT`/`_BINARY_SCRIPT_` no longer exist |
| manifest | `scripts/ui/content.toml` (empty guard) |
| manifest test | `tests/ui_content_manifest_test.cpp` |
| layouts | `scripts/ui/layouts/*.lua` |
| screens/actions | `scripts/ui/screens/*.lua`, `scripts/ui/state.lua`, `scripts/ui/flow.lua` |
| renderer | `src/ui/ui_renderer.cpp/.h` |
| UI tests | `tests/ui/*`, `tests/CMakeLists.txt` |
| gates | `tests/migration_gates.cmake` |

## First tasks

1. Keep the Phase 0 manifest and artifact checks green.
2. Pin the known-good source/parser baseline and build the baseline compiler.
3. Add `--emit-ir` and the duplicate/ownership report to the converter.
4. Convert the ACS pause/save data first; it is the smallest dataset and
   already has live pause goldens. Merge it into the existing `pause.lua`.
5. Add `ui_screen_ownership`, `ui_legacy_budget` and
   `ui_no_duplicate_definitions`.
6. Convert iScreen screens that already have layouts as patches, then the
   remaining iScreen screens.
7. Continue with HUD/inventory/shop/dialog widgets, then ActInt, then ML.
