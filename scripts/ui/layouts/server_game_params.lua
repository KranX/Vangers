-- Game parameters ("Game Params 0..4", the 800-offset iscreen). All five
-- variants share the PARAMS rows (80 + 40*n) and the OK/Cancel row; the native
-- trigger/list objects decide which parameter was clicked. The layout maps the
-- shared rows, so unused rows simply forward the click to the native page,
-- which ignores it when the active variant has no control there.
return [=[
name = "server_game_params"
width = 1600
height = 600

[[widgets]]
id = "param0"
kind = "hitbox"
x = 800
y = 80
w = 800
h = 32
action = "param0"
focusable = false

[[widgets]]
id = "param1"
kind = "hitbox"
x = 800
y = 120
w = 800
h = 32
action = "param1"
focusable = false

[[widgets]]
id = "param2"
kind = "hitbox"
x = 800
y = 160
w = 800
h = 32
action = "param2"
focusable = false

[[widgets]]
id = "param3"
kind = "hitbox"
x = 800
y = 200
w = 800
h = 32
action = "param3"
focusable = false

[[widgets]]
id = "param4"
kind = "hitbox"
x = 800
y = 240
w = 800
h = 32
action = "param4"
focusable = false

[[widgets]]
id = "param5"
kind = "hitbox"
x = 800
y = 280
w = 800
h = 32
action = "param5"
focusable = false

[[widgets]]
id = "param6"
kind = "hitbox"
x = 800
y = 320
w = 800
h = 32
action = "param6"
focusable = false

[[widgets]]
id = "param7"
kind = "hitbox"
x = 800
y = 360
w = 800
h = 32
action = "param7"
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 940
y = 410
w = 170
h = 32
action = "ok"
focusable = false

[[widgets]]
id = "cancel"
kind = "hitbox"
x = 1110
y = 410
w = 280
h = 32
action = "cancel"
focusable = false
]=]
