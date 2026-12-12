# Converting the legacy UI scripts to TOML/Lua

Status: active migration plan (UI-14 / LEG-07)

Related documents:

- `docs/scripting/spec/ui-uib-removal-plan.md` — removing the binary `.uib`
  container and native loaders
- `docs/scripting/spec/ui-content-file-map.md` — old source files to new
  layouts/data, with migrated/partial/pending status and follow-up tasks
- `docs/scripting/spec/checklist.md` — UI-14, LEG-07, LEG-08
- `docs/scripting/ui.md` — layout renderer, native widgets and known gaps
- `scripts/ui/content.toml` - the empty guard against compiled UI content
- `scripts/ui/layouts/*.lua` — the canonical screen format

## Goal

Replace the three legacy UI DSLs (iScreen, ActInt, ACS) with TOML/Lua content
that the existing layout pipeline can load:

- the old `.scr`/`.inc` sources are converted once, from a known-good source
  and parser revision;
- the result is merged into the existing `scripts/ui/layouts` and shared data
  tables, not into a second parallel UI tree;
- every screen has exactly one owner (`layout` or `legacy`), never both;
- `legacy_*` bindings and `.uib` dependencies are removed screen by screen;
- C++ keeps rendering, input, focus, scrolling, animation, AVI, palettes,
  fonts, physics, network and save/load. TOML/Lua owns content, geometry,
  labels, assets, navigation, event/command declarations and validation.

## Non-goals

- No binary `.uib` dumping as the migration mechanism. `.uib` is only a parity
  oracle and a temporary runtime resource.
- No second screen schema next to `scripts/ui/layouts`.
- No reimplementation of C++ behaviour in Lua.
- No rewrite of gameplay systems that are outside the UI content boundary.

## Current state and the duplication risk

A significant part of the UI is already layout-driven:

- `scripts/ui/layouts/*.lua` defines main menu, options, graphics, sound,
  controls, credits, intro, load menu, escave chrome, pause, inventory, shop,
  dialog, world message, HUD, results and parameters;
- `scripts/ui/screens/*.lua` defines named actions and their validation;
- `scripts/ui/text.lua` is the text catalog;
- `scripts/ui/state.lua` and `scripts/ui/flow.lua` define transitions;
- `scripts/ui/renderer.lua` loads layouts and drives the screen stack.

None of those layouts uses `legacy_*` widgets any more. The native object graphs
are built from generated source data; the remaining native work is drawing and
behavior ownership, not content loading.

Current inventory (2026-12-10):

- 63 layout files in `scripts/ui/layouts`;
- 62 action modules in `scripts/ui/screens`;
- 348 text keys in `scripts/ui/text.lua` plus the pause/save catalog keys;
- all 63 layouts have no `legacy_*` bindings;
- 0 transitional layouts;
- 0 `legacy_*` occurrences;
- 0 legacy screens and 2 runtime records (`iscreen_runtime`, `tutorial`) in
  the ownership registry.

The escave chrome and shop chrome are layout-owned through explicit
`[[widgets.variants]]`: each of the 17 buttons carries its l0..l6 geometry,
bitmap path and palette levels, `LayoutUiRenderer::SetLocation` selects the
variant from `curLocData->ID`, and the native iScreen object still runs the
button events. The shop's mechos sign has variants only for l0/l2/l5; the
other locations omit the source object, so the widget is hidden.

The identification screens (both the single-player and multiplayer variants)
draw from `ui/layouts/identification`: the layout owns the title, labels and
prompt rows; the name/password inputs and color trigger use `native_text` to
read the live native string, while the native iScreen runs the text input,
color trigger and connect/back event lines. The layout starts from
`MainMenuRTO::Quant` when either native screen is current.

