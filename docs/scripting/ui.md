# Layout UI renderer

The layout UI is the C++ widget path for Lua/TOML screens. It does **not**
replace the renderer: `ivMap` still draws the heightmap, the legacy heightmap
fonts still draw terrain text, and input/focus stay in C++.

## Enabling

```text
vangers
```

Live scripting is on by default, and `--ui-renderer` defaults to `on`. The
layout path only activates when live scripting is in `on` mode and
`vangers.ui.renderer` loaded successfully. If the model fails to load, the main
menu falls back to the legacy `iScreen` menu. `--ui-renderer=off` (or
`VANGERS_UI_RENDERER=off`) forces the legacy menu; `--scripting=off` disables
the live UI entirely.

## Main menu

`scripts/ui/layouts/main_menu.lua` is the live screen model. It keeps the
original 800×600 coordinates and uses:

- `font = 1` — the original heightmap menu font;
- `terrain = 2`, `level = 150` — the original terrain-text colors;
- actions registered in `scripts/ui/screens/main_menu.lua`.

`LayoutUiRenderer` restores the heightmap with `put_map`, keeps the shared menu
decorations as layout image widgets, and draws each label/button with
`i_terrPutStr`. That keeps the menu visually identical to the old one while its
geometry and named actions come from TOML/Lua. Selectable buttons rest at the
legacy `I_UNSELECT_SCALE` (-255)
and animate to 256 over seven frames when focused, matching the old
`low_obj`/`rise_obj` height-scale change; labels always stay at full height.
Focus changes play the original `SOUND_SELECT` effect. A left click on a
resting row only selects it (`EV_CHANGE_OBJ`); a second click on the focused
row lowers it over `PRESS_OBJ_TIME` (seven frames) before running its action,
and a right click follows the original selected/non-selected events: a resting
row first rises over seven frames, then the original `smooth_obj 4` dissolve
runs inside the glyph footprint for five frames, hides the row by lowering its
height scale to zero over eight frames, keeps the finished state for
`MOVE2SCREEN_TIME` (ten frames) and only then runs the action, matching the
original event duration and making the full disappearance visible. A right
click on the already focused row skips the rise. Hit testing uses the measured
terrain-text width and font height, ignores non-interactive labels, and keeps
wider layout boxes as click targets. `XGR_MouseFnc` converts scaled-window
coordinates into the 800x600 iscreen space once, so the drawn legacy cursor,
hit testing and every legacy object share the same coordinates; layout hit
testing itself is therefore a clamped identity in that space.
The eleven global menu `Bug*` objects are a shared layout panel
(`scripts/ui/layouts/menu_decorations.lua`) merged into every menu page as
`image` widgets. The panel keeps the original 1600×600 coordinates, bitmap
paths, null levels and the 15 px shadow-expanded hit span (`obj_x` keeps the
source object position separate from the hit box, `shadow_size = 15` keeps the
native auto-size). Their clicks run the same
layout image scale/smooth animation as the original global objects; the native
copies are no longer drawn or used for input. `DumpForTest` reports them as
`global=Bug00,...`, so the live harness keeps checking the original animation
and restores the exact `40,402` position. Layout screens force
`iScreenOffs`/`iScreenOffsDelta` to zero so a stale legacy screen offset cannot
shift the menu horizontally.

`Options screen II`, the graphics options, the sound options and the save-slot
list are also layout-driven (`scripts/ui/layouts/options.lua`, `graphics.lua`,
`sound.lua`, `load_menu.lua`). Graphics keeps the legacy text rows and toggles
the same option table entries: tutorial prompts, resolution, 20/60 FPS,
deformable landscape, terrain keeping and fullscreen. Sound toggles effects,
music, panning, engine noise and background sound and drives the two segmented
volume bars. The loader keeps the original Loading screen title
(`LOAD GAME` / `ПРОДОЛЖИТЬ ИГРУ`) and its two independently centred columns:
the real `savegame/saveNN.dat` names in the left column and the save times in
the right column, for the original nine slots (`Slot00`..`Slot08`). Selecting a
slot returns the `load` command with its number.

Non-selectable legacy triggers (the graphics/sound values) are centered inside
the widest state, as the old `iTrigger` object did. Layouts can name the second
state with `alt_text`, and the renderer uses the wider label to position the
active one. Sliders keep the original `resource/iscreen/bitmap/snd_shp.bmp`
cells: `LayoutUiRenderer` owns a real `iScrollerElement`, so the 26-step bar,
terrain blending and engraved inactive cells are byte-identical to iscreen.
The click position selects the raw 0..26 value, and either mouse button acts on
a trigger or slider on these pages.

Controls keeps the original two-level structure: `controls` is the category
menu (`Controls screen2`), and `controls_movement`, `controls_utility`,
`controls_combat`, `controls_camera` and `controls_misc` are the five binding
pages. Action names are ordinary labels, while bindings use widgets of
`kind = "key"` with the legacy `control` id and `control_slot` 0/1. The C++
renderer fills their labels from `iGetControlCode`/`iGetKeyNameText`, so the
same `settings.toml`/gamepad bindings drive the text. A left click starts the
original input_string mode (the name blinks with `_`); the next key assigns the
scancode, removing it from every other action, and Escape cancels. A right
click clears that slot. `RESTORE ALL` calls `iResetControls`, and the pages
save immediately through `iSaveControls`. Page Up/Down keep the legacy
Back/More shortcuts, and the category menu opens Basic Controls on Return,
matching the original `default_obj`.

The credits chain is layout-driven as well: `credits` is the logo hub and
`credits0`..`credits8` are the text pages. Text blocks (`kind = "text"`) keep
the legacy `iS_StringElement` art and load CP866 lines from
`resource/iscreen/text/eng` or `rus`; image widgets (`kind = "image"`) load the
raw indexed terrain bitmaps. A click on a logo runs the original scale down to
-200 press animation, smooths back and only then opens the page.

The original iscreen compiled separate X constants for English and localized
text. Layouts keep the English geometry as their base and can add `x_ru` to a
widget; `renderer.model` picks it when the active catalog is Russian.

The New Game intro is `scripts/ui/layouts/intro.lua`: the three lore files are
read from `resource/iscreen/text/{eng,rus}` and copied into the fifteen legacy
`iS_StringElement` slots, one page at a time. Next/Prev walk pages and texts,
the title label follows the current text, and Play returns the `new_game`
session command. The bitmap buttons keep the original scale down to -150 press
animation and the `TERRAIN4` palette used by `play_bt.bmp`/`prev_txt.bmp`/
`next_txt.bmp`, so the Play bug stays red instead of turning green.

The first in-game panel is the escave PARAMETERS overlay
(`scripts/ui/layouts/parameters_panel.lua` plus
`scripts/ui/panels/parameters.lua`). The TOML owns the five InfoPanel rows:
Luck label and value, the blank separator, Dominance label and value. Labels
come from the shared catalog, `highlight_at = 100` keeps the original switch to
the selected color, and value rows travel as integers. `aciRedrawParamsPanel`
asks the live session for the rows and still draws them through the legacy
`InfoPanel`, including the UTF-8→CP866 conversion; with scripting off it keeps
the original C++ rows.

