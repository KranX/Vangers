-- "Create server screen": the native iscreen runs the Back event; the layout
-- owns the cannot-create title and the source Back option at 20,20.
return [=[
name = "server_create"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 0
w = 800
h = 32
text = "create_failed.title"
font = 0
terrain = 4
level = 150
align = "center"
align_y = "center"
align_offs_y = -100
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 20
y = 20
w = 300
h = 32
text = "server.back"
action = "back"
font = 0
terrain = 2
level = 150
native_object = "Back Option"
focusable = false
]=]