The multiplayer entry page ("Multiplayer screen") draws from
`ui/layouts/lan`: the layout owns the title and Join/Create/Port/Main Menu rows
(150/230/310/430), and each row names its native object in `native_object` so
the renderer reads the live height scale and smooth level. The page is the
800-offset iscreen, so the layout uses absolute canvas coordinates and the
renderer keeps `iScreenOffs` at 800 while the layout is active; clicks are
forwarded to the native screen, which keeps the row selection, press animation
and server/identification transitions. `MainMenuRTO::Quant` starts it through
`TickNativeMapLayoutUI` and stops it as soon as another native page becomes
current. The static `server_create`, `server_searching`, `server_failed`,
`server_config_failed` and `server_port` pages use the same binding and draw
their text from their layouts; the port input value uses `native_text`. The two
player-settings pages draw their titles/labels from
`server_player`/`server_player2`; the name input and color trigger use
`native_text` to read the live native string, the trigger uses `native_center`
for the native element X, and the second page keeps the small HD font. The host
configuration page (`server_register`) and all five game-parameter variants
(`server_game_params`, `server_game_params1`..`server_game_params4`) are
layout-drawn with the English `x`/`y` and localized `x_ru`/`y_ru` columns; their
inputs/triggers read `native_text` and the triggers use `native_center`. The
server-info, chat, select-game and Hall of Fame pages are layout-drawn too; the
Hall of Fame cells use `native_text` + `native_center` and keep the native
front-to-back order for the overlapping placeholder columns. The Internet host
page is layout-drawn with `native_text` values and `native_terrain` on the proxy
server/port rows. The LAN/Internet list pages are layout-drawn too: the five
server rows bind to `List00`..`List04` with `native_text` + `native_center`, so
the live `ServerStr0`..`ServerStr4` names update in place.

The join-server page ("Server screen") draws its title and Back/LAN/Internet
text from `ui/layouts/server`. It is the offset-0 page; Back is at 20,20 in the
English build and at 330,393 in the localized build, so the layout keeps the
English geometry and declares `x_ru`/`y_ru`. The native page still runs the
server-list search and INet-host transitions.

The pause screens are fully source-first: `pause.lua` is the 800x600 escave
overlay (`ACS_PAUSE_SCREEN2`) and `pause_game.lua` is the 640x480 in-game pause
(`ACS_PAUSE_SCREEN1`). Both declare the complete ACS object graph and C++ builds
the native objects from it; the compiled pause `.uib` screens are no longer
read. The three save screens (`ACS_SAVE_SCREEN0..2`) are also source-first:
`save.lua`, `save_scr01.lua` and `save_scr02.lua` carry the title, eight slot
fields and the OK/Cancel base objects with their frame sequences. The native
slot-name/input helpers and save-file IO stay in C++; the layout owns the
object graph. `ui/acs_source_screens.cpp` builds all five screens at startup,
so the compiled `acs_low*.uib` container and the `acs_runtime` ownership record
are gone.

Fully layout-owned today include main menu, options, graphics, sound,
controls, credits, intro, load menu, identification, lan, server, the complete
server search/create/config/info/chat flow, the global menu decorations,
escave, dialog, shop, parameters, settings, quests, results, both pause screens
and the three save screens.

Screens that still have no layout (native-only) are the remaining ActInt
overlays. The fixed function-menu chrome is already described by
`ui/layouts/hud` (`kind = "actint_menu"`: native menu type, `.bmo`/IBS assets,
visible rows and row labels) and validated against the live menus, but ActInt
still draws it. The ActInt tutorial prompt texts and the complete ActInt object
graph are source-first through the generated `scripts/data/actint` TOML files;
the compiled ActInt containers are removed. These screens get new layout files;
they must not get a second `content/<screen>.toml`.

That creates a real duplication risk:

| Risk | Example |
| --- | --- |
| Two screen definitions | `ui/layouts/main_menu.lua` and a new `ui/content/main_menu.toml` both describe the main menu |
| Two text catalogs | `ui/text.lua` and a generated `strings.toml` with the same keys |
| Two item/mech tables | old `.uib` data copied into TOML while C++ still uses its own table |
| `legacy_*` creep | a layout starts using both native widgets and newly generated widgets for the same element |

The conversion must not produce a second content system. The existing layout
files are the target format. The old DSL is a **source** and a **parity
oracle**, not a new runtime format.

## Core principles

1. **One owner per screen.** A logical screen is either `legacy` (native
   widgets from `.uib`), `transitional` (layout exists but still uses
   `legacy_*`), or `layout` (no `legacy_*`). Exactly one state at a time.
2. **One definition per entity.** Text keys, assets, item/mech/map entries,
   ML datasets and templates live in one canonical table and are referenced by
   ID. The converter never copies the same definition into several screens.
3. **Convert semantics, not text.** Parse the old DSL into the object graph,
   then emit layout/data records. `#include`, `#define` and `$macros` do not
   survive into the final content.