The escave location chrome is `scripts/ui/layouts/escave_chrome.lua` plus
`scripts/ui/screens/escave_chrome.lua`. It describes the six original bitmap
buttons (save, leave, next phrase, quests, shop, ask) in the 800×600 page. Each
button carries its l0..l6 geometry, `resource/iscreen/ldata/l*/buttons` art and
null levels in `[[widgets.variants]]`; `LayoutUiRenderer::SetLocation` receives
`curLocData->ID` and selects the matching variant, so no `.uib` object is
copied. The location page itself is currently rendered by the native iScreen:
its shutters/window reveals are terrain overlays whose open/close animations
depend on the original object order and `fon` capture. Overlaying the layout
chrome on offset 0 made the windows look open after re-entering the escave and
distorted their opening animation, so `StartEscaveLayoutUI` keeps the location
page native. The layout chrome remains the canonical definition for the page
and is used once the renderer owns those terrain layers too. Entering the shop
stops the layout; the `LocScreen*Shop` page keeps its native drawing, and the
layout starts again after the back slide returns to offset 0.

The shop page has its own `scripts/ui/layouts/escave_shop_chrome.lua` and
`scripts/ui/screens/escave_shop_chrome.lua` for the ten shop buttons
(weapons/mechos/items, leave, prev/menu/next, cancel/auto/buy). Shop widgets
keep absolute canvas coordinates (the source local x plus 800 for
Button06..Button12); hit testing adds the current `ScreenOffs`, while the legacy
renderer still scrolls the page. The buttons carry the l0..l6 variants,
including the source's already-absolute lower row. The shop's mechos sign
exists only in l0/l2/l5; the other locations omitted the source object, so the
widget has no variant there and the renderer hides it. The shop is
overlay-only: ActInt keeps drawing its AVI preview, matrices and item list
chrome, and the layout only intercepts clicks that land on its buttons; empty
space and item interactions stay with ActInt. While any legacy button event
runs the resting layout bitmaps are skipped so the original animation stays
visible.

The shop PricePanel rows come from `scripts/ui/panels/shop_price.lua`; the
labels live in the UI catalog (`shop.price`, `shop.energy_shield`,
`shop.damage`, ...). C++ still supplies the selected mech/item values and
ActInt still draws the `InfoPanel`, including the UTF-8→CP866 conversion. The
module contains the original row order and conditions: name/broken marker,
buy/sell cost, mech stats, weapon damage/load/shots/burst, device working time,
ammo damage/in-pack, and the world-unavailable and sell-mode rules. The legacy
C++ rows remain the fallback when live scripting is off or the Lua call fails.

The right shop InfoPanel uses `scripts/ui/panels/shop_info.lua`: the owned mech
name, the sell price and the original `Cost: UNDEFINED` fallback. The legacy
`GMechos`/world-unavailable conditions stay in C++; ActInt still draws the
panel rows and converts them to CP866.

The shop list menu content comes from `scripts/ui/panels/shop_list.lua`. C++
still walks the legacy mech/item lists, supplies each candidate's live-data
and name flags, inventory class, name and code, and then builds the same
`fncMenu` from the rows Lua returns. The module keeps the original inclusion
rules: mechs need live data and a name, items and weapons are split by
`AS_ITEM_CLASS`/`AS_WEAPON_CLASS`, empty names are dropped, and row order is
preserved. Names make the CP866→UTF-8→CP866 round-trip. The legacy loops remain
the fallback when live scripting is off or the Lua call fails; ActInt keeps
drawing the menu and the AVI preview.

The ActInt tutorial/prompt texts come from
`scripts/ui/panels/tutorial_prompts.lua` plus the shared catalog. The panel maps
the original native button/indicator IDs (`B_MODE`, `B_INF0`, the two pickup
buttons and the four inventory indicators) to `tutorial.*` keys;
`uvsLiveActIntPrompt` resolves the key through the live renderer, and
`init_prompt` converts the UTF-8 text to CP866 before handing it to the native
prompt objects. With scripting off the prompt falls back to the same text built
from the source ActInt data.

The shop ActInt overlay is `scripts/ui/layouts/shop_actint.lua` plus
`scripts/ui/screens/shop_actint.lua`. It owns the owned-item matrix, the
category/list menu surfaces, the Price/Info panel surfaces and the Avi00
preview while the `LocScreen*Shop` page is active in `AS_ISCREEN_INV_MODE`;
ActInt keeps drawing and running selection/AVI/buy/sell events. The test-only shop
baseline in `tests/ui/run_shop_harness.ps1` enters the page through the original
`Button04` event, dumps the matrix/menus/panels/AVI state, switches the items
category through `Button08`, then leaves through `Button09` and checks that the
page returns to `ScreenOffs` 0.

The inventory item InfoPanel uses `scripts/ui/panels/inventory_info.lua`: the
selected item name, its original description lines, the optional load row and
the escave sell price (or the original `Cost: UNDEFINED` fallback). C++ still
supplies the item comments and the already formatted load text, keeps the
`AS_ISCREEN` and world-unavailable gates, and ActInt still draws the panel with
the legacy CP866 conversion. The original rows remain the scripting-off
fallback. The two inventory pickup buttons keep their legacy art and hit
testing, while their item/weapon on-off action comes from
`scripts/ui/panels/inventory_pickup.lua`.

The in-game inventory overlay is `scripts/ui/layouts/inventory.lua` plus
`scripts/ui/screens/inventory.lua`. The layout owns the two pickup toggles, the
inventory-mode button, the mech matrix, its Inventory Charge counter and the
selected-item InfoPanel surfaces with their 800×600 geometry; ActInt keeps
drawing the native widgets. The runtime validates the named action
(`pickup_weapons`, `pickup_items`, `toggle_inventory`) through Lua, then lets
the original `KeyQuant` press/smooth event run, exactly like the escave chrome.
Matrix drag/drop, item use and the shop list remain ActInt's native behaviour.
The shared `actIntDispatcher::EventQuant` now dispatches every queued event; the
layout does not need a private mode transition.

The escave dialog overlay is `scripts/ui/layouts/dialog_actint.lua` plus
`scripts/ui/screens/dialog_actint.lua`. It owns the phrase and answer surfaces;
C++ only checks that the native answer `InfoPanel` (type 2) and the live
`fncMenuSet` are ready, while ActInt keeps drawing the phrase, the
prefix/answer/postfix rows and the selection. `StartDialogActInt` /
`QuantDialogActInt` start when the question menu is built and stop when it is
cleared. The dialog session itself is owned by Diagen: entering the escave must
not call `dgD->endSession()`, because that consumes the freshly started
conversation and leaves the Inquire list empty. `aciResetDialogOverlay` only
parks the UI (qMenu and panel visibility); the session ends in `i_finit` when
the player actually leaves the escave. If the entry session is still active
(`!dgD->isEnd()`), its greeting answer panel stays visible; otherwise the
question/answer panels stay hidden until a real question arrives. The AML
`show_quests` event is also ignored until the first key/mouse input
(`aciEscaveEntryInput`), so re-entry starts with the question bar closed. The
answer panel is reopened by `aciAskQuestion`/`aciShowBlockPhrase` only when it
contains real phrase rows. Diagen saves store room and query names in the
save's language: a Russian save must be loaded with `-russian`, an English save
with the English data set. Loading a Russian save in English (or vice versa)
yields an empty dialog session, matching the original game.

The in-game world message uses `scripts/ui/layouts/world_message.lua`
plus `scripts/ui/screens/world_message.lua`: the layout owns the message
surface and C++ only checks that `aScrDisp->curPrompt` is visible, while ActInt
keeps drawing the typed prompt and running its line timer.

