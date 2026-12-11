# Removing the compiled `.uib` UI resources

Status: active migration plan (UI-14 / LEG-07)

Related documents:

- `docs/scripting/ui.md` — layout renderer, native widgets and known gaps
- `docs/scripting/spec/checklist.md` — UI-14, LEG-07, LEG-08
- `docs/scripting/spec/migration.md` — phase 6 (UI and legacy DSL)
- `docs/scripting/spec/ui-content-conversion-plan.md` — converting the legacy
  DSL sources into the existing layout/TOML/Lua content
- `docs/scripting/spec/ui-content-file-map.md` — old source files to new
  layouts/data, with migrated/partial/pending status and follow-up tasks
- `scripts/ui/content.toml` — the current list of remaining `.uib` files

## Goal

Make Lua/TOML the only authored source of UI content and behavior:

- no `*.uib` files;
- no `BIN_SCR_1_00` reader;
- no `native_*_loader.cpp` / `native_ui_stream.*`;
- no `_BINARY_SCRIPT_` / `BINARY_SCRIPT` build path;
- every screen and widget drawn through `LayoutUiRenderer`, with no
  `legacy_*` bindings left.

C++ keeps rendering, input, focus, scrolling, animation, AVI playback,
palettes, fonts, localization conversion, physics and asset IO. Lua/TOML owns
screen models, geometry, labels, actions, navigation, validation and content
tables.

## Current state

The repository contains two compiled resources:

| File | Contents |
| --- | --- |
| `resource/iscreen/oftr.uib` | main menu, options, graphics, sound, controls, LAN/server/identification, credits, intro (EN) |
| `resource/iscreen/oftr2.uib` | the same, RU |

The four ActInt containers (`aci_low.uib`, `aci_low2.uib`, `aci_hi.uib`,
`aci_hi2.uib`) are removed: the game builds the complete ActInt object graph
from the generated `scripts/data/actint` TOML files. `native_actint_loader.cpp`
is now compiled only into the dev-only `vangers_ui_content_ir` tool, where it
parses the legacy text sources; the game target does not link it.

The two `acs_low*.uib` pause/save containers are removed: the source-first
loader builds all five screens from the layout TOML at startup.

`data/resource` also contains 88 tracked BMP/BMO/SVS/TXT assets that are
referenced by the layouts and native widgets. Those assets are not the target
of this plan; only the `.uib` container and the native widget graph are.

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
  objects still own the call site, but the whole `fncMenu` graph is now rebuilt
  from generated source data and swapped in place before the layout pass, so
  their rows and geometry are source-first too.
- HUD/InfoPanel drawing: the `InfoPanel::redraw` body now lives in
  `ui/actint_panel_draw.cpp` and the renderer layer owns its pixels; the live
  native panels still supply the rows. The button, counter and indicator draw
  bodies live in `ui/actint_widget_draw.cpp` the same way.
- ActInt data blocks: every compiled ActInt table is now source-first. The
  `fncMenu` graph, the camera bitmap menus, the game/iScreen items, matrices,
  panels, counters, buttons, indicators, world data, BML/IBS surfaces, color
  schemes and the eight iScreen escave locations (`scripts/data/actint/locations/`)
  are rebuilt in place before ActInt init and report `*_source=source` plus
  `*_parity=ok`. The four ActInt `.uib` containers are removed; the native iScreen scene is still loaded from `oftr.uib`.
- ActInt item/mech parameters are source-first: `scripts/data/actint/parameters.lua`
  is generated from the legacy `item_prm.inc`/`mech_prm.inc` sources with
  `vangers_ui_content_ir --emit-lua prm actint/aci_low.scr scripts/data/actint/parameters.lua`,
  and `vangers::ui::LoadSourceActIntParameters` validates the fixed `pData` slots,
  validates and applies the source values at
  startup. `ui_hud` records `prm_source=source` and `prm_parity=ok`; the
  compiled `.uib` tables are removed.
- The ActInt `fncMenu` graph is source-first: the generated
  `scripts/data/actint/menus/{low,high}_{en,ru}.lua` covers all game `menuList`
  entries (the three surface menus and the Protractor, Mechanic Messiah, worlds
  and Boot Sector item submenus with their up-menu items and events), the two
  iScreen `i_menuList` menus (shop and quest/location) and the four menus
  attached to iScreen item prototypes. `vangers::ui::LoadSourceActIntMenus`
  builds the native `fncMenu` graph, compares it with the compiled menus and
  swaps the contents in place before the layout pass, so every existing pointer
  stays valid. `ui_hud` records `menu_source=source` and `menu_parity=ok`; the
  compiled menu blocks are removed.
