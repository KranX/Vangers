-- Live in-game ActInt inventory overlay. The native dispatcher keeps drawing
-- its IBS background, item matrix, counters and InfoPanel; this layout owns the
-- widget order, native bindings and named actions. Geometry below is the
-- 800x600 fallback and is hydrated from the live aButton/invMatrix/InfoPanel
-- objects when the inventory opens.
return [=[
name = "inventory"
width = 800
height = 600

[[widgets]]
id = "background"
kind = "legacy_actint"
x = 0
y = 0
w = 800
h = 600
legacy_actint_ibs = 2
focusable = false

[[widgets]]
id = "pickup_weapons"
kind = "legacy_actint"
x = 413
y = 4
w = 53
h = 62
legacy_actint_button = 2001
action = "pickup_weapons"
focusable = false

[[widgets]]
id = "pickup_items"
kind = "legacy_actint"
x = 706
y = 18
w = 56
h = 54
legacy_actint_button = 2002
action = "pickup_items"
focusable = false

[[widgets]]
id = "toggle_inventory"
kind = "legacy_actint"
x = 726
y = 533
w = 74
h = 67
legacy_actint_button = 3
action = "toggle_inventory"
focusable = false

[[widgets]]
id = "matrix"
kind = "legacy_actint"
x = 455
y = 76
w = 290
h = 373
legacy_actint_matrix = 11
focusable = false

[[widgets]]
id = "item_info"
kind = "legacy_actint"
x = 465
y = 464
w = 275
h = 94
legacy_actint_info_panel = 1
focusable = false

[[widgets]]
id = "charge_counter"
kind = "legacy_actint"
x = 484
y = 21
w = 210
h = 35
legacy_actint_counter = 1
focusable = false
]=]