The in-game surface HUD is `scripts/ui/layouts/hud.lua` plus
`scripts/ui/screens/hud.lua`. It owns the optional `aIndData` indicator
surfaces (IDs 0..7), the info-mode menu surfaces, the two surface buttons, the
time/parameters panel surfaces and the IBS backdrop. The three function menus
are `kind = "actint_menu"` widgets: they carry the native menu type, the
`.bmo`/IBS chrome paths, the visible-row count, the range-font mode and the
source rows. `StartHud` validates the live native menus (type, geometry,
visible rows, font mode, chrome assets and every row label the menu exposes)
and then checks that `AS_INFO_MODE` is active; ActInt keeps drawing the
gauges, menus, map window, buttons and panels, and the inventory/pause
transitions stop the HUD layout.

The multiplayer results pages use `scripts/ui/layouts/results_chrome.lua` and
`results_detail.lua` plus matching `scripts/ui/screens` modules. They own the
`MultiGame Results screen` / `MultiGame Results screen 2` title, the ten
Place/Prm/NumStr rows and the OK/Back row. Every cell uses `native_text` and
`native_center`; the native iscreen keeps the row/back press and smooth events,
and `StartResults` uses the same background-capture/resting-layout path as the
network pages. The first page validates `details` and `back`; the second page
validates `back` and keeps its rows non-selectable. `VANGERS_UI_TEST_RESULTS=1`
seeds deterministic player/stat rows, so EN/RU A/B goldens cover both pages
without a live network game.

The escave dialog answer menu content comes from
`scripts/ui/panels/dialog_answers.lua`: the optional prefix menu, the
zero-based answer rows and the optional postfix menu. C++ still walks the
dialog engine and keeps the legacy `fncMenuSet`; ActInt still wraps the spoken
phrase in the `InfoPanel` and draws the menu. Phrase text and answers make the
CP866→UTF-8→CP866 round-trip, and the legacy menu construction remains the
fallback when live scripting is off or the Lua call fails.

The game and shop time InfoPanel uses `scripts/ui/panels/time_info.lua`: the
`Day`/`День` label and the fixed-width `%3d hh:mm:ss` row. C++ still supplies
the current day/time and keeps the original combined border/select color for
the time row; ActInt still draws the panel. The legacy `ConTimer` formatting
remains the fallback.

The world AI messages are content-driven by
`scripts/data/world_messages.lua`, a mirror of the `game.lst` `NumMessage`
block, and `scripts/ui/panels/world_messages.lua`, which selects the active
language and returns the type, line timing/color and text. C++ still owns
`aiMessageData`/`aiMessageQueue` selection and ActInt still draws the prompt
rows, converting UTF-8 back to CP866. If live scripting is off or the Lua
catalog does not match the legacy `aiNumMessage`, the `game.lst` text remains
the fallback. Regenerate `scripts/data/world_messages.lua` when the legacy
`NumMessage` block changes.

The `multiplayer` action still hands the frame to the native
`Multiplayer screen`:

| Action | Native screen | Layout |
| --- | --- | --- |
| `multiplayer` | `Multiplayer screen` | `ui/layouts/lan` |

The identification screens (`Identification screen` and
`Identification screen2`) are layout-drawn through
`scripts/ui/layouts/identification.lua`. The layout owns the title,
NAME/COLOR/PASSWORD labels, OK/Back prompts and the cancel hint; the name and
password inputs plus the color trigger use `native_text` to read the live
visible string from the bound native object. The color trigger also sets
`native_center`, so its text uses the native element X (the trigger centers each
state inside the widest state) instead of re-centering the active string in the
layout box. The native iScreen still runs the text input, color trigger and
connect/back events; a click hits a layout row and is forwarded to the native
object. `MainMenuRTO::Quant` starts it when either native screen is current, so
returning to the Main Screen keeps the normal layout handoff.

The multiplayer entry page is the first fully layout-drawn row-map page. It is
the 800-offset iscreen, so the widgets keep absolute canvas coordinates and the
renderer preserves `iScreenOffs = 800` while the layout is active. The layout
owns the title, Join/Create/Port/Main Menu text and the source rows
(150/230/310/430). Each row names its native iScreen object in
`native_object`; the renderer reads that object's live height scale and smooth
level, so selection, keyboard navigation and the original press animation stay
identical. The native page still runs the row, press and screen-transition
events; a click hits a layout row and is forwarded to the native screen. While
a native event is active the native objects draw the frame, so the
press/smooth/hold timing is unchanged; resting frames are drawn from the
layout. `TickNativeMapLayoutUIs` starts it after the page slide and stops it
when another screen becomes current.

The join-server page ("Server screen") is layout-drawn: its layout owns the
title and the Back/LAN/Internet text through `scripts/ui/layouts/server.lua`.
It is the offset-0 page; the Back option has different source positions in the
English and localized builds, so the layout keeps the English `20,20` as its
base and declares `x_ru = 330, y_ru = 393`. The native page still runs the
server-list search and INet-host transitions.

The static server pages are layout-drawn: `server_create` (`Can't create
server...`), `server_searching`, `server_failed`, `server_config_failed` and
`server_port` carry their source strings and `native_object` bindings. The port
input uses `native_text` for the live value while the wider hit boxes stay at
the original click targets. The native pages keep the search timer, ESC cancel,
port input and OK/Back events; the layouts own the text and hit rows, and the
renderer switches to native drawing while a native event is active.

The two player-settings pages (`Configuration screen` and
`Configuration screen 2`) are layout-drawn too. They own the title, NAME/COLOR
labels and rows; the name input and the color trigger use `native_text`, which
reads the live visible string from the bound native object, and the color
trigger uses `native_center` for the exact native element X. The second page has
its own `server_player2` layout because its name/color block uses the small HD
font (font 3, space 2). The native pages still own the text input and trigger
events.

The host-configuration page (`Server Config screen`) draws its title,
NAME/GAME labels, name/game values, OK and DISCONNECT rows from
`ui/layouts/server_register`. The name and game fields use `native_text` for
the live strings; the native page keeps the text input, game list and
OK/disconnect events.

The five game-parameter variants (`Game Params 0`..`Game Params 4`) each have
their own layout: `server_game_params` and `server_game_params1`..
`server_game_params4`. They carry the exact English `x`/`y` and localized
`x_ru`/`y_ru` columns for the cash, artefacts, time, world, item, checkpoint,
nascency, team, access, kill/time and mechos rows. Trigger and number fields
read their live value with `native_text`; triggers use `native_center` so each
active state keeps the native center inside the widest state. The native page
keeps the trigger, number-input and OK/Cancel events.

The server-info page (`Server Info screen`) draws its title, NAME/GAME labels,
live server/game values and the Hall of Fame/player/chat/start/current
game/disconnect rows from `ui/layouts/server_info`. The game value keeps its
native edit event, the chat page (`Chat screen`) draws its title and the two
source options from `ui/layouts/server_chat` with the localized positions, and
select-game (`Select Game`/`Select Game2`) draws the title and three live game
rows from `ui/layouts/server_select_game` with the localized Back position.
The Hall of Fame page draws its title and ten place/name/rating rows from
`ui/layouts/server_hall_of_fame`; every cell uses `native_text` and
`native_center`, and the overlapping placeholder columns keep the native
front-to-back order.

The Internet host page (`INet Host screen`) draws its title, host-name label,
IP, proxy and OK/Cancel rows from `ui/layouts/server_host`. The host name, IP
and proxy values use `native_text`; the proxy trigger uses `native_center`. The
proxy server/port rows use `native_terrain` so they switch between terrain text
and the native palette fallback when the proxy trigger is NO. The native page
keeps the host-name input, proxy/resolve and OK/back events.

