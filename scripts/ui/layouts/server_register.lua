-- Host server configuration ("Server Config screen", the 800-offset iscreen).
-- The native screen keeps the name input, the game list, the OK/back/connect
-- events and the event lines. The layout owns the title/labels and binds the
-- live name/game strings to their native objects.
return [=[
name = "server_register"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
text = "register.title"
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
text = "register.name"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "ServerStr"
focusable = false

[[widgets]]
id = "server_name"
kind = "hitbox"
x = 800
y = 118
w = 800
h = 32
action = "edit_name"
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
text = "register.game"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "GameStr"
focusable = false

[[widgets]]
id = "game"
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
id = "ok"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
text = "register.ok"
action = "ok"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Ok Option"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 358
w = 800
h = 32
text = "register.disconnect"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Back Option"
focusable = false
]=]
