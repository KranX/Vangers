-- "Create server screen": the native iscreen draws the cannot-create title and
-- runs the Back event; the layout owns the source Back option at 20,20.
return [=[
name = "server_create"
width = 800
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 20
y = 20
w = 300
h = 32
action = "back"
focusable = false
]=]