The LAN and Internet list pages (`Search server screen` and
`iSearch server screen`) draw their title, Back, Up/Update/Down controls and
five server rows from `server_search`/`server_isearch`. The rows bind to the
native `List00`..`List04` objects whose `ServerStr0`..`ServerStr4` elements are
updated by `iInitServersList`; `native_text` reads the live name and
`native_center` keeps the element X. The native pages keep running the
list/back/update/search events.
`MainMenuRTO` walks a `NativeMapPage` table that maps each native screen name to
its layout; `layout_drawn` marks the pages whose text drawing has moved to the
layout. The native iScreen graph is built from the generated
`scripts/data/iscreen/oftr_{en,ru}.lua` TOML, so it is a `runtime` record
(`iscreen_runtime`); no user-facing screen is native-only and no `.uib` file is
loaded.
The live network data flow (join/create/connect and real server lists) is still
verified only when a canonical network fixture exists; the page rendering itself
is covered by the synthetic server-list and results fixtures. The headless
`results` model is not a single-player screen: the single-player ending still
uses the legacy game-over text sequence.

The menu decorations are a shared panel, not a screen:
`scripts/ui/layouts/menu_decorations.lua` carries the eleven `Bug00..Bug10`
image widgets. `LoadScreen` and `StartEscave(..., draw_global_objects = true)`
merge the panel into the page model at the front, so the widgets draw under the
page rows but still win the decoration hit test, matching the native global
objects' click priority. `DrawGlobalObjects` skips the native `Bug*` copies
once the panel is loaded, while the layout image objects run the original
scale/smooth animation. `DumpForTest` keeps the `global=Bug00,...` lines, and
`ui_harness` still checks that the bug animates and restores to `40,402`.

Returning to `Main Screen` re-enables the layout renderer after the native page
slide finishes, so the 800-offset network/escave pages do not snap. This
handoff keeps the original art and behavior until the renderer replaces the
native page drawing.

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
- `scripts/ui/panels/parameters.lua` — in-game escave PARAMETERS rows; reads
  `ui/layouts/parameters_panel.lua` and returns flat text/highlight values for
  the C++ InfoPanel bridge.
- `tests/script_ui_renderer_test.cpp` — model/action/navigation plus the
  English/Russian catalog switch.
- `scripts/tests/102_ui_renderer.lua` — Lua model, text, language and action
  contracts, including EN/RU key parity.
- `scripts/tests/103_ui_parameters.lua` — PARAMETERS layout, live values,
  highlight threshold, localization and decision flattening.
- `scripts/data/ml/escaves.lua` — generated source-first ML datasets (embedded
  TOML) for the seven escaves plus the empty Spobs set; produced by
  `vangers_ui_content_ir --emit-lua ml` from `actint/aci_ml.scr` and the
  `ml_data*.inc` sources. `scripts/tests/122_ui_ml_source.lua` pins the schema,
  counts and the B-Zone speech-unlock fix. `vangers::ui::LoadSourceMlDatasets`
  (`src/ui/ml_source.cpp`) reads the same file with toml11 at ActInt startup,
  builds the native `aciML_*` graph and installs it; the `ui_hud` dump reports
  `ml_source=source` and `ml_parity=ok`.
- `scripts/data/actint/parameters.lua` — generated source-first ActInt item and
  mech parameter tables (embedded TOML); produced by
  `vangers_ui_content_ir --emit-lua prm actint/aci_low.scr` from the
  `item_prm.inc`/`mech_prm.inc` sources. `scripts/tests/123_ui_actint_parameters.lua`
  pins the 16 item ids and 24 matrix types with their fixed `pData` slots.
  `vangers::ui::LoadSourceActIntParameters` (`src/ui/actint_prm_source.cpp`)
  reads the same file with toml11 at ActInt startup, validates the fixed `pData`
  slots and applies the source values; the `ui_hud` dump reports
  `prm_source=source` and `prm_parity=ok`.
- `scripts/data/actint/menus/{low,high}_{en,ru}.lua` — generated source-first
  definitions of every ActInt `fncMenu`: the game `menuList` entries (the three
  surface menus plus the Protractor, Mechanic Messiah, worlds and Boot Sector
  item submenus with their up-menu items and events), the two iScreen
  `i_menuList` menus (shop and quest/location) and the four menus attached to
  iScreen item prototypes; produced by `vangers_ui_content_ir --emit-lua menus`
  from the pinned `main_l.inc`/`main_h.inc`, `actint.inc` and `aci_iscr.inc`
  sources. `scripts/tests/124_ui_actint_menus.lua` pins the 7+2+4 menus per
  variant, the raw anchor geometry, visible rows, item ownership, event
  actions/data and localized labels. `vangers::ui::LoadSourceActIntMenus`
  (`src/ui/actint_menu_source.cpp`) builds the native `fncMenu` graph before
  `actIntDispatcher::init` runs the layout pass; the `ui_hud` dump reports
  `menu_source=source` and `menu_parity=ok`.
- `scripts/data/actint/bitmaps/{low,high}.lua` — generated static fields of the
  camera `aciBitmapMenu` (id, size, active time, flags) and its three
  `aciBitmapMenuItem` entries (id, source position, BML file name); produced by
  `vangers_ui_content_ir --emit-lua bitmaps` from the pinned
  `main_l.inc`/`main_h.inc` sources. `scripts/tests/133_ui_actint_bitmap_menus.lua`
  pins both variants. `vangers::ui::LoadSourceActIntBitmapMenus`
  (`src/ui/actint_bitmap_source.cpp`) builds the static fields from source before
  ActInt init; BML size/state data, loaded pixels, camera option states and the
  submenu owner stay runtime state. The `ui_hud` dump reports
  `bitmap_source=source` and `bitmap_parity=ok`.
- `scripts/data/actint/hud_indicators/{low,high}_{en,ru}.lua` — generated static
  `aIndData` fields for the four HUD indicators (LOAD, SPIRAL, DVC, NRG);
  produced by `vangers_ui_content_ir --emit-lua indicators` from the pinned
  `main_l.inc`/`main_h.inc` sources. `scripts/tests/125_ui_actint_hud_indicators.lua`
  pins the ids, types, corners, per-resolution offsets and localized prompts.
  `vangers::ui::LoadSourceActIntIndicators`
  (`src/ui/actint_indicator_source.cpp`) builds the static fields from source
  before ActInt init; values, colors and value pointers stay runtime state. The
  `ui_hud` dump reports `indicator_source=source` and `indicator_parity=ok`.
- `scripts/data/actint/hud_counters/{low,high}_{en,ru}.lua` — generated static
  `CounterPanel` fields for the inventory credits counter and the iScreen shop
  credits counter; produced by `vangers_ui_content_ir --emit-lua counters` from
  the pinned `main_l.inc`/`main_h.inc` state. `scripts/tests/126_ui_actint_hud_counters.lua`
  pins the list/id/type, per-resolution geometry, font, max length and IBS name.
  `vangers::ui::LoadSourceActIntCounters`
  (`src/ui/actint_counter_source.cpp`) builds the static fields from source before ActInt init; values, value pointers and the IBS object stay
  runtime state. The `ui_inventory` dump reports `counter_source=source` and
  `counter_parity=ok`.
- `scripts/data/actint/hud_buttons/{low,high}_{en,ru}.lua` — generated static
  `aButton` fields and BML frame headers for the four top-level HUD buttons
  (`INT_BUTTON`, the two inventory pickup buttons and `INF_BUTTON`); produced by
  `vangers_ui_content_ir --emit-lua buttons` from the pinned
  `main_l.inc`/`main_h.inc` sources. `scripts/tests/127_ui_actint_hud_buttons.lua`
  pins geometry, anchor, control id, flags, action, event, prompt, frame
  sequence name and the BML header. `vangers::ui::LoadSourceActIntButtons`
  (`src/ui/actint_button_source.cpp`) builds the static fields from source
  before ActInt `init()`; frame buffers, scan keys and the
  pressed/animation counters stay runtime state. Both the `ui_hud` and
  `ui_inventory` dumps report `button_source=source` and `button_parity=ok`.
