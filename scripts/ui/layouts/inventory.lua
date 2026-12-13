-- Live in-game ActInt inventory overlay. The native dispatcher keeps drawing
-- its IBS background, item matrix, counters and InfoPanel; this layout owns the
-- widget order, geometry and named actions. ActInt keeps the native press
-- state; C++ validates the layout action and forwards the click.
return [=[
name = "inventory"
width = 800
height = 600

[[widgets]]
id = "background"
kind = "panel"
x = 0
y = 0
w = 800
h = 600
focusable = false

[[widgets]]
id = "pickup_weapons"
kind = "panel"
x = 413
y = 4
w = 53
h = 62
action = "pickup_weapons"
focusable = false

[[widgets]]
id = "pickup_items"
kind = "panel"
x = 706
y = 18
w = 56
h = 54
action = "pickup_items"
focusable = false

[[widgets]]
id = "toggle_inventory"
kind = "panel"
x = 726
y = 533
w = 74
h = 67
action = "toggle_inventory"
focusable = false

[[widgets]]
id = "matrix"
kind = "panel"
x = 455
y = 76
w = 290
h = 373
focusable = false

[[widgets]]
id = "item_info"
kind = "panel"
x = 465
y = 464
w = 275
h = 94
focusable = false

[[widgets]]
id = "charge_counter"
kind = "panel"
x = 484
y = 21
w = 210
h = 35
focusable = false
]=]
