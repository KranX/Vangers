# Legacy UI source to new content map

Status: tracking document for UI-14 / LEG-07. Updated 2026-12-11.

The old `.scr`/`.inc` sources are the source of truth. They were deleted from
the working tree by `9f37f69d`; use `git show 9f37f69d^:data/...` to read the
baseline copies. `vangers/bin/actint/*` is a local, untracked runtime copy and
must not be treated as the repository source.

A file is **migrated** when its content can be authored and loaded from
`scripts/ui` or `scripts/data` without reading the legacy DSL. All `.uib`
containers are removed; the remaining partial entries describe native drawing
ownership, not missing source data. A file is **partial** when the new
surfaces/tables exist but part of the native widget drawing still lives in C++.
A file is **pending** when no canonical Lua/TOML replacement exists yet.

## iScreen

| Legacy sources | New canonical content | Status |
| --- | --- | --- |
| `data/iscreen/oftr.scr`, `data/iscreen/oftr2.scr`, `data/iscreen/scripts/mainmenu.scr`, `mainmenu.inc`, `mmenu1.inc`, `mmenu2.inc`, `main.inc` | `scripts/ui/layouts/main_menu.lua`, `options.lua`, `graphics.lua`, `sound.lua`, `controls*.lua`, `intro.lua`, `load_menu.lua`; action modules in `scripts/ui/screens`; labels in `scripts/data/text.lua`; native graph in `scripts/data/iscreen/oftr_{en,ru}.lua` | Migrated as content and source-built native graph; `oftr.uib`/`oftr2.uib` are removed |
| `data/iscreen/scripts/cr_main1.inc`, `cr_main2.inc`, `cr0.inc`..`cr4.inc` | `scripts/ui/layouts/credits.lua`, `credits0.lua`..`credits8.lua` | Migrated |
| `data/iscreen/scripts/bugs.inc` | `scripts/ui/layouts/menu_decorations.lua` | Migrated; native `Bug*` copies are no longer drawn |
| `data/iscreen/scripts/buttons.inc`, `btn00.inc`..`btn07.inc`, `pnl00.inc`..`pnl07.inc` | Shared button/panel widgets across `main_menu`, `options`, `load_menu` and related layouts | Migrated as shared layout fragments; there is no 1:1 file |
| `data/iscreen/scripts/l0.inc`..`l7.inc`, `escave/bt00.inc`..`bt15.inc`, `escave/escave00.inc`..`escave03.inc` | `scripts/ui/layouts/escave.lua`, `escave_chrome.lua`, `escave_shop_chrome.lua`, `shop.lua`, `shop_actint.lua` | Migrated as content; the native iScreen graph is source-built |
| `data/iscreen/scripts/gamescr.inc`, `i_chat.inc` | `scripts/ui/layouts/server_game_params.lua`, `server_chat.lua` | Migrated |
| `data/iscreen/scripts/strings.inc`, `strings1.inc`, `strings2.inc` | `scripts/data/text.lua`, API in `scripts/ui/text.lua` | Migrated |
| `data/iscreen/scripts/vkeys.inc` | C++ key-name table (`iGetKeyNameText`) plus labels in the controls layouts | Stays C++; this is not a content file |
| `data/iscreen/temp.scr` | None | Generated test concatenation, not a source |

The network flow defined in `mainmenu.scr` is covered by `lan.lua`,
`server.lua`, `server_create.lua`, `server_search.lua`, `server_isearch.lua`,
`server_searching.lua`, `server_player.lua`, `server_failed.lua`,
`server_register.lua`, `server_config_failed.lua`, `server_info.lua`,
`server_chat.lua`, `server_select_game.lua`, `server_hall_of_fame.lua`,
`server_game_params.lua`, `server_host.lua`, `server_port.lua`,
`identification.lua`, `results_chrome.lua` and `results_detail.lua`.

## ACS

| Legacy sources | New canonical content | Status |
| --- | --- | --- |
| `data/actint/acs_low.scr`, `acs_low2.scr`, `acs_main.inc`, `acs_str.inc`, `acs_str1.inc`, `acs_str2.inc`, `pause.inc`, `save_scr.inc` | `scripts/ui/layouts/pause.lua`, `pause_game.lua`, `save.lua`, `save_scr01.lua`, `save_scr02.lua`; `src/ui/acs_source_screens.cpp`; `script_ui_acs_parity`, `ui_escave_pause`, `ui_game_pause`, `ui_save` | Migrated. `acs_low*.uib` removed |

## ML datasets

| Legacy sources | New canonical content | Status |
| --- | --- | --- |
| `data/actint/aci_ml.scr`, `aci_ml.inc`, `ml_data0.inc`..`ml_data6.inc` | `scripts/data/ml/escaves.lua`; `src/ui/ml_source.*`, `src/ui/embedded_source.*`; `scripts/tests/122_ui_ml_source.lua`; `ui_hud` reports `ml_source=source` and `ml_parity=ok` | Migrated. Compiled `ml_data_set` remains as the runtime fallback until the `.uib` ML block is deleted |