- `scripts/data/actint/info_panels/{low,high}_{en,ru}.lua` — generated static
  `InfoPanel` fields for the seven ActInt panels (the main HUD panel, inventory
  info, time, parameters, the iScreen main panel, the answer panel and the shop
  time/price panels); produced by `vangers_ui_content_ir --emit-lua panels` from
  the pinned `actint.inc`/`main_l.inc`/`main_h.inc`/`aci_iscr.inc` sources.
  `scripts/tests/128_ui_actint_info_panels.lua` pins geometry, anchors, offsets,
  sizes, flags, fonts, spacing and the IBS names; the parameters panel omits
  x/y because its position is assigned when its mode opens.
  `vangers::ui::LoadSourceActIntPanels` (`src/ui/actint_panel_source.cpp`)
  builds the static fields from source before ActInt init; text
  rows, the BML/IBS objects and the iScreen owner stay runtime state. Both the
  `ui_hud` and `ui_inventory` dumps report `panel_source=source` and
  `panel_parity=ok`.
- `scripts/data/actint/locations/{low,high}_{en,ru}.lua` — generated static
  fields for the eight iScreen escave locations (`aciLocationInfo`); produced by
  `vangers_ui_content_ir --emit-lua locations` from the pinned `aci_iscr.inc`
  sources. `scripts/tests/134_ui_actint_locations.lua` pins the localized names,
  map/palette/screen/sound paths, exclusion lists, save screen and world ids,
  location index bytes, object-id maps and gate/matrix shutter definitions.
  `vangers::ui::LoadSourceActIntLocations` (`src/ui/actint_location_source.cpp`)
  builds the static fields from source before ActInt init; resolved
  object pointers, loaded shutter pixels and map data stay runtime state. The
  `ui_hud` dump reports `location_source=source` and `location_parity=ok`.
- The game now uses these generated ActInt files exclusively: `aInit` allocates
  `actIntDispatcher`/`aciML_Dispatcher` and calls the source loaders, the four
  ActInt `.uib` containers are removed, and `native_actint_loader.cpp` is
  compiled only into the dev-only `vangers_ui_content_ir` importer.
- `scripts/data/iscreen/oftr_{en,ru}.lua` — generated native iScreen
  compatibility graph (screens, objects, elements, events, text table and font
  count) for the menu, options, network and escave pages. It is produced by
  `vangers_ui_content_ir --emit-lua iscreen` from the pinned
  `data/iscreen/oftr*.scr` sources at `9f37f69d^`; the game builds the native
  `iScreen` objects from it with toml11 instead of reading a `.uib` container.
  The `iScreenElement`/`iScreenObject`/`iScreen`/`iScreenDispatcher` `redraw`
  bodies live in `src/ui/iscreen_draw.cpp`; the native classes keep parsing,
  layout, state and event handling, and the layout renderer calls the moved
  drawing code for the row-map pages.
- `scripts/data/actint/matrices/{low,high}_{en,ru}.lua` — generated static
  `invMatrix` fields and cell grids for the game (`matrix`) and iScreen
  (`imatrix`) prototypes; produced by `vangers_ui_content_ir --emit-lua
  matrices` from the pinned `actint.inc`/`main_l.inc`/`main_h.inc`/`aci_iscr.inc`
  sources. `scripts/tests/129_ui_actint_matrices.lua` pins the list order,
  internal ids, geometry, anchors, max load, mech names, back BML names, AVI ids
  and the cell type/slot arrays. `vangers::ui::LoadSourceActIntMatrices`
  (`src/ui/actint_matrix_source.cpp`) builds the static fields and the cell grid
  from source before ActInt init; placed items, parameter data and live UVS
  pointers stay runtime state. Both the `ui_hud` and `ui_inventory`
  dumps report `matrix_source=source` and `matrix_parity=ok`.
- `scripts/data/actint/items/{low,high}_{en,ru}.lua` — generated static
  `invItem` prototype fields for the 78 game and 78 iScreen items; produced by
  `vangers_ui_content_ir --emit-lua items` from the pinned
  `actint.inc`/`items.inc`/`main_l.inc`/`main_h.inc`/`aci_iscr.inc` sources.
  `scripts/tests/130_ui_actint_items.lua` pins the list order, ids, names,
  classes, flags, slot types, shapes, actions, number indices, comments, prompts,
  templates, frame names, AVI ids and mech part data.
  `vangers::ui::LoadSourceActIntItems` (`src/ui/actint_item_source.cpp`)
  builds the static fields from source before ActInt init; live
  item state, placed matrix items, parameter data, menu links, loaded frames and
  UVS pointers stay runtime state. Both the `ui_hud` and `ui_inventory` dumps
  report `item_source=source` and `item_parity=ok`.
- `scripts/data/actint/world/{low,high}_{en,ru}.lua` — generated static world
  map and world node fields; produced by `vangers_ui_content_ir --emit-lua
  world` from the pinned `main_l.inc`/`main_h.inc` sources.
  `scripts/tests/131_ui_actint_world.lua` pins the cell size, current IBS id,
  map name table, world-map geometry, shape files/offsets and the 10 world
  nodes with their positions, letters, shapes, fonts, names and links.
  `vangers::ui::LoadSourceActIntWorld` (`src/ui/actint_world_source.cpp`)
  builds the static fields from source before ActInt init; runtime
  world ids, UVS ids, loaded shapes and the redraw buffer stay runtime state.
  Both the `ui_hud` and `ui_inventory` dumps report `world_source=source` and
  `world_parity=ok`.
- `scripts/data/actint/surfaces/{low,high}_{en,ru}.lua` — generated static BML
  background objects, IBS objects and ActInt color schemes; produced by
  `vangers_ui_content_ir --emit-lua surfaces` from the pinned
  `actint.inc`/`main_l.inc`/`main_h.inc` sources.
  `scripts/tests/132_ui_actint_surfaces.lua` pins the BML ids/flags/anchors and
  file names, the IBS fonts, XBM names, indicator offsets and background ids,
  and the two 60-entry color schemes. `vangers::ui::LoadSourceActIntSurfaces`
  (`src/ui/actint_surface_source.cpp`) builds the static fields from source before ActInt init; loaded frames, XBM images, resolved background
  pointers and runtime geometry stay runtime state. Both the `ui_hud` and
  `ui_inventory` dumps report `surface_source=source` and `surface_parity=ok`.

## Live harness (TEST-13)

```text
vangers -skipintro --ui-renderer=on \
  --ui-test=tests/ui/menu_scenario.txt
```

The scenario is line based:

- `wait <frames>` — render deterministic frames without input;
- `activate <action> [key=value ...]` — call `vangers.ui.renderer.activate`;
- `focus <delta>` — move the layout focus;
- `hover <x> <y>` / `click <x> <y>` / `rclick <x> <y>` — drive the same
  hover/left/right click paths as OS input using 800×600 layout coordinates;
- `mouseprobe <x> <y>` — convert a layout point to window coordinates, feed it
  through the real `XGR_MouseFnc` SDL path and print the resulting iscreen
  position; the desktop probe asserts the round-trip at a scaled resolution;
