-- Network server info ("Server Info screen", the 800-offset iscreen). The
-- native screen keeps the server/game values and runs the game list, Hall of
-- Fame, chat, start, player setup, results and disconnect events; the layout
-- maps the MSERVER rows (70 + 48*n) and the three side-by-side options.
return [=[
name = "server_info"
width = 1600
height = 600

[[widgets]]
id = "game_name"
kind = "hitbox"
x = 800
y = 214
w = 800
h = 32
action = "game"
focusable = false

[[widgets]]
id = "hall_of_fame"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
action = "hall_of_fame"
focusable = false

[[widgets]]
id = "chat"
kind = "hitbox"
x = 840
y = 358
w = 220
h = 32
action = "chat"
focusable = false

[[widgets]]
id = "player"
kind = "hitbox"
x = 1060
y = 358
w = 280
h = 32
action = "player"
focusable = false

[[widgets]]
id = "start_game"
kind = "hitbox"
x = 1340
y = 358
w = 260
h = 32
action = "start_game"
focusable = false

[[widgets]]
id = "game_info"
kind = "hitbox"
x = 800
y = 406
w = 800
h = 32
action = "game_info"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 454
w = 800
h = 32
action = "back"
focusable = false
]=]
