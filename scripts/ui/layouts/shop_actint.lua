-- Live escave shop overlay. The page background and the ten bitmap buttons are
-- the iscreen model (`ui/layouts/escave_shop_chrome`); this layout describes the
-- ActInt part: the owned-item matrix, the category/shop list menus, the
-- Price/Info panels and the native Avi00 preview hit box. Everything is
-- hydrated from the live fncMenu/invMatrix/InfoPanel/iScreenObject objects, so
-- geometry and art stay native.
return [=[
name = "shop_actint"
width = 800
height = 600

[[widgets]]
id = "owned_matrix"
kind = "legacy_actint"
x = 476
y = 70
w = 307
h = 388
legacy_actint_matrix = 11
focusable = false

[[widgets]]
id = "avi_preview"
kind = "legacy_actint"
x = 61
y = 147
w = 340
h = 255
legacy_actint_avi = 1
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
id = "mech_menu"
kind = "legacy_actint"
x = 61
y = 147
w = 340
h = 255
legacy_actint_menu = 1
focusable = false

[[widgets]]
id = "mech_trigger_menu"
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
id = "description_panel"
kind = "legacy_actint"
x = 119
y = 451
w = 223
h = 138
legacy_actint_panel_type = 3
focusable = false

[[widgets]]
id = "shop_info_panel"
kind = "legacy_actint"
x = 682
y = 123
w = 104
h = 74
legacy_actint_panel_type = 4
focusable = false

[[widgets]]
id = "shop_message_panel"
kind = "legacy_actint"
x = 116
y = 13
w = 580
h = 100
legacy_actint_panel_type = 2
focusable = false
]=]