## ActInt

| Legacy sources | New canonical content | Status |
| --- | --- | --- |
| `data/actint/tutorial.inc` | `scripts/ui/panels/tutorial_prompts.lua` plus `tutorial.*` keys in `scripts/data/text.lua` | Migrated; compiled strings remain the scripting-off fallback |
| `data/actint/a_str.inc`, `a_str1.inc`, `a_str2.inc` | `scripts/data/text.lua`, `scripts/ui/text.lua`; HUD function-menu labels are already there | Partial: not every ActInt string, item name or mech name is in the catalog yet |
| `data/actint/main_l.inc`, `main_h.inc` | `scripts/ui/layouts/hud.lua`, `inventory.lua`, `shop_actint.lua`, `dialog_actint.lua`, `parameters.lua`; panels `shop_list`, `shop_price`, `shop_info`, `inventory_info`, `inventory_pickup`, `dialog_answers`, `time_info`; HUD menus in `scripts/data/actint/menus/{low,high}_{en,ru}.lua`; HUD indicators in `scripts/data/actint/hud_indicators/{low,high}_{en,ru}.lua`; HUD counters in `scripts/data/actint/hud_counters/{low,high}_{en,ru}.lua`; HUD buttons in `scripts/data/actint/hud_buttons/{low,high}_{en,ru}.lua`; InfoPanels in `scripts/data/actint/info_panels/{low,high}_{en,ru}.lua`; matrices in `scripts/data/actint/matrices/{low,high}_{en,ru}.lua`; item prototypes in `scripts/data/actint/items/{low,high}_{en,ru}.lua`; world map/data in `scripts/data/actint/world/{low,high}_{en,ru}.lua`; BML/IBS surfaces and color schemes in `scripts/data/actint/surfaces/{low,high}_{en,ru}.lua`; camera bitmap menus in `scripts/data/actint/bitmaps/{low,high}.lua`; iScreen locations in `scripts/data/actint/locations/{low,high}_{en,ru}.lua`; runtime `src/ui/actint_menu_source.*`, `src/ui/actint_bitmap_source.*`, `src/ui/actint_location_source.*`, `src/ui/actint_indicator_source.*`, `src/ui/actint_counter_source.*`, `src/ui/actint_button_source.*`, `src/ui/actint_panel_source.*`, `src/ui/actint_matrix_source.*`, `src/ui/actint_item_source.*`, `src/ui/actint_world_source.*`, `src/ui/actint_surface_source.*`; draw bodies in `src/ui/actint_menu_draw.cpp`, `src/ui/actint_panel_draw.cpp`, `src/ui/actint_widget_draw.cpp` | Partial: surface geometry, menus, panel rows and the button/counter/indicator primitives are renderer-owned; the game `menuList` entries including the item/teleport submenus, the two iScreen `i_menuList` menus and the four iScreen item menus are rebuilt from generated source data and swapped in place (`ui_hud` reports `menu_source=source` plus `menu_parity=ok`, pinned by `scripts/tests/124_ui_actint_menus.lua`); the camera bitmap menu and its three BML items are rebuilt from generated static fields in place before ActInt init (`ui_hud` reports `bitmap_source=source` plus `bitmap_parity=ok`, pinned by `scripts/tests/133_ui_actint_bitmap_menus.lua`); the four HUD indicators are rebuilt from generated static fields in place (`ui_hud` reports `indicator_source=source` plus `indicator_parity=ok`, pinned by `scripts/tests/125_ui_actint_hud_indicators.lua`); the inventory credits counter is rebuilt from generated static fields in place (`ui_inventory` reports `counter_source=source` plus `counter_parity=ok`, pinned by `scripts/tests/126_ui_actint_hud_counters.lua`); the four top-level HUD buttons are rebuilt from generated static fields and BML headers in place before ActInt init (`ui_hud` and `ui_inventory` report `button_source=source` plus `button_parity=ok`, pinned by `scripts/tests/127_ui_actint_hud_buttons.lua`); the three ActInt InfoPanels (inventory info, time and parameters) are rebuilt from generated static fields in place before ActInt init (`ui_hud` and `ui_inventory` report `panel_source=source` plus `panel_parity=ok`, pinned by `scripts/tests/128_ui_actint_info_panels.lua`); the game and iScreen `invMatrix` prototypes are rebuilt from generated static fields and cell grids in place before ActInt init (`ui_hud` and `ui_inventory` report `matrix_source=source` plus `matrix_parity=ok`, pinned by `scripts/tests/129_ui_actint_matrices.lua`); the 78 game and 78 iScreen `invItem` prototypes are rebuilt from generated static fields in place before ActInt init (`ui_hud` and `ui_inventory` report `item_source=source` plus `item_parity=ok`, pinned by `scripts/tests/130_ui_actint_items.lua`); the world map, map name table and 10 world nodes are rebuilt from generated static fields in place before ActInt init (`ui_hud` and `ui_inventory` report `world_source=source` plus `world_parity=ok`, pinned by `scripts/tests/131_ui_actint_world.lua`); the BML/IBS surfaces and the two color schemes are rebuilt from generated static fields in place before ActInt init (`ui_hud` and `ui_inventory` report `surface_source=source` plus `surface_parity=ok`, pinned by `scripts/tests/132_ui_actint_surfaces.lua`); the eight iScreen escave locations are rebuilt from generated static fields in place before ActInt init (`ui_hud` reports `location_source=source` plus `location_parity=ok`, pinned by `scripts/tests/134_ui_actint_locations.lua`); all ActInt data is source-first and the four ActInt `.uib` containers are removed; only the iScreen containers remain for the native scene |
| `data/actint/actint.inc` | The same HUD/inventory/shop/dialog layouts and panels; function menus in `hud.lua` (`actint_menu`); generated menu rows in `scripts/data/actint/menus/` and camera bitmap menus in `scripts/data/actint/bitmaps/` | Partial: the item submenu and bitmap menu graphs are source-first, while the native button bindings are still built from `.uib` |
| `data/actint/aci_iscr.inc` | `inventory.lua`, `shop_actint.lua`, `dialog_actint.lua`, `hud.lua` and the item/mech panels; generated iScreen item/matrix/menu/panel/location data in `scripts/data/actint/` | Migrated as source-first content: all iScreen ActInt data blocks are rebuilt in place before ActInt init; the native iScreen scene comes from the generated `scripts/data/iscreen/oftr_{en,ru}.lua`, not from `.uib` |
| `data/actint/item_prm.inc`, `data/actint/mech_prm.inc` | `scripts/data/actint/parameters.lua`; `src/ui/actint_prm_source.*`; `scripts/tests/123_ui_actint_parameters.lua` | Migrated as source-first content: `vangers_ui_content_ir --emit-lua prm actint/aci_low.scr scripts/data/actint/parameters.lua` generates the item ids, matrix types and fixed `pData` slots; `LoadSourceActIntParameters` applies them at ActInt startup and `ui_hud` reports `prm_source=source` plus `prm_parity=ok`. The source parameters are now the only data path. |
| `data/actint/items.inc` | Future shared item name/metadata table | Pending |
| `data/actint/escaves.inc` | Future location/world table | Pending |
| Remaining `main_l.inc`/`main_h.inc` object tables | Future item/mech/matrix/InfoPanel/counter/indicator source model or data tables | Pending |
| Remaining `actint.inc` object definitions and color schemes | Layout/TOML data or C++ constants, depending on ownership | Pending |
| `data/actint/aci_low.scr`, `aci_low2.scr`, `aci_hi.scr`, `aci_hi2.scr` | Entry include files, not a second content source | Pending; they disappear after all includes are covered |
| `data/actint/aci_ev.inc`, `a_consts.h`, `aci_evnt.h`, `acsconst.h`, `mlconsts.h` | C++ constants/headers | Stay C++; not content |

