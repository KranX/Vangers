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
from TOML/Lua. Selectable buttons rest at the legacy `I_UNSELECT_SCALE` (-255)
and animate to 256 over seven frames when focused, matching the old
`low_obj`/`rise_obj` height-scale change; labels always stay at full height.

`Options screen II`, the graphics options and the save-slot list are also
layout-driven (`scripts/ui/layouts/options.lua`, `graphics.lua`,
`load_menu.lua`). Graphics keeps the legacy text rows and toggles the same
option table entries: tutorial prompts, resolution, 20/60 FPS, deformable
landscape, terrain keeping and fullscreen. The loader shows the real
`savegame/saveNN.dat` names in the original nine Loading-screen slots
(`Slot00`..`Slot08`); selecting a slot returns the `load` command with its
number.

Screens that are not ported yet are opened through the legacy objects:

| Action | Legacy screen |
| --- | --- |
| `new_game` | `TextScreen00` |
| `multiplayer` | `Multiplayer screen` |
| `credits` | `Credits screen` |
| `options.sound` | `Sound screen` |
| `options.controls` | `Controls screen` |

Returning to `Main Screen` re-enables the layout renderer. This handoff keeps
the original art and behavior until the corresponding layout is migrated.

## Text and language

- `scripts/ui/text.lua` — UI text catalog with `en` and `ru` tables; missing
  keys fail instead of rendering blank labels.
- `renderer.set_language(code)` switches the shared catalog in place and drops
  cached screen models, so the next screen resolves labels again. Unknown codes
  fall back to English.
- `renderer.text(key)` resolves one catalog key for labels generated in C++,
  such as the save-slot placeholders ("Empty slot"/"Unnamed save").
- `LayoutUiRenderer::Start` selects `ru` when `lang() == RUSSIAN` and `en`
  otherwise. The same selection runs again when the menu is re-entered, so a
  language change made in the legacy options page is picked up.
- Catalogs are authored as UTF-8. `LayoutUiRenderer` converts catalog labels to
  the legacy CP866 single-byte encoding once per screen load; `iStrLen` and
  `i_terrPutStr` then measure and draw the original terrain font correctly.
  Save-slot names come from the CP866 `.dat` files and are not converted again.

## Modules and tests

- `scripts/ui/renderer.lua` — screen model, navigation, language selection,
  action validation and command mapping.
- `src/script/ui_model.{h,cpp}` — Lua model/action/language bridge used by C++.
- `src/ui/ui_renderer.{h,cpp}` — `LayoutUiRenderer` (pixels, focus, input,
  UTF-8→CP866 label conversion).
- `tests/script_ui_renderer_test.cpp` — model/action/navigation plus the
  English/Russian catalog switch.
- `scripts/tests/102_ui_renderer.lua` — Lua model, text, language and action
  contracts, including EN/RU key parity.

## Live harness (TEST-13)

```text
vangers -skipintro --scripting=on --ui-renderer=on \
  --ui-test=tests/ui/menu_scenario.txt
```

The scenario is line based:

- `wait <frames>` — render deterministic frames without input;
- `activate <action> [key=value ...]` — call `vangers.ui.renderer.activate`;
- `focus <delta>` — move the layout focus;
- `hover <x> <y>` / `click <x> <y>` — drive the same `Hover`/`HandleClick`
  path as OS input using 800×600 layout coordinates;
- `key up|down|enter|space|escape` — drive `HandleKey`;
- `screenshot <path>` — save the 800×600 indexed screen buffer as BMP; `${OUT}`
  expands from `VANGERS_UI_TEST_OUT`;
- `dump <path>` — write the active screen, focus, list index, status, pending
  command and widget model;
- `quit`.

`tests/ui/run_ui_harness.ps1` stages the project `scripts` directory and a
deterministic `savegame` fixture against `vangers/bin`, runs the scenario in
English and Russian (`-russian`), and compares the main-menu/options/load-menu
BMPs with `tests/ui/golden/*.png` and `tests/ui/golden/*_ru.png`. The fixture
contains ASCII and CP866 save names so the slot list, the localized
empty-slot label and the nine-slot layout stay deterministic. Pass
`-Language en|ru|both` to limit the run and `-UpdateGolden` to refresh the
references. The `ui_harness` CTest is registered on Windows when the runtime
resource directory is present.

## Known gaps

- Only the main menu, options, graphics and save-slot list consume live
  layouts. Shop, inventory, escave, parameters, dialogs, results,
  sound/controls and the multiplayer/credits pages still use
  legacy `iScreen`/`actint` drawing.
- Selection rise uses the legacy height scale and a seven-frame linear step.
  A focus change in the middle of an existing rise uses the fixed step instead
  of recomputing the legacy delta from the current height.
- The harness maps 800×600 layout coordinates through the current window scale
  before calling `Hover`/`HandleClick`, so the scaled and unscaled conversion
  paths share the same target.
- `UI-14`, `LEG-07` and `LEG-08` stay blocked until every screen is ported.