4. **No new `legacy_*`.** Existing bindings are removed as screens are ported.
   A budget test makes the count go down only.
5. **C++ executes, content declares.** Commands, conditions, rendering and
   game state stay in C++; TOML/Lua supplies named commands, arguments,
   predicates and content.
6. **Parity before deletion.** A `.uib` file or a `legacy_*` binding is
   removed only after graph parity and render goldens pass.

## Recorded decisions

- Use the legacy sources and parser from the revision where they still
  compiled cleanly. Do not bend the current parser or current `.inc` files to
  reproduce `.uib`.
- Apply later edits (including the B-Zone ML fix and any data changes) after
  the main conversion, as a separate step. Parser-only changes are not ported.
- Do not dump the binary `.uib` stream. Parse the old scripts and emit content
  from their object graph. The `.uib` is a generated porting artifact, not a
  content source or a parity target.
- The old `.scr`/`.inc` sources are the source of truth. They are unchanged
  from upstream; the porting-period `.uib` may differ and must not be used to
  correct the content.
- Convert the scripts themselves to TOML/Lua; do not just rename the binary
  container.
- Includes are a source-time mechanism. The final content must not repeat the
  same definition because of an include.
- The existing `scripts/ui/layouts` are the target. The old DSL does not get a
  parallel content tree.
- Ownership, deduplication and legacy budgets are enforced by tests, not by
  convention.

## Implementation status

- Done: `scripts/ui/content.toml` and the artifact checks.
- Done: `scripts/ui/ownership.toml` with one record per logical screen
  (`layout`, `transitional`, `legacy`, `runtime`, `panel`, `flow`).
- Done: `scripts/ui/legacy_budget.toml` with the current maxima
  (`0` legacy bindings, `0` transitional screens, `0` legacy screens).
- Done: the ActInt tutorial prompt texts come from
  `ui/panels/tutorial_prompts` and the shared text catalog when scripting is
  on; the compiled ActInt strings stay as the scripting-off fallback and the
  container remains `runtime`-owned for the other native overlays.
- Done: `ui_screen_ownership`, `ui_legacy_budget` and
  `ui_no_duplicate_definitions` in `tests/ui_content_guard_test.cpp`.
- Done: development-only `vangers_ui_content_ir --emit-ir acs <source> <json>`
  walks the old ACS object graph and emits the source IDs, geometry, resources,
  text, colors, events and commands.
- Done: `script_ui_acs_parity` compares the EN/RU layout models for all five
  ACS screens against a compact fixture generated from that IR.
- Done: the pause screens are source-first. `scripts/ui/layouts/pause.lua`
  (`ACS_PAUSE_SCREEN2`) and `pause_game.lua` (`ACS_PAUSE_SCREEN1`) carry the
  complete ACS object graph; `BuildAcsScreen` constructs the native objects and
  the `ui_escave_pause`/`ui_game_pause` goldens pass. `legacy_acs` is removed.
- Done: the runtime `--scripting=off` fallback reads the same pause/save TOML
  with `ui/layout_source.cpp` (toml11) and routes the C++ pause/save actions
  without Lua. `script_ui_acs_parity` compares the Lua and C++ models for all
  five screens in EN/RU, and `ui/acs_source_screens.cpp` builds the startup
  dispatcher from the same sources. The compiled `acs_low*.uib` files are
  removed.
- Done: `save.lua`/`save_scr01.lua`/`save_scr02.lua` carry the complete
  `ACS_SAVE_SCREEN0..2` object graph; `StartSave`/`QuantSave` reuse the native
  slot-name/input/save helpers, and `ui_save` covers the initial frame, edited
  name, save and cancel paths.
- Done: the ActInt item/mech parameter tables are source-first.
  `vangers_ui_content_ir --emit-lua prm actint/aci_low.scr
  scripts/data/actint/parameters.lua` emits the 16 items and 24 matrix types
  from `item_prm.inc`/`mech_prm.inc`; `LoadSourceActIntParameters` validates,
  compares and applies the fixed `pData` slots, and `ui_hud` reports
  `prm_source=source` plus `prm_parity=ok`.
