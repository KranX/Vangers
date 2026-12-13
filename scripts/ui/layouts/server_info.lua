-- Network server info ("Server Info screen", the 800-offset iscreen). The
-- native screen keeps the server/game values and runs the game list, Hall of
-- Fame, chat, start, player setup, results and disconnect events. The layout
-- owns the labels and the live name/game strings.
return [=[
name = "server_info"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
text = "server_info.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "name_label"
kind = "label"
x = 800
y = 70
w = 800
h = 32
text = "server_info.name"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "ServerStr"
focusable = false

[[widgets]]
id = "server_name"
kind = "label"
x = 800
y = 118
w = 800
h = 32
font = 3
space = 1
terrain = 3
level = 150
align = "center"
native_object = "ServerNameStr"
native_text = true
focusable = false

[[widgets]]
id = "game_label"
kind = "label"
x = 800
y = 166
w = 800
h = 32
text = "server_info.game"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "GameStr"
focusable = false

[[widgets]]
id = "game_name"
kind = "hitbox"
x = 800
y = 214
w = 800
h = 32
action = "game"
font = 3
space = 2
terrain = 3
level = 150
align = "center"
native_object = "GameNameID"
native_text = true
focusable = false

[[widgets]]
id = "hall_of_fame"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
text = "server_info.hall_of_fame"
action = "hall_of_fame"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "HallOfFame Option"
focusable = false

[[widgets]]
id = "player"
kind = "hitbox"
x = 1060
y = 358
w = 280
h = 32
text = "server_info.player"
action = "player"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Player Option"
focusable = false

[[widgets]]
id = "chat"
kind = "hitbox"
x = 910
y = 358
w = 220
h = 32
text = "server_info.chat"
action = "chat"
font = 3
space = 2
terrain = 2
level = 150
native_object = "Chat Option"
focusable = false

[[widgets]]
id = "start_game"
kind = "hitbox"
x = 1416
y = 358
w = 180
h = 32
text = "server_info.start"
action = "start_game"
font = 3
space = 2
terrain = 2
level = 150
native_object = "Game Option"
focusable = false

[[widgets]]
id = "game_info"
kind = "hitbox"
x = 800
y = 406
w = 800
h = 32
text = "server_info.current_game"
action = "game_info"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "GameInfo Option"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 454
w = 800
h = 32
text = "server_info.disconnect"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Back Option"
focusable = false
]=]
