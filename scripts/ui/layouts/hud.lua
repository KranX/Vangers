-- Live in-game surface HUD. The native ActInt dispatcher keeps drawing the
-- indicators, menus, buttons, counters, InfoPanels and IBS backdrop; this
-- layout binds them by native ID/type so the layout owns the structure and hit
-- boxes. The optional indicator IDs cover the full game's HUD set; absent
-- widgets are skipped when the live dispatcher does not expose them.
return [=[
name = "hud"
width = 800
height = 600

[[widgets]]
id = "background"
kind = "legacy_actint"
x = 4
y = 7
w = 592
h = 585
legacy_actint_ibs = 1
focusable = false

[[widgets]]
id = "indicator_load"
kind = "legacy_actint"
x = 17
y = 547
w = 48
h = 48
legacy_actint_indicator = 3
focusable = false

[[widgets]]
id = "indicator_energy"
kind = "legacy_actint"
x = 17
y = 8
w = 48
h = 48
legacy_actint_indicator = 2
focusable = false

[[widgets]]
id = "indicator_device"
kind = "legacy_actint"
x = 552
y = 5
w = 48
h = 48
legacy_actint_indicator = 6
focusable = false

[[widgets]]
id = "indicator_spiral"
kind = "legacy_actint"
x = 553
y = 547
w = 48
h = 48
legacy_actint_indicator = 7
focusable = false

[[widgets]]
id = "indicator_zero"
kind = "legacy_actint"
x = 0
y = 0
w = 1
h = 1
legacy_actint_indicator = 0
focusable = false

[[widgets]]
id = "indicator_one"
kind = "legacy_actint"
x = 0
y = 0
w = 1
h = 1
legacy_actint_indicator = 1
focusable = false

[[widgets]]
id = "indicator_jump"
kind = "legacy_actint"
x = 0
y = 0
w = 1
h = 1
legacy_actint_indicator = 4
focusable = false

[[widgets]]
id = "indicator_weapon"
kind = "legacy_actint"
x = 0
y = 0
w = 1
h = 1
legacy_actint_indicator = 5
focusable = false

[[widgets]]
id = "category_menu"
kind = "legacy_actint"
x = 606
y = 64
w = 179
h = 234
legacy_actint_menu = 10
focusable = false

[[widgets]]
id = "world_menu"
kind = "legacy_actint"
x = 606
y = 64
w = 179
h = 234
legacy_actint_menu = 1
focusable = false

[[widgets]]
id = "function_menu"
kind = "legacy_actint"
x = 617
y = 310
w = 177
h = 222
legacy_actint_menu = 2
focusable = false

[[widgets]]
id = "weapons_menu"
kind = "legacy_actint"
x = 484
y = 48
w = 152
h = 193
legacy_actint_menu = 14
focusable = false

[[widgets]]
id = "items_menu"
kind = "legacy_actint"
x = 484
y = 48
w = 152
h = 193
legacy_actint_menu = 11
focusable = false

[[widgets]]
id = "mech_list_menu"
kind = "legacy_actint"
x = 484
y = 48
w = 152
h = 193
legacy_actint_menu = 13
focusable = false

[[widgets]]
id = "item_list_menu"
kind = "legacy_actint"
x = 484
y = 48
w = 152
h = 193
legacy_actint_menu = 12
focusable = false

[[widgets]]
id = "inventory_button"
kind = "legacy_actint"
x = 726
y = 533
w = 74
h = 67
legacy_actint_button = 3
focusable = false

[[widgets]]
id = "map_button"
kind = "legacy_actint"
x = 634
y = 530
w = 64
h = 67
legacy_actint_button = 5
focusable = false

[[widgets]]
id = "time_panel"
kind = "legacy_actint"
x = 622
y = 7
w = 146
h = 45
legacy_actint_panel_type = 4
focusable = false

[[widgets]]
id = "parameters_panel"
kind = "legacy_actint"
x = 0
y = 0
w = 1
h = 1
legacy_actint_panel_type = 5
focusable = false
]=]
