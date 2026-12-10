-- Chat room ("Chat screen"). The native screen keeps the chat input/scrollback
-- and runs the server-info/start events; the layout maps the two source
-- options. The page uses block_global_obj, so the menu bugs stay visible.
return [=[
name = "server_chat"
width = 800
height = 600

[[widgets]]
id = "server_info"
kind = "hitbox"
x = 20
y = 540
w = 300
h = 32
action = "back"
focusable = false

[[widgets]]
id = "start_game"
kind = "hitbox"
x = 360
y = 540
w = 300
h = 32
action = "start_game"
focusable = false
]=]