`data/actint/aci_low.scb` is an old compiled artifact and is not a source.

## Compiled `.uib` containers

None remain. `resource/iscreen/oftr.uib`/`oftr2.uib` are removed: the native
iScreen graph is generated into `scripts/data/iscreen/oftr_{en,ru}.lua` from the
pinned `data/iscreen/oftr*.scr` sources (`9f37f69d^`). The complete 68-file
include closure, the 64 shared files, the four EN/RU source pairs and the
generated output sizes are recorded in
[`ui-content-baseline.md`](ui-content-baseline.md#iscreen-source-closure-and-enru-delta).
The ActInt containers
(`aci_low.uib`, `aci_low2.uib`, `aci_hi.uib`, `aci_hi2.uib`) and the
`acs_low*.uib` pause/save containers were removed earlier. The dev-only
`vangers_ui_content_ir` keeps `native_actint_loader.cpp`,
`native_actint_screens.cpp`, `native_screen_loader.cpp` and `native_ui_stream.*`
for parsing those pinned legacy sources.

## Follow-up tasks

### ML-01: split the escave ML datasets into per-escave files

Status: deferred (recorded 2026-12-10; do not change the current single file
yet).

Today all eight datasets are embedded in one generated file,
`scripts/data/ml/escaves.lua`. Prefer one file per escave (the seven escaves
plus the empty Spobs set), with a shared schema and a loader that reads and
aggregates every per-escave file. The generator
(`vangers_ui_content_ir --emit-lua ml`) and `122_ui_ml_source.lua` need to
iterate the split files, while `ui_hud` must keep reporting `ml_source=source`
and `ml_parity=ok`. Keep the dataset IDs and the generated values unchanged so
this is a file-layout refactor, not a data change.

### ML-02: retire the compiled ML fallback

After the ActInt `.uib` ML block is removed, delete the compiled
`ml_data_set` loading path and `repair_bzone_speech_unlocks()` from
`src/actint/actintml.cpp`, and make the source-first loader mandatory.