- The camera bitmap menus are source-first: the generated
  `scripts/data/actint/bitmaps/{low,high}.lua` static `aciBitmapMenu` and
  `aciBitmapMenuItem` fields are compared and swapped in place before ActInt
  init; BML size/state data, loaded pixels, camera option states and the
  submenu owner stay runtime state. `ui_hud` records `bitmap_source=source` and
  `bitmap_parity=ok`; the compiled bitmap menu blocks are removed.
- The eight iScreen escave locations are source-first: the generated
  `scripts/data/actint/locations/{low,high}_{en,ru}.lua` fields (localized names,
  map/palette/screen/sound paths, exclusion lists, save screen and world ids,
  location index bytes, object-id maps and the gate/matrix shutter definitions)
  are compared and swapped in place before ActInt init; resolved object
  pointers, loaded shutter pixels and map data stay runtime state. `ui_hud`
  records `location_source=source` and `location_parity=ok`; the compiled
  location blocks are removed.
- The four HUD indicators (`IND_LOAD`, `IND_SPIRAL`, `IND_DVC`, `IND_NRG`) are
  source-first: `scripts/data/actint/hud_indicators/{low,high}_{en,ru}.lua` is
  generated from the pinned `main_l.inc`/`main_h.inc` sources with
  `vangers_ui_content_ir --emit-lua indicators <source.scr> <output.lua>`;
  `vangers::ui::LoadSourceActIntIndicators` compares and swaps the static
  `aIndData` fields in place before ActInt init. Values, colors and value
  pointers stay runtime state. `ui_hud` records `indicator_source=source` and
  `indicator_parity=ok`; the compiled indicator fields are removed.
- The inventory credits counter is source-first: the generated
  `scripts/data/actint/hud_counters/{low,high}_{en,ru}.lua` static
  `CounterPanel` fields are compared and swapped in place before ActInt init;
  values, value pointers and the IBS object stay runtime state. `ui_inventory`
  records `counter_source=source` and `counter_parity=ok`; the compiled counter
  fields are removed.
- The four top-level HUD buttons (`INT_BUTTON`, the two inventory pickup
  buttons and `INF_BUTTON`) are source-first: the generated
  `scripts/data/actint/hud_buttons/{low,high}_{en,ru}.lua` static `aButton`
  fields and BML frame headers are compared and swapped in place before ActInt
  init; frame buffers, scan keys and the pressed/animation counters stay
  runtime state. `ui_hud` and `ui_inventory` record `button_source=source` and
  `button_parity=ok`; the compiled button fields are removed.
- The three ActInt InfoPanels (inventory info, time and parameters) are
  source-first: the generated `scripts/data/actint/info_panels/{low,high}_{en,ru}.lua`
  static fields are compared and swapped in place before ActInt init; text
  rows, the BML/IBS objects and the iScreen owner stay runtime state. Hidden
  panels keep runtime geometry. `ui_hud` and `ui_inventory` record
  `panel_source=source` and `panel_parity=ok`; the compiled panel fields are removed.
- The game and iScreen `invMatrix` prototypes are source-first: the generated
  `scripts/data/actint/matrices/{low,high}_{en,ru}.lua` static fields and cell
  grids are compared and swapped in place before ActInt init; placed items,
  parameter data and live UVS pointers stay runtime state. `ui_hud` and
  `ui_inventory` record `matrix_source=source` and `matrix_parity=ok`; the
  compiled matrix fields are removed.
- The 78 game and 78 iScreen `invItem` prototypes are source-first: the
  generated `scripts/data/actint/items/{low,high}_{en,ru}.lua` static fields
  are compared and swapped in place before ActInt init; live item state, placed
  matrix items, parameter data, menu links, loaded frames and UVS pointers stay
  runtime state. `ui_hud` and `ui_inventory` record `item_source=source` and
  `item_parity=ok`; the compiled item fields are removed.
- The world map, map name table and world nodes are source-first: the generated
  `scripts/data/actint/world/{low,high}_{en,ru}.lua` static fields are compared
  and applied in place before ActInt init; runtime world ids, UVS ids, loaded
  shapes and the redraw buffer stay runtime state. `ui_hud` and `ui_inventory`
  record `world_source=source` and `world_parity=ok`; the compiled world data
  is removed.
- The BML/IBS surfaces and the two ActInt color schemes are source-first: the
  generated `scripts/data/actint/surfaces/{low,high}_{en,ru}.lua` static fields
  are compared and applied in place before ActInt init; loaded frames, XBM
  images, resolved background pointers and runtime geometry stay runtime state.
  `ui_hud` and `ui_inventory` record `surface_source=source` and
  `surface_parity=ok`; the compiled surface fields are removed.