- Done: the whole ActInt `fncMenu` graph is source-first.
  `scripts/data/actint/menus/{low,high}_{en,ru}.lua` is generated from the
  pinned `main_l.inc`/`main_h.inc`, `actint.inc` and `aci_iscr.inc` sources with
  `vangers_ui_content_ir --emit-lua menus`; it covers the seven game `menuList`
  entries (three surface menus and the Protractor, Mechanic Messiah, worlds and
  Boot Sector item submenus with their up-menu items and events), the two iScreen
  `i_menuList` menus (shop and quest/location) and the four menus attached to
  iScreen item prototypes. `LoadSourceActIntMenus` builds the native menu graph,
  compares it with the compiled menus and swaps the contents in place before the
  layout pass. `ui_hud` reports `menu_source=source` plus `menu_parity=ok`.
- Done: the camera bitmap menus are source-first. The generated
  `scripts/data/actint/bitmaps/{low,high}.lua` static `aciBitmapMenu` and
  `aciBitmapMenuItem` fields (id, size, active time, flags, source position and
  BML name) are compared and swapped in place before ActInt init; BML
  size/state data, loaded pixels, camera option states and the submenu owner
  stay runtime state. `ui_hud` reports `bitmap_source=source` plus
  `bitmap_parity=ok`.
- Done: the eight iScreen escave locations are source-first. The generated
  `scripts/data/actint/locations/{low,high}_{en,ru}.lua` static fields
  (localized names, map/palette/screen/sound paths, exclusion lists, save screen
  and world ids, location index bytes, object-id maps and gate/matrix shutter
  definitions) are compared and swapped in place before ActInt init; resolved
  object pointers, loaded shutter pixels and map data stay runtime state.
  `ui_hud` reports `location_source=source` plus `location_parity=ok`.
- Done: the four HUD indicators are source-first. The generated
  `scripts/data/actint/hud_indicators/{low,high}_{en,ru}.lua` static fields are
  compared and swapped in place before ActInt init; values/colors/value pointers
  stay runtime state. `ui_hud` reports `indicator_source=source` plus
  `indicator_parity=ok`.
- Done: the inventory and iScreen credits counters are source-first. The generated
  `scripts/data/actint/hud_counters/{low,high}_{en,ru}.lua` static fields are
  compared and swapped in place before ActInt init; values/value pointers and
  the IBS object stay runtime state. `ui_inventory` reports
  `counter_source=source` plus `counter_parity=ok`.
- Done: the four top-level HUD buttons are source-first. The generated
  `scripts/data/actint/hud_buttons/{low,high}_{en,ru}.lua` static `aButton`
  fields and BML frame headers are compared and swapped in place before ActInt
  init; frame buffers, scan keys and the pressed/animation counters stay
  runtime state. `ui_hud` and `ui_inventory` report `button_source=source` plus
  `button_parity=ok`.
- Done: the seven ActInt InfoPanels (main HUD, inventory info, time, parameters
  and the iScreen main, answer and shop time/price panels) are source-first. The
  generated `scripts/data/actint/info_panels/{low,high}_{en,ru}.lua` static
  fields are compared and swapped in place before ActInt init; text rows, the
  BML/IBS objects and the iScreen owner stay runtime state. Hidden panels keep
  runtime geometry. `ui_hud` and `ui_inventory` report `panel_source=source` plus
  `panel_parity=ok`.
- Done: the game and iScreen `invMatrix` prototypes are source-first. The
  generated `scripts/data/actint/matrices/{low,high}_{en,ru}.lua` static fields
  and cell grids are compared and swapped in place before ActInt init; placed
  items, parameter data and live UVS pointers stay runtime state. `ui_hud` and
  `ui_inventory` report `matrix_source=source` plus `matrix_parity=ok`.
- Done: the 78 game and 78 iScreen `invItem` prototypes are source-first. The
  generated `scripts/data/actint/items/{low,high}_{en,ru}.lua` static fields are
  compared and swapped in place before ActInt init; live item state, placed
  matrix items, parameter data, menu links, loaded frames and UVS pointers stay
  runtime state. `ui_hud` and `ui_inventory` report `item_source=source` plus
  `item_parity=ok`.
- Done: the world map, map name table and world nodes are source-first. The
  generated `scripts/data/actint/world/{low,high}_{en,ru}.lua` static fields are
  compared and applied in place before ActInt init; runtime world ids, UVS ids,
  loaded shapes and the redraw buffer stay runtime state. `ui_hud` and
  `ui_inventory` report `world_source=source` plus `world_parity=ok`.
