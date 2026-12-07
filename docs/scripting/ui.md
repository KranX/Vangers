# Layout UI renderer

The layout UI is the C++ widget path for Lua/TOML screens. It does **not**
replace the renderer: `ivMap` still draws the heightmap, the legacy heightmap
fonts still draw terrain text, and input/focus stay in C++.

## Enabling

```text
vangers --scripting=on --ui-renderer=on
```

`--ui-renderer` defaults to `on`, but the path only activates when live
scripting is in `on` mode and `vangers.ui.renderer` loaded successfully. If the
model fails to load, the main menu falls back to the legacy `iScreen` menu.
`--ui-renderer=off` (or `VANGERS_UI_RENDERER=off`) forces the legacy menu.

## Main menu

`scripts/ui/layouts/main_menu.lua` is the live screen model. It keeps the
original 800×600 coordinates and uses:

- `font = 1` — the original heightmap menu font;
- `terrain = 2`, `level = 150` — the original terrain-text colors;
- actions registered in `scripts/ui/screens/main_menu.lua`.

`LayoutUiRenderer` restores the heightmap with `put_map`, draws legacy global
objects, then draws each label/button with `i_terrPutStr`. That keeps the menu
visually identical to the old one while its geometry and named actions come
from TOML/Lua.

`Options screen II` and the save-slot list are also layout-driven
(`scripts/ui/layouts/options.lua`, `load_menu.lua`). The loader shows the real
`savegame/saveNN.dat` names in the original Loading-screen slots; selecting a
slot returns the `load` command with its number.

Screens that are not ported yet are opened through the legacy objects:

| Action | Legacy screen |
| --- | --- |
| `new_game` | `TextScreen00` |
| `multiplayer` | `Multiplayer screen` |
| `credits` | `Credits screen` |
| `options.graphics` | `Graphics screen` |
| `options.sound` | `Sound screen` |
| `options.controls` | `Controls screen` |

Returning to `Main Screen` re-enables the layout renderer. This handoff keeps
the original art and behavior until the corresponding layout is migrated.

## Modules and tests

- `scripts/ui/text.lua` — UI text catalog; missing keys fail instead of
  rendering blank labels.
- `scripts/ui/renderer.lua` — screen model, navigation, action validation and
  command mapping.
- `src/script/ui_model.{h,cpp}` — Lua model/action bridge used by C++.
- `src/ui/ui_renderer.{h,cpp}` — `LayoutUiRenderer` (pixels, focus, input).
- `tests/script_ui_renderer_test.cpp` — model/action/navigation.
- `scripts/tests/102_ui_renderer.lua` — Lua model, text and action contracts.

## Live harness (TEST-13)

```text
vangers -skipintro --scripting=on --ui-renderer=on \
  --ui-test=tests/ui/menu_scenario.txt
```

The scenario is line based:

- `wait <frames>` — render deterministic frames without input;
- `activate <action> [key=value ...]` — call `vangers.ui.renderer.activate`;
- `focus <delta>` — move the layout focus;
- `screenshot <path>` — save the 800×600 indexed screen buffer as BMP; `${OUT}`
  expands from `VANGERS_UI_TEST_OUT`;
- `dump <path>` — write the active screen, focus, list index, status and widget
  model;
- `quit`.

`tests/ui/run_ui_harness.ps1` stages the project `scripts` directory against
`vangers/bin`, runs the scenario and compares the main-menu/options BMPs with
`tests/ui/golden/*.png`. The `ui_harness` CTest is registered on Windows when
the runtime resource directory is present.

## Known gaps

- Only the main menu, options and save-slot list consume live layouts. Shop,
  inventory, escave, parameters, dialogs, results, graphics/sound/controls and
  the multiplayer/credits pages still use legacy `iScreen`/`actint` drawing.
- Selection animation is approximated by font scaling; the original
  smooth/rise/hide sequence is not driven by the layout yet.
- The layout text catalog is English-only. Russian needs `text_ru`, `lang()`
  selection, UTF-8→CP866 conversion and EN/RU centering checks (`UI-15`).
- The harness exercises named actions and the screen model; the OS mouse
  coordinate path (`Hover`/`HandleClick`) still needs target coverage.
- `UI-14`, `LEG-07` and `LEG-08` stay blocked until every screen is ported.