The identification screens already use a layout-owned interactive row map
(`ui/layouts/identification`): the native iScreen keeps drawing and running the
text input/connect events, while the layout owns the CFG rows and named
actions. The multiplayer entry page uses the same pattern in
`ui/layouts/lan`: the native 800-offset page keeps drawing and running the
Join/Create/Port/Main Menu events, while the layout owns the invisible row hit
boxes and named actions. The join-server page uses `ui/layouts/server` for its
Back/LAN/Internet rows, with the localized Back geometry in `x_ru`/`y_ru`.
The rest of the network flow uses one row map per native page:
`server_create`, `server_search`, `server_isearch`, `server_searching`,
`server_player`, `server_failed`, `server_register`, `server_config_failed`,
`server_info`, `server_chat`, `server_select_game`, `server_hall_of_fame`,
`server_game_params`, `server_host` and `server_port`. The native iScreen keeps
drawing the pages and running the list/input/trigger/back/network events; the
layouts own the source rows, the language-specific Back/OK positions and the
named actions, and forward the click. `MainMenuRTO` drives them through the
`NativeMapPage` table. The compiled iScreen container is therefore
`runtime`-owned (`iscreen_runtime`) rather than a user-facing `server_flow`
screen.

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
`layout` (fully converted) or `runtime` (compiled resource still loaded by a
native subsystem). The conversion plan in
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
- `scripts/ui/content.toml` lists every remaining `.uib` file, its locale and
  resolution.
- `tests/ui_content_manifest_test.cpp` (`ui_content_manifest`) fails when:
  - a listed file is missing;
  - a `.uib` file exists under `data/resource` but is not listed;
  - a record has an unknown kind/locale or an empty path.
- Workflows verify that the uploaded artifact contains at least one `.uib`
  file.

This makes the dependency explicit and prevents “the game requires `.uib` but
the artifact does not contain it” regressions.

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
replaces the compiled `ml_data_set` blocks as one step; a bad file leaves the
compiled fallback active and logs `source ML datasets disabled`. The `ui_hud`
dump records `ml_source=source` when the source-first data is active and
`ml_parity=ok` after a field-by-field comparison with the compiled fallback that
was active before the replacement (commands are compared in execution order,
because the legacy B-Zone repair appends the two unlock commands at the end of
the list). The compiled fallback keeps `repair_bzone_speech_unlocks()` until the
`.uib` ML block is deleted. The eight datasets currently live in one generated
file; the per-escave split is tracked as `ML-01` in
`docs/scripting/spec/ui-content-file-map.md` and is intentionally deferred.

## Phase 5 — remove the binary path

1. Delete the remaining `resource/iscreen/oftr.uib`/`oftr2.uib` after the
   native iScreen pages are fully layout-driven.
2. Move the last legacy text parsing helpers out of the game build:
   `native_actint_loader.cpp` is already dev-tool-only, and
   `native_screen_loader.cpp`/`native_ui_stream.*` go away with the iScreen
   port.
3. Remove `_BINARY_SCRIPT_` and the `BINARY_SCRIPT` CMake option after the dev
   tool no longer needs the binary reader.
4. Delete the `.gitignore` exceptions for `.uib`.
5. Extend `tests/migration_gates.cmake` to reject:
   - `*.uib`;
   - `BIN_SCR`;
   - `_BINARY_SCRIPT_`;
   - `LoadNativeIScreen`, `LoadNativeActInt`, `LoadNativeAcsScreens`.
6. Mark UI-14 `[x]` in `docs/scripting/spec/checklist.md` and update the manual
   and `docs/scripting/ui.md`.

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
- **Artifact packaging**: the two iScreen `.uib` files must stay in artifacts
  until their pages are ported; the ActInt containers are already removed. The
  manifest and CI checks are the guardrail.

## File map

| Area | Files |
| --- | --- |
| `.uib` reader | `src/ui/native_ui_stream.cpp/.h` |
| `.uib` consumers | `src/ui/native_screen_loader.cpp` (game); `native_actint_loader.cpp`/`native_actint_screens.cpp` are dev-only `vangers_ui_content_ir` sources |
| entry points | `src/iscreen/iscr_fnc.cpp`, `src/actint/ascr_fnc.cpp` |
| build flag | `CMakeLists.txt`, `src/CMakeLists.txt` (`BINARY_SCRIPT`, `_BINARY_SCRIPT_`) |
| manifest | `scripts/ui/content.toml` |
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