- Done: the BML/IBS surfaces and the two ActInt color schemes are source-first.
  The generated `scripts/data/actint/surfaces/{low,high}_{en,ru}.lua` static
  fields are compared and applied in place before ActInt init; loaded frames,
  XBM images, resolved background pointers and runtime geometry stay runtime
  state. `ui_hud` and `ui_inventory` report `surface_source=source` plus
  `surface_parity=ok`.
- Done: the game builds the complete ActInt object graph from the generated
  `scripts/data/actint` TOML files; the four ActInt `.uib` containers are
  removed and `native_actint_loader.cpp` is compiled only into the dev-only
  `vangers_ui_content_ir` tool.
- Done: the native iScreen graph is generated into
  `scripts/data/iscreen/oftr_{en,ru}.lua` and built by `LoadSourceIScreen`;
  `oftr.uib`/`oftr2.uib` are removed and `native_screen_loader.cpp` /
  `native_ui_stream.cpp` are dev-tool-only. `scripts/ui/content.toml` is empty.
- Next: retire the remaining native widget drawing code; it no longer blocks
  `.uib` or content loading.
- Deferred: split the single generated ML source
  (`scripts/data/ml/escaves.lua`) into per-escave files (`ML-01` in
  `ui-content-file-map.md`); keep the current file until that task starts.

## Baseline: known-good sources and parser

The old scripts are the source of truth. `source/master` and `9f37f69d^` have
no diff for `items.inc`, `vkeys.inc` or `actint.inc`; the Lua port did not
change their content. The current `.uib` files were generated during the port
and are **not** authoritative: they may differ from the scripts for any
reason.

iScreen and ACS happen to match a fresh compile of the scripts byte for byte.
That is a useful pipeline sanity check, not the definition of truth. ActInt
does not match:

- `mode_key` is `0x3A` in the source but `0x70` in the `.uib`;
- paths are lower-case forward-slash in the source but upper-case
  backslash in the `.uib`;
- the `.uib` preserves `CRLF` inside multi-line strings.

