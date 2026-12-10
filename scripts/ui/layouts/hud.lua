-- Live in-game surface HUD. The native ActInt dispatcher keeps drawing the
-- indicators, menus, buttons, counters, InfoPanels and IBS backdrop; this
-- layout owns their surface geometry and optional indicator set. Absent
-- indicators are still listed as 1x1 panels; C++ only checks the native
-- info-mode state.
return [=[
name = "hud"
width = 800
height = 600

[[widgets]]
id = "background"
kind = "panel"
x = 4
y = 7
w = 592
h = 585
focusable = false

[[widgets]]
id = "indicator_load"
kind = "panel"
x = 17
y = 547
w = 48
h = 48
focusable = false

[[widgets]]
id = "indicator_energy"
kind = "panel"
x = 17
y = 8
w = 48
h = 48
focusable = false

[[widgets]]
id = "indicator_device"
kind = "panel"
x = 552
y = 5
w = 48
h = 48
focusable = false

[[widgets]]
id = "indicator_spiral"
kind = "panel"
x = 553
y = 547
w = 48
h = 48
focusable = false

[[widgets]]
id = "indicator_zero"
kind = "panel"
x = 0
y = 0
w = 1
h = 1
focusable = false

[[widgets]]
id = "indicator_one"
kind = "panel"
x = 0
y = 0
w = 1
h = 1
focusable = false

[[widgets]]
id = "indicator_jump"
kind = "panel"
x = 0
y = 0
w = 1
h = 1
focusable = false

[[widgets]]
id = "indicator_weapon"
kind = "panel"
x = 0
y = 0
w = 1
h = 1
focusable = false

[[widgets]]
id = "category_menu"
kind = "panel"
x = 606
y = 64
w = 179
h = 234
focusable = false

[[widgets]]
id = "world_menu"
kind = "panel"
x = 606
y = 64
w = 179
h = 234
focusable = false

[[widgets]]
id = "function_menu"
kind = "panel"
x = 617
y = 310
w = 177
h = 222
focusable = false

[[widgets]]
id = "weapons_menu"
kind = "panel"
x = 484
y = 48
w = 152
h = 193
focusable = false

[[widgets]]
id = "items_menu"
kind = "panel"
x = 484
y = 48
w = 152
h = 193
focusable = false

[[widgets]]
id = "mech_list_menu"
kind = "panel"
x = 484
y = 48
w = 152
h = 193
focusable = false

[[widgets]]
id = "item_list_menu"
kind = "panel"
x = 484
y = 48
w = 152
h = 193
focusable = false

[[widgets]]
id = "inventory_button"
kind = "panel"
x = 726
y = 533
w = 74
h = 67
focusable = false

[[widgets]]
id = "map_button"
kind = "panel"
x = 634
y = 530
w = 64
h = 67
focusable = false

[[widgets]]
id = "time_panel"
kind = "panel"
x = 622
y = 7
w = 146
h = 45
focusable = false

[[widgets]]
id = "parameters_panel"
kind = "panel"
x = 0
y = 0
w = 1
h = 1
focusable = false
]=]