- `key up|down|enter|space|escape` — drive `HandleKey` with the menu aliases;
  any other SDL scancode name (`w`, `tab`, `f1`, ...) is accepted for binding
  tests;
- `screenshot <path>` — save the 800×600 indexed screen buffer as BMP; `${OUT}`
  expands from `VANGERS_UI_TEST_OUT`;
- `dump <path>` — write the active screen, focus, list index, status, pending
  command and widget model;
- `quit`.

`tests/ui/run_ui_harness.ps1` stages the project `scripts` directory, a
deterministic `savegame` fixture and a deterministic `settings.toml` against
`vangers/bin`, runs the scenario in English and Russian (`-russian`), and
compares the main-menu/options/graphics/sound/controls/credits/intro/load-menu
BMPs with `tests/ui/golden/*.png` and `tests/ui/golden/*_ru.png`. The script then runs a short desktop-resolution probe with
`tests/ui/mouse_scaling_scenario.txt`, feeds real SDL mouse events through
`XGR_MouseFnc` at the scaled window size and checks that window→iscreen→layout
coordinates round-trip. It hovers the lower half of NEW GAME to prove the
measured text hit box, checks that the first left click on an unfocused row
only selects it while the second presses it (`main_menu_select`,
`main_menu_press`), and right-clicks Options to check the seven-frame rise,
`smooth_obj` dissolve and hide dumps (`main_menu_rclick_rise`,
`main_menu_rclick`, `main_menu_rclick_hide`, `options_rclick`); it clicks the
legacy Bug00 global object and checks its scale animation/restore dumps. The
scenario
also opens the controls category menu, walks all five binding pages, rebinds W,
clears it with a right click and restores defaults, checking the dumped key
labels and that every label/key fits its column. It then opens the credits hub,
clicks the logos through the live animation into pages 0/1/2/5/6, walks the
More chain and checks every page's text blocks and back paths. It finally opens
the intro, pages with Right, goes back with Prev and checks that Next crosses
from Prehistory into Genesis. The save fixture contains ASCII and CP866 names
so the slot list, the `LOAD GAME`/`ПРОДОЛЖИТЬ ИГРУ` title, the left name/right
time columns, the localized empty-slot label and the nine-slot layout stay
deterministic. The settings fixture fixes the
sound volumes (half-filled sound bar, full music bar) and one OFF value, so
graphics and both volume states are stable too. The scenario also toggles
effects by left and right click and clicks the sound bar. Pass
`-Language en|ru|both` to limit the run and `-UpdateGolden` to refresh the
references. The `ui_harness` CTest is registered on Windows when the runtime
resource directory is present.

`tests/ui/run_page_harness.ps1` covers the native pages with the same scenario
runner. `VANGERS_UI_TEST_PAGE` selects one native screen in
`MainMenuRTO::Init`; the test setup calls `prepare()` like a normal
`show_screen()` and `StartEscave` recaptures the object backgrounds after
`ivMap->accept`, so the goldens show the real selected/engraved rows instead of
the hidden scales and stale background of a non-current screen.
`VANGERS_UI_TEST_NATIVE_PAGE=1` forces the old native drawing path for an A/B
comparison; the converted pages must match it pixel for pixel.
`ui_lan_page` and `ui_identification_page` compare
`tests/ui/golden/page/*.png` plus their text dumps; `ui_server_pages` covers the
join, LAN/Internet search and searching, configuration, failed/config-failed,
all five game-parameter variants, info, chat, create, register, select-game,
Hall-of-Fame, host and port server chrome. The `*_ru` tests run the same pages
with `-russian` and compare the `_ru` goldens. `ui_page_ab` runs representative
pages through both drawing paths (`VANGERS_UI_TEST_NATIVE_PAGE=1` and the
layout) and checks the screenshots and dumps match. `VANGERS_UI_TEST_SERVERS=1`
seeds the Internet list with five deterministic fixture servers, so the live
`ServerStr0`..`ServerStr4` rows are covered by the A/B run.
`VANGERS_UI_TEST_RESULTS=1` seeds both results pages with deterministic rows
and `ui_page_ab` covers them in EN and RU. The live network data flow still
needs a real network fixture.

For manual start-game/crash diagnostics without touching the real mouse set
`VANGERS_UI_TEST_KEEP_RUNNING=1` and run
`tests/ui/start_game_scenario.txt`: it opens the load menu, selects slot 0 and
lets the normal loading/escave loop continue after the harness returns.

All Windows UI harnesses run the game with `VANGERS_TEST_HEADLESS=1`,
`SDL_AUDIODRIVER=dummy` and `Start-Process -WindowStyle Hidden`.
`lib/xgraph` adds `SDL_WINDOW_HIDDEN` for that environment variable, so the
test keeps rendering into the software surfaces without mapping a window,
stealing focus or playing the real audio device. The BMP/raw screenshots read
the software buffers directly and are unaffected.

The pause screens have live baselines and are now source-first:
`tests/ui/run_pause_harness.ps1` loads
`tests/fixtures/escave_pause/savegame/save00.dat`. The default mode opens the
800x600 escave overlay through `VANGERS_UI_TEST_PAUSE=1`; `-GamePause` first
leaves the escave, waits sixty game frames for the surface palette to settle,
then opens the 640x480 `ACS_PAUSE_SCREEN1` through
`VANGERS_UI_TEST_GAME_PAUSE=1`. The two logical screens are
`ui/layouts/pause` (`ACS_PAUSE_SCREEN2`, 800x600) and
`ui/layouts/pause_game` (`ACS_PAUSE_SCREEN1`, 640x480). Each layout carries the
complete ACS object graph: background asset, 13 input fields/scrollers, fonts,
palette colors, EN/RU geometry and named actions. `LayoutUiRenderer::StartPause`
selects the layout from `acsScrD->curScrID`, builds the native objects through
`BuildAcsScreen` instead of reading the compiled `.uib` screen, applies the
window offset and swaps the screen into `acsScrD` for the shared state/volume
helpers. `QuantPause` draws the original background/objects and routes named
actions through Lua. Both pauses switch to the layout renderer after the first
native ACS frame in normal play, not only in the harness: the first frame still
runs `acsQuant()` so the native screen ID/geometry is selected, then the layout
owns the toggles/scrollers and their live values. When the live session is off
(`--scripting=off`), the C++ fallback reads the same TOML source directly with
`ui/layout_source.cpp` (toml11), resolves the small pause/save label set from the
source-first `text.lua` values and routes the C++ pause/save actions without Lua.
`ui/acs_source_screens.cpp` builds the startup dispatcher from the same five
sources; the compiled `acs_low*.uib` container is no longer read or shipped. After sixteen frames the hooks write the BMP, raw indexed
buffer and textual dump (screen ID, background resource, every ACS object's
ID/type/position/size/resource/frame and the scroller/input-field state). With
`VANGERS_UI_TEST_PAUSE_ACTIONS=1` they then toggle sound, move the sound
scroller and press S, writing the action snapshots; the exit pass activates
Resume or Abort and writes the exit marker. The script compares the goldens;
use `-UpdateGolden` to refresh them. `ui_escave_pause` and `ui_game_pause` run
the initial/action comparisons and both exit paths.

