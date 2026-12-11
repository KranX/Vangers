-- Chat room ("Chat screen"). The native screen keeps the chat input/scrollback
-- and runs the server-info/start events; the layout maps the title and the two
-- source options. The localized page moves both options (147,549 and 489,550).
return [=[
name = "server_chat"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 32
text = "server_chat.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "server_info"
kind = "hitbox"
x = 104
y = 556
w = 300
h = 32
x_ru = 147
y_ru = 549
text = "server_chat.server_info"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
native_object = "Server Option"
focusable = false

[[widgets]]
id = "start_game"
kind = "hitbox"
x = 504
y = 553
w = 250
h = 32
x_ru = 489
y_ru = 550
text = "server_chat.start"
action = "start_game"
font = 3
space = 2
terrain = 2
level = 150
native_object = "Game Option"
focusable = false
]=]
