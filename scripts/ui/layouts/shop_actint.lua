-- Live escave shop overlay. The page background and the ten bitmap buttons are
-- the iscreen model (`ui/layouts/escave_shop_chrome`); this layout describes the
-- ActInt part: the owned-item matrix, the category/shop list menus, the
-- Price/Info panels and the Avi00 preview surface. The shop list/price content
-- comes from ui/panels; ActInt keeps drawing the native overlay and the layout
-- only owns the surface geometry and actions.
return [=[
name = "shop_actint"
width = 800
height = 600

[[widgets]]
id = "owned_matrix"
kind = "panel"
x = 476
y = 70
w = 307
h = 388
focusable = false

[[widgets]]
id = "avi_preview"
kind = "panel"
x = 61
y = 147
w = 340
h = 255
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
id = "mech_menu"
kind = "panel"
x = 61
y = 147
w = 340
h = 255
focusable = false

[[widgets]]
id = "mech_trigger_menu"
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
id = "description_panel"
kind = "panel"
x = 119
y = 451
w = 223
h = 138
focusable = false

[[widgets]]
id = "shop_info_panel"
kind = "panel"
x = 682
y = 123
w = 104
h = 74
focusable = false

[[widgets]]
id = "shop_message_panel"
kind = "panel"
x = 116
y = 13
w = 580
h = 100
focusable = false
]=]