The save screens use the same source-first path:
`tests/ui/run_save_harness.ps1` opens the escave and sets
`VANGERS_UI_TEST_SAVE=1`; `ui/layouts/save` (`ACS_SAVE_SCREEN0`),
`save_scr01` (`ACS_SAVE_SCREEN1`) and `save_scr02` (`ACS_SAVE_SCREEN2`) carry
the title, eight slot fields and the OK/Cancel base objects with their frame
sequences. `LayoutUiRenderer::StartSave`/`QuantSave` build the native objects,
reuse `acsPrepareSlotName`/`PrepareInput` for slot names and typed text, and
call the original `ACS_SAVE_GAME` handler on OK. The harness captures the
initial frame and a named edit, then confirms or cancels: the save path must
write `save01.dat` with the typed name, the cancel path must not. The native
object dump matches the compiled screen; `VANGERS_UI_TEST_SAVE_NATIVE=1` keeps
the native screen as the comparison oracle. `script_ui_acs_parity` compares all
EN/RU pause and save layout models against the compact source-graph fixture in
`tests/fixtures/acs/parity.toml`, and also against the C++ toml11 loader so the
scripting-off fallback stays byte-identical to the Lua model.

The in-game inventory has its own live baseline:
`tests/ui/run_inventory_harness.ps1` loads the same escave fixture,
`VANGERS_UI_TEST_INVENTORY=1` leaves the escave, waits for the settled surface
palette and enters `AS_INV_MODE` through the original fullscreen Enter events.
`VANGERS_UI_TEST_INVENTORY_ACTIONS=1` then clicks both pickup toggles through
the layout and captures the action dump; `VANGERS_UI_TEST_INVENTORY_EXIT=close`
clicks the inventory-mode button and checks that the dispatcher returns to
`AS_INFO_MODE`. The harness compares the 800x600 BMP, raw index buffer and the
dump (mode, both pickup flags, button frames/flags, every matrix cell and item,
counters, indicators and InfoPanel rows). The test-only capture clears the
animated world/HUD backdrop, pins the per-redraw gauge counter and clock
indicator, and composites the ActInt 2D buffer over the indexed screen so the
golden does not depend on frame pacing or wall time. `ui_inventory` runs the
initial and action comparisons plus the close path.

The escave dialog and the in-game AI/world message share a live baseline:
`tests/ui/run_dialog_harness.ps1` loads the same escave fixture with
`VANGERS_UI_TEST_DIALOG=1`. The fixture is the completed Podish introduction,
which has no answer variants left, so the test hook switches only the dialog
dispatcher to the real Lampasso `Kernowar Waiting?` molecule and suppresses the
location-specific Podish `AML_EXIT` sequence; the iscreen location art and
panels stay Podish. The hook waits for the native `qMenu`, writes
`dialog.*` (answer InfoPanel rows, qMenu groups/rows/selection), selects the
second answer, writes `dialog_actions.*` while the menu is still open, asks the
answer through `ask_quest`, advances the phrase, writes `dialog_advance.*`, then
closes the escave through the normal `SD_EXIT` transition. The same run then
waits for the game surface, re-asserts the known `AI_MESSAGE_INCOMING_MESSAGE`
until it owns the prompt block, waits for the typewriter text to finish and
writes `world_message.*` over the deterministic black backdrop. The harness
also writes `dialog_exit.txt`. `ui_dialog` compares all four BMP/raw/dump pairs
and the close marker.

The surface HUD has its own live baseline: `tests/ui/run_hud_harness.ps1`
loads the same escave fixture with `VANGERS_UI_TEST_HUD=1`. The test hook leaves
the escave, waits for the surface palette, pins the time panel, gauge values and
camera, hides nearby-entrance prompts and moving minimap markers, clears the
animated world/2D buffers and forces a full ActInt redraw. After sixteen frames
it writes `hud.*` (mode, IBS geometry, every indicator, info-mode menu,
surface button and InfoPanel row) plus the 800x600 BMP/raw frame and exits.
`ui_hud` compares those three goldens; the layout must be active.
`ui_hud_desktop` repeats the run at `1280x720` with `-LayoutOnly`: it does not
golden-compare the widened frame, but it requires the layout to stay active.
The HUD menu validation derives the expected screen `x/y` from the native
anchor, so an 800x600-authored menu still matches when the real render surface
is wider (`XGR_MAXX - (I_RES_X - x - w) - w`).

## Compiled native UI resources

The text screen parser and the `.scr`/`.inc` compiler are no longer part of
the game. The native iScreen dispatcher graph is built from the generated
`scripts/data/iscreen/oftr_{en,ru}.lua` TOML by `LoadSourceIScreen`; the ActInt
graph and the ACS pause/save screens are source-built the same way. The text
parser and `LoadNativeIScreen`-style loaders are compiled only into the
dev-only `vangers_ui_content_ir` importer. A generated file keeps the original
object order, IDs, geometry, palette and event timing, so the in-game screens
remain 1:1.

`vangers_iscreen_compiler`, `compile_iscreen_scripts`, `iscript.*`,
`ascript.cpp`, `sscript.cpp` and every `.scr`/`.scb`/`.inc` UI source are
removed from the game. `tests/fixtures/legacy_iscreen` keeps a read-only
fixture for the cancel-timing regression test.

`scripts/ui/content.toml` is the empty guard against compiled UI content;
`ui_content_manifest` checks that no `data/resource/**/*.uib` file exists.
CI runtime artifacts copy `data/resource` and verify the generated iScreen TOML
is present. The removal plan is
[`spec/ui-uib-removal-plan.md`](spec/ui-uib-removal-plan.md); the old-to-new
file map and the deferred per-escave ML split are in
[`spec/ui-content-file-map.md`](spec/ui-content-file-map.md).

Runtime events no longer carry raw callback numbers. `src/actint/action.h`
defines the typed `ActIntAction`, its stable names and the one-time
`ActIntActionFromUiCode`/`ActIntActionFromEventCode` decoders. `aButton`,
`invItem` and the `actEvent` queue store the typed action, and
`actIntDispatcher::EventQuant` drains and dispatches every queued event through
`kActIntActionBindings`, using the same handlers as the old `switch`. The only remaining integer entry
points are the legacy item API (`aciSendEvent2actint`) and `aci_SendEvent`;
both validate the code before it reaches the queue. `LEG-08` is closed.

The remaining layout work is the migration of individual widgets described
below; it no longer requires a script parser, a compiler or numeric callbacks.

## Removing the legacy screen DSL

`UI-14`, `LEG-07` and `LEG-08` are one refactor in three deliverables:

1. Reimplement every screen that still depends on `iscreen`/`iscript`/`ascript`
   with layout/native widgets while keeping the existing C++ drawing
   primitives. This includes the remaining main-menu global objects, escave
   location and shop chrome, HUD/inventory/info panels, pause/tutorial, the
   multiplayer results pages and the in-game menu/event surfaces.
2. Replace numeric `fncCode`/`eventCode` callbacks with named actions and a
   registry that dispatches them through the same handlers; Lua validates the
   action and payload. This is implemented by `src/actint/action.h` and
   `kActIntActionBindings` in `actint.cpp`; only the legacy item API still
   crosses the numeric boundary.
3. Removed: the parser/compiler, `.scr`/`.scb`/`.inc` game sources, the CMake
   compiler target and the `_BINARY_SCRIPT_` build path are gone; the dev
   importer and the generated `scripts/data/*` TOML are the migration record.

The visual contract is strict 1:1: the replacement must reuse the original
bitmaps, AVI, palettes, fonts, spacing, anchors, coordinates, `ScreenOffs`,
scaling, frame counts and animation timings. The render layer keeps using
`iPutStr`, `i_terrPutStr`, `XGR_PutSpr`, `InfoPanel`, `invMatrix` and
`fncMenu` where those already own the pixels. Known quirks such as the
main-menu horizontal jump and the long post-animation hold are preserved
unless a separate, explicit behavior change is requested.