These are porting artifacts. The converted content must use the script values,
not the `.uib` values. See
[`ui-content-baseline.md`](ui-content-baseline.md#actint-the-old-scripts-are-the-source-of-truth).

The baseline must be pinned before conversion:

| Dialect | Baseline source | Baseline parser | Verification |
| --- | --- | --- | --- |
| iScreen | `9f37f69d^` (`47c0c555`) | `9f37f69d^` | old parser object graph; `.uib` byte match is a sanity check |
| ACS | `9f37f69d^` (`47c0c555`) | `9f37f69d^` | old parser object graph; `.uib` byte match is a sanity check |
| ActInt | `source/master` / `9f37f69d^` (unchanged by porting) | `9f37f69d^` plus a dev-only quote-aware preprocess | old parser object graph; `.uib` is a porting artifact, not a parity target |

Rules:

- The old `.scr`/`.inc` sources are the content source of truth. `.uib` is a
  generated runtime artifact from the porting period and must never be used to
  derive or correct content.
- Do not normalise line endings before compiling. Reproduce the original
  environment (CRLF/CP936/CP866 as applicable).
- Keep quoted strings in one token; the dev preprocess must preserve the
  authored text. Do not copy the `.uib` byte representation.
- Pin the exact commits in `docs/scripting/spec/ui-content-baseline.md`.
- The compiler and parser are development tools only. They are not linked
  into the game or shipped in runtime artifacts.
- Do not claim ActInt parity against `.uib`. Verify against the old parser
  object graph and keep the `.uib` only as a temporary runtime fallback.

### Post-freeze changes

After the baseline is pinned, list every commit that touched UI data or UI
parser sources after it:

```text
git log --oneline <baseline>..9f37f69d^ -- data/iscreen data/actint src/iscreen src/actint
```

Classify each change:

| Change | Action |
| --- | --- |
| Text, geometry, item/mech/map tables, ML data | Port to the new TOML/Lua content after the main conversion |
| Parser, tokenizer, line endings, include handling | Do not port; the new loader replaces the parser |
| Gameplay or C++ behaviour | Keep in C++; do not duplicate in Lua |
| B-Zone `ml_data6.inc` speech unlock fix | Port to `scripts/data/ml/escaves.lua` (generated ML datasets); remove the runtime `repair_bzone_speech_unlocks()` workaround once the source-first loader replaces the `.uib` block |

The post-freeze list is part of the plan. The main conversion uses the frozen
baseline, then the data fixes are applied on top with regression tests.

## Conversion pipeline

### 1. Semantic extraction

Add a development-only mode to the baseline compiler/parser:

```text
--emit-ir <source.scr> <output.toml|json>
```

It walks the already-built object graph after a successful parse:

- iScreen: `iScrDisp`;
- ActInt: `aScrDisp` and `aciML_D`;
- ACS: the pause/save object model.

The IR contains:

- screens, objects, elements, events, commands;
- resolved values after includes, macros and math;
- strings, asset paths, palettes, fonts, timings;
- ML datasets: events, channels, timers, speech keys, lock/unlock sequences;
- item/mech/map tables;
- provenance: source file, line and macro, for review.

The IR is a working artefact. It is not committed as a second screen format.

### 2. Normalisation and deduplication

The converter builds a symbol table from the IR:

- keys and scancodes → `scripts/ui/keys.toml` (or the existing key table);
- text → the existing `scripts/ui/text.lua` catalog;
- assets → one asset table, referenced by ID;
- item/mech/map data → one entry per entity, referenced by ID;
- ML datasets → one entry per dataset, referenced by ID;
- repeated object fragments → a template in `scripts/ui/templates`;
- screens → a layout module or a patch to an existing layout.

Deduplication rules:

- identical text keys are merged, not copied per screen;
- identical asset paths are stored once;
- macro fragments used with parameters become one template plus instances;
- macro fragments used without parameters become one shared definition plus
  references;
- a template instance keeps a unique ID and its overrides;
- the final content has no `#include`, `#define` or `$macro` syntax.

### 3. Merge into the existing layout system

This is the key rule against duplication.

For every logical screen:

1. If a `scripts/ui/layouts/<screen>.lua` already exists:
   - compare the old object graph with the layout model;
   - produce a **patch/diff** for the existing layout, not a new file;
   - fill only missing geometry, labels, assets, actions and events;
   - replace `legacy_*` widgets with layout-native widgets when the renderer
     supports them;
   - keep the old binding only until graph parity and goldens pass.
2. If no layout exists:
   - create `scripts/ui/layouts/<screen>.lua` in the existing schema;
   - add a matching `scripts/ui/screens/<screen>.lua` action definition;
   - add text keys to the existing catalog.
3. If the screen is native-only (LAN, tutorial, save slots):
   - create a layout and a transitional native binding only if the renderer
     cannot draw it yet;
   - mark it `transitional` in the ownership registry;
   - remove the binding in the same series that adds a native widget kind.

The converter output is therefore:

- a layout patch for migrated screens;
- a new layout for unmigrated screens;
- shared data tables;
- a report of fields already present, fields missing and fields that would be
  duplicated.

The report is reviewed before anything is committed.

### 4. Ownership registry

Add `scripts/ui/ownership.toml` (or extend `scripts/ui/content.toml`) with one
record per logical screen:

```toml
version = 1

[[screens]]
id = "main_menu"
owner = "layout"          # legacy | runtime | transitional | layout
layout = "ui/layouts/main_menu"
legacy_resource = ""
status = "migrated"

[[screens]]
id = "server_info"
owner = "layout"
layout = "ui/layouts/server_info"
legacy_resource = ""
status = "migrated"

[[screens]]
id = "iscreen_runtime"
owner = "runtime"
layout = ""
legacy_resource = "iscreen_en"
status = "runtime"
```

Rules enforced by tests:

- every logical screen has exactly one record;
- `owner = "layout"` has a layout and no `legacy_*` widgets;
- `owner = "legacy"` has a `legacy_resource` and no layout;
- `owner = "runtime"` has no layout or user-facing screen and either names a
  compiled resource or builds a source-first native compatibility graph;
- `owner = "transitional"` has both, is explicitly listed, and its count only
  decreases;
- a `.uib` resource is listed only while at least one of its screens is
  `legacy`, `runtime` or `transitional`;
- no screen is defined by both a layout and a generated content file.

`ui_content_manifest` continues to validate the `.uib` file list.
`ui_screen_ownership` validates the logical screen list.
`ui_legacy_budget` fails when the number of `legacy_*` bindings or transitional
screens grows above the recorded budget.

### 5. Content schema

The existing layout schema stays canonical. `scripts/ui/layouts/*.lua` are Lua
modules returning TOML strings; `layout.lua` parses and validates them.

Shared content lives next to it:

```text
scripts/ui/
  layouts/          # existing canonical screen format
  screens/          # existing named actions
  text.lua          # canonical text catalog
  state.lua         # transitions
  renderer.lua      # layout loader
  keys.toml         # shared key table (if not already in data/)
  data/
    items.toml
    mechs.toml
    maps.toml
  ml/
    bzone.toml
    ...
  templates/
    buttons.toml
    objects.toml
```

TOML is used for static data and screen records. Lua is used only for:

- computed values that depend on runtime state;
- conditions that cannot be expressed declaratively;
- templates that need parameterisation beyond TOML merging;
- validation and migration hooks.

A static screen must load without Lua beyond the existing `layout.lua` and
`text.lua` modules.

### 6. C++ / TOML / Lua boundary

| Layer | Responsibility |
| --- | --- |
| C++ | rendering, layout, hit-testing, focus, scrolling, animation, AVI, palettes, fonts, text encoding, input |
| C++ | game state: credits, inventory, slots, network, save/load, ML playback |
| C++ | command executor: `scale_obj`, `move2screen`, `lock_obj`, `play_avi`, `send2actint`, `ml_event`, … |
| TOML | screens, geometry, assets, text references, event and command sequences, item/mech/map/ML tables |
| Lua | content composition, computed values, predicates, validation, quest hooks |

Rules:

1. One owner per behaviour. A command is either a C++ executor or a Lua
   function, never both.
2. C++ does not hardcode content: labels, geometry and lists come from
   TOML/Lua.
3. Lua does not draw and does not receive raw C++ pointers. It returns a model,
   a command or a boolean through a bounded API.
4. Parser logic from the old DSL (`fncMenu`, `invMatrix`, slot tables, ML
   loading) moves to the new C++ `UiContentLoader`, not to Lua.
5. Conditions use a declarative predicate table where possible:
   `when = { selected = true, credits_gte = 100 }`.
   Complex conditions use a named Lua predicate that calls `ui.*`/`game.*`
   and returns a boolean.
6. A schema validation test rejects unknown commands, predicates and
   references at load time.
7. A boundary test rejects direct game-state access from Lua content outside
   the approved API.

Examples:

- **Button press:** TOML `{ kind = "scale_obj", target = "play", value = 128,
  time = 10 }`; C++ `UiCommandExecutor` applies the scale.
- **Save screen:** TOML declares slots, labels and buttons; C++ owns file IO
  and slot state.
- **LAN screen:** TOML declares layout and labels; C++ owns network state and
  actions.
- **ML dialog:** TOML declares the dataset, events, channels and timers; C++
  plays animation/audio; Lua holds quest conditions and unlock hooks.
- **HUD:** TOML declares widgets and bindings (`player.credits`); C++ updates
  and draws them.
- **Inventory:** TOML references `data/items.toml`; C++ owns inventory state
  and item actions.

### 7. Conversion order

1. ACS pause/save (smallest, already has live pause goldens).
2. iScreen main menu, options, graphics, sound, controls.
3. iScreen server flow; the search/create/config/info/chat pages are mapped
   through `ui/layouts/server_*`, and the identification, multiplayer entry
   and join-server pages through `ui/layouts/identification`, `ui/layouts/lan`
   and `ui/layouts/server`.
4. ActInt parameters, HUD; the tutorial prompt texts are already migrated
   through `ui/panels/tutorial_prompts`.
5. ActInt escave, shop, inventory, dialog.
6. ActInt item/mech/map tables.
7. ML datasets.
8. Remaining native-only screens and ActInt chrome.

For each step:

- merge into the existing layout or create one;
- add shared data only if absent;
- remove the corresponding `legacy_*` binding;
- keep the `.uib` resource until all its screens are migrated;
- run graph parity, EN/RU goldens and the UI harness.

### 8. Parity and runtime loader

- `UiContentLoader` builds the same widget graph from layouts/data as the old
  parser builds from `.scr`.
- The old `.scr`/`.inc` object graph is the primary parity target. The `.uib`
  files are generated porting artifacts and are not a source of truth.
- Tests:
  - **source graph parity** for every screen: old parser graph vs new layout
    model, comparing IDs, order, geometry, text keys, asset paths, events,
    commands and timings;
  - **token parity** for iScreen/ACS only: baseline compiler output equals the
    decompressed `.uib` token stream; this is a pipeline sanity check, not the
    definition of truth;
  - **render parity**: EN/RU goldens at 800x600 and 1280x720; the expected
    behaviour is the one defined by the old scripts;
  - **ML parity**: events, channels, timers and speech keys;
  - **ownership parity**: every screen has one owner and no duplicate
    definitions.
- Do not require `.uib` byte parity for ActInt. The current ActInt `.uib` was
  generated during the port and may contain different key codes, paths or
  string encodings; the converted content must follow the scripts.
- Runtime switch:
  ```text
  --ui-content=uib|lua
  VANGERS_UI_CONTENT=uib|lua
  ```
  Default stays `uib` until all screens pass. Then default becomes `lua`, and
  `.uib` remains a temporary fallback for one release cycle.
- The old parser and compiler are not part of the runtime.

### 9. Post-freeze data changes

After the baseline conversion:

1. Apply each classified data change to the new content.
2. Do not port parser/line-ending changes.
3. Port text, geometry, item/mech/map and ML fixes.
4. For B-Zone, the corrected speech unlocks are part of the generated
   `scripts/data/ml/escaves.lua`; remove `repair_bzone_speech_unlocks()` once
   the source-first ML loader and its parity test pass.
5. Add a regression test for every ported fix.
6. Keep `docs/scripting/spec/ui-content-baseline.md` up to date with commit,
   file, change type and status.

### 10. Removing the old path

A `.uib` file is removed only when all screens it contains are owned by
layouts and the graph/render parity is green. Then:

1. Delete the `.uib` file and its `scripts/ui/content.toml` record.
2. Delete the corresponding `legacy_*` bindings.
3. Delete `native_ui_stream.*` and `native_*_loader.cpp` when no `.uib`
   remains.
4. Remove `_BINARY_SCRIPT_` and the `BINARY_SCRIPT` CMake option.
5. Remove the old parser/compiler sources from the game build; keep them only
   in the dev conversion tool or history.
6. Extend `tests/migration_gates.cmake` to reject `*.uib`, `BIN_SCR`,
   `_BINARY_SCRIPT_` and `LoadNative*`.
7. Mark UI-14 `[x]`, update `docs/scripting/ui.md` and the manual.

## Acceptance criteria

- Every logical screen has one owner and is defined once.
- No new `legacy_*` bindings; the legacy budget only decreases.
- `scripts/ui/text.lua` is the only text catalog; no duplicate keys.
- Item/mech/map/ML data has one canonical table.
- All eight `.uib` resources have a converted layout/data equivalent.
- Graph parity and render goldens pass for EN/RU.
- ML event/timer parity passes.
- `ui_content_manifest`, `ui_screen_ownership`, `ui_legacy_budget`,
  `ui_no_duplicate_definitions` and `ui_content_parity` pass.
- A clean checkout builds and runs without the old compiler.
- Runtime artifacts no longer require `.uib`.

## Risks

- **Duplication** — the main risk. Mitigation: single-owner registry, merge
  patches instead of parallel files, shared data tables, duplicate tests.
- **Baseline ambiguity** — ActInt porting artifacts. Mitigation: use the old
  `.scr`/`.inc` files as the source of truth, pin the commits, verify against
  the old parser object graph, and never use `.uib` as a content oracle.
- **`legacy_*` creep** — budget test and review rule: no new bindings.
- **Text/data duplication** — one canonical catalog/table; the converter
  reports duplicates.
- **C++/Lua boundary leakage** — ownership rules and a boundary test.
- **ML timing** — frame/event/timer parity and dedicated fixtures.
- **Localisation** — EN/RU separated at the catalog level, CP866 conversion
  covered by goldens.
- **Save/load state** — existing headless save fixtures.

## First tasks

1. Pin the baseline in `docs/scripting/spec/ui-content-baseline.md`.
2. Build the baseline compiler and verify all eight `.uib` token streams.
3. Add `--emit-ir` and a duplicate/ownership report to the converter.
4. Convert ACS pause/save first; merge into the existing `pause.lua`.
5. Add `ui_screen_ownership`, `ui_legacy_budget` and
   `ui_no_duplicate_definitions`.
6. Convert iScreen screens that already have layouts as patches, then the
   remaining iScreen screens.
7. Convert ActInt and ML datasets.
8. Apply post-freeze data changes.
9. Remove `.uib`, native loaders and the old parser.
