-- Player settings ("Configuration screen" and "Configuration screen 2"). The
-- native iscreen keeps the name input, the color trigger and the connect/back
-- events; the layout maps the CFG rows (110 + 40*n) and the Back prompt.
return [=[
name = "server_player"
width = 800
height = 600

[[widgets]]
id = "player_name"
kind = "hitbox"
x = 0
y = 150
w = 800
h = 32
action = "edit_name"
focusable = false

[[widgets]]
id = "color"
kind = "hitbox"
x = 0
y = 230
w = 800
h = 32
action = "color"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 400
w = 800
h = 32
action = "back"
focusable = false
]=]
