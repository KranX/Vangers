# Removing the compiled `.uib` UI resources

Status: active migration plan (UI-14 / LEG-07)

Related documents:

- `docs/scripting/ui.md` — layout renderer, native widgets and known gaps
- `docs/scripting/spec/checklist.md` — UI-14, LEG-07, LEG-08
- `docs/scripting/spec/migration.md` — phase 6 (UI and legacy DSL)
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

The repository still contains eight compiled resources:

| File | Contents |
| --- | --- |
| `resource/iscreen/oftr.uib` | main menu, options, graphics, sound, controls, LAN/server/identification, credits, intro (EN) |
| `resource/iscreen/oftr2.uib` | the same, RU |
| `resource/actint/aci_low.uib` | ActInt 640x480: escave/shop/inventory/dialog/HUD/parameters/tutorial, item/mech/map tables, 8 ML datasets (EN) |
| `resource/actint/aci_low2.uib` | the same, RU |
| `resource/actint/aci_hi.uib` | ActInt 800x600 (EN) |
| `resource/actint/aci_hi2.uib` | ActInt 800x600 (RU) |
| `resource/actint/acs_low.uib` | pause and save screens (EN) |
| `resource/actint/acs_low2.uib` | pause and save screens (RU) |

`data/resource` also contains 88 tracked BMP/BMO/SVS/TXT assets that are
referenced by the layouts and native widgets. Those assets are not the target
of this plan; only the `.uib` container and the native widget graph are.

Screens already driven by layouts (but still binding native widgets through
`legacy_*`):

- main menu, options, graphics, sound, controls;
- credits and intro;
- load menu;
- escave chrome and escave shop chrome;
- pause;
- inventory;
- shop / shop ActInt;
- dialog / dialog ActInt;
- world message;
- surface HUD;
- multiplayer results;
- parameters panel.

Remaining native-only screens:

- LAN / Server / Identification;
- tutorial;
- in-game save screens (`ACS_SAVE_SCREEN0/1/2`);
- `fncMenu` chrome around the escave parameters/shop/dialog overlays;
- main-menu global decorations (logo, bug objects);
- parts of HUD/InfoPanel drawing that layouts only hydrate.

Current layout bindings that must reach zero:

| Binding | Count |
| --- | --- |
| `legacy_object` | 82 |
| `legacy_actint` | 42 |
| `legacy_actint_menu` | 14 |
| `legacy_acs` + `legacy_acs_object` | 26 |
| `legacy_actint_indicator` | 8 |
| `legacy_actint_panel_type` | 6 |
| `legacy_actint_button` | 5 |
| `legacy_actint_ibs`, `legacy_actint_matrix` | 4 |
| `legacy_actint_avi`, `prompt`, `quest_menu`, `counter`, `info_panel` | 5 |

## Strategy

Treat the migration as two layers:

1. **Content source**: replace `.uib` with Lua/TOML data.
2. **Renderer**: replace native widgets with layout-rendered widgets.

Layer 1 can land first. It removes the binary container and makes the data
reviewable, but keeps the native widget code. Layer 2 closes UI-14.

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

## Phase 1 — recover the generator and emit Lua/TOML

The `.uib` files were produced by the old screen compiler before commit
`9f37f69d` removed it. Do not reverse-engineer the binary stream first.

1. Create a dev-only worktree at `9f37f69d^`.
2. Build the old `vangers_iscreen_compiler` target.
3. Add an `--emit-toml` / `--emit-lua` backend to the compiler:
   - reuse the existing DSL parser (includes, macros, math, nesting);
   - write named records instead of `write_idata`/`write_pdata` tokens;
   - preserve object order, IDs, geometry, strings, palette paths and timings.
4. Generate the new content into `scripts/ui/content/` (or a similar
   migration directory).
5. Add a parity test:
   - load the `.uib` and the generated Lua/TOML into the same widget graph;
   - compare object IDs, order, geometry, text keys, asset paths and timings;
   - run the existing UI goldens.

The compiler is a development tool only. It must not be linked into the game
or shipped in runtime artifacts.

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

1. `escave_chrome` / `escave_shop_chrome` `legacy_object` buttons: move the
   location-specific geometry and bitmap paths into TOML and delete the native
   object copies.
2. Pause and save screens (`acs_low*`): replace `legacy_acs`/`legacy_acs_object`
   with layout widgets (`label`, `image`, `button`, `slider`, `list`) and add
   save-slot state to the Lua flow.
3. HUD/InfoPanel/indicator widgets: add layout kinds for indicators, matrices,
   counters, AVI, prompt and `fncMenu`; remove `legacy_actint_*` bindings.
4. Shop/inventory/dialog native drawing: move the remaining `legacy_actint`
   bindings to layout-rendered widgets while keeping the existing C++ drawing
   primitives where they are still needed.
5. LAN/Server/Identification: add layouts, actions and navigation.
6. Tutorial: add a layout and headless action tests.
7. Main-menu global decorations: move logo/bug objects to layout images or a
   small dedicated layout widget; remove the native `iScreenObject` copies.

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

## Phase 5 — remove the binary path

1. Delete `data/resource/**/*.uib`.
2. Delete `src/ui/native_ui_stream.*` and `src/ui/native_*_loader.cpp`.
3. Remove `_BINARY_SCRIPT_` and the `BINARY_SCRIPT` CMake option.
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
- **`fncMenu` conditions**: function-menu availability depends on game state;
  the Lua schema needs explicit conditions and validation.
- **Artifact packaging**: `.uib` must stay in artifacts until Phase 5; the
  manifest and CI checks are the guardrail.

## File map

| Area | Files |
| --- | --- |
| `.uib` reader | `src/ui/native_ui_stream.cpp/.h` |
| `.uib` consumers | `src/ui/native_screen_loader.cpp`, `native_actint_loader.cpp`, `native_actint_screens.cpp` |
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
2. Build the old compiler in a dev worktree and add the TOML/Lua emitter.
3. Generate and parity-test the `acs` pause/save data first; it is the
   smallest dataset and already has live pause goldens.
4. Move the `escave_chrome`/`escave_shop_chrome` `legacy_object` buttons to
   TOML.
5. Continue with HUD/inventory/shop/dialog widgets, then LAN/tutorial, then ML.