Acceptance requires deterministic EN/RU goldens for every static screen and a
live screenshot/state comparison for AVI, matrices, prompt rows, focus,
press/release and right-click dissolve animations at 800x600 and 1280x720.
`UI-14` closes only when every remaining widget uses the layout renderer. The
parser/compiler and numeric callback part is already verified: no
`ParseScript`, `aParseScript` or `acsParseScript` call remains, no
`.scb`/`.scr`/`.inc` file feeds UI, and no numeric `fncCode`/`eventCode`
dispatch remains.

## Known gaps

- Only the main menu, options, graphics, sound, controls, credits, intro,
  save-slot list, the escave pause overlay, the in-game inventory overlay, the
  escave shop ActInt overlay, the escave dialog overlay, the in-game world
  message, the surface HUD, the multiplayer main/detail results pages and the
  server search/create/config/info/chat flow consume live layouts. The
  multiplayer entry page, the join-server page, the create/searching/failed/
  config-failed/port/register pages, both player-settings pages, the five
  game-parameter variants, the identification pages, server info, chat,
  select-game and Hall of Fame draw their text from layouts too; they name
  their native iScreen objects in `native_object` so live selection and press
  state stay native, and the player name/color, port, identification and
  parameter inputs use `native_text` for the live strings. Triggers, the Hall
  of Fame cells and the INet host proxy trigger use `native_center` so the live
  string keeps the native element X; the host proxy rows use `native_terrain`
  to follow the native palette/terrain switch. All user-facing network pages
  now draw their text from layouts; the native iScreen keeps the events and
  the live list/input states. The pause
  screens use `ui/layouts/pause` and
  `ui/layouts/pause_game` + `LayoutUiRenderer::StartPause`/`QuantPause`: the
  layouts own the complete ACS object graph (background, input fields,
  scrollers, fonts, palette colors, EN/RU geometry) and C++ builds the native
  objects with `BuildAcsScreen`, so the pause `.uib` screens are no longer read.
  This covers both the 800x600 escave overlay (`ACS_PAUSE_SCREEN2`) and the
  640x480 in-game pause (`ACS_PAUSE_SCREEN1`). The in-game inventory uses
  `ui/layouts/inventory` + `StartInventory`/`QuantInventory`: the layout owns
  the pickup/inventory buttons, matrix, counter, InfoPanel and IBS surfaces,
  validates pickup/toggle actions through Lua and forwards the click to the
  original `KeyQuant` event. The shop ActInt overlay
  uses `ui/layouts/shop_actint` + `StartShopActInt`/`QuantShopActInt`: the
  layout owns the matrix/menu/panel/AVI surfaces, C++ checks the native shop
  mode, while ActInt keeps drawing them and running selection, AVI playback and
  buy/sell events. The escave dialog uses
  `ui/layouts/dialog_actint` + `StartDialogActInt`/`QuantDialogActInt`: the
  layout owns the phrase and answer surfaces while C++ checks the native
  InfoPanel/qMenu readiness and ActInt keeps drawing the phrase, menu rows and
  selection and running `next_phrase`/`ask_quest`. The in-game world message uses `ui/layouts/world_message` +
  `StartWorldMessage`/`QuantWorldMessage`: the layout owns the message surface
  and C++ only checks the native prompt visibility, while ActInt keeps the typed
  text and line timer. The
  surface HUD uses `ui/layouts/hud` + `StartHud`/`QuantHud`: the layout owns
  the indicator/menu/button/panel/IBS surfaces, C++ checks the native info mode,
  while ActInt keeps drawing them. The results pages
  use `ui/layouts/results_chrome`/`results_detail` + `StartResults`/
  `QuantResults`: the layouts draw the ten Place/Prm/NumStr rows, title and
  OK/Back row with `native_text` + `native_center`, while the native iscreen
  keeps running the row/back events. The escave location page and the shop page now consume
  `ui/layouts/escave_chrome`/`escave_shop_chrome` for their bitmap buttons and
  actions, but still draw them through the matching legacy `iScreenObject`
  events/pixels. The shop item list chrome, the escave information panels,
  inventory matrix/button art/counters (drawn by ActInt from the layout-bound
  objects) still use legacy `iScreen`/`actint` drawing; the shop list content,
  PricePanel/right InfoPanel
  rows, inventory item InfoPanel rows, inventory pickup actions, dialog answer
  menu content, time InfoPanel rows and world AI message content are already
  selected/formatted by
  `ui/panels/shop_list.lua`/`shop_price.lua`/`shop_info.lua`/`inventory_info.lua`/`inventory_pickup.lua`/`dialog_answers.lua`/`time_info.lua`/`world_messages.lua`
  but ActInt still draws the menus and panels. The escave PARAMETERS overlay
  content and the function-menu source model (menu type, chrome assets,
  visible rows and row labels) are layout-driven through `ui/layouts/hud`
  `actint_menu` widgets, and the draw implementation is renderer-owned
  (`ui/actint_menu_draw.cpp`); the live native menu objects still supply the
  rows and the call site. The `InfoPanel` draw body is renderer-owned too
  (`ui/actint_panel_draw.cpp`); the live native panel rows keep their pixels
  while the implementation is out of `actint.cpp`. The button, counter and
  indicator draw bodies are renderer-owned in `ui/actint_widget_draw.cpp`.
  The validator checks the rows the live menu exposes; a stale generated menu
  source can omit a source row until it is regenerated from the pinned sources.
- Layout screens keep the press/hide duration and a ten-frame finished-state
  hold, but the legacy `move2screen` horizontal slide itself is not animated.
  The hold currently feels too long after the animation stops; it is recorded
  here for a later timing fix, not changed yet.
- Selection rise uses the legacy height scale and a seven-frame linear step.
  A focus change in the middle of an existing rise uses the fixed step instead
  of recomputing the legacy delta from the current height.
- A viewport slider jumps to the clicked step but does not animate its bar over
  `VOLUME_CHANGE_TIME` and does not track a held drag. Trigger labels swap
  immediately instead of running the legacy ten-frame state scale.
- Right-click on empty main-menu space does nothing, as in the original; other
  screens still use the back fallback for empty-space right clicks.
- Known issue, not fixed: on the current local resources the main-menu labels
  briefly appear at one horizontal position and then move almost immediately to
  another, as if two sources disagree (legacy iscreen geometry versus the
  layout). It may be a resource/data mismatch; reproduce with canonical game
  resources before changing the layout.
- Decorative global-object input is layout-owned for the menu `Bug*` objects:
  the shared `menu_decorations` panel is merged into every menu page and gives
  them the original click priority, animation and world-offset drawing. Other
  legacy global objects keep their native drawing but are not layout targets.
  The native `Bug*` copies are skipped by `DrawGlobalObjects` and by the input
  fallback while the decorations panel is loaded.
- Key capture blinks the appended underscore every eight frames instead of
  following the legacy text-input frame flag, and it only edits the two mixed
  keyboard/gamepad slots that the original controls screen exposed.
- The layout hit test itself uses the 800×600 iscreen coordinates; the scaled
  window conversion is covered by the desktop `mouseprobe` run. The real cursor
  is still drawn by the legacy `XGR_Mouse` path, so its position is only as
  precise as the SDL event conversion.
- `LEG-07` and `LEG-08` are complete: no text parser, compiler or
  `.scr`/`.scb`/`.inc` source feeds the UI, and runtime events dispatch through
  the named action registry. `UI-14` remains about moving the remaining
  `iScreen`/ActInt widgets to the layout renderer.
