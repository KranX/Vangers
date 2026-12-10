-- Host server configuration ("Server Config screen", the 800-offset iscreen).
-- The native screen keeps the name input, the game list, the OK/back/connect
-- events and the event lines; the layout maps the MSERVER rows (70 + 48*n).
return [=[
name = "server_register"
width = 1600
height = 600

[[widgets]]
id = "server_name"
kind = "hitbox"
x = 800
y = 118
w = 800
h = 32
action = "edit_name"
focusable = false

[[widgets]]
id = "game"
kind = "hitbox"
x = 800
y = 214
w = 800
h = 32
action = "game"
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
action = "ok"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 358
w = 800
h = 32
action = "back"
focusable = false
]=]
