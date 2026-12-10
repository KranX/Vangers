-- Port setup ("Port screen"). The native iscreen keeps the port input and the
-- default/back events; the layout maps the input row and the two options, whose
-- positions differ between the English and localized builds.
return [=[
name = "server_port"
width = 800
height = 600

[[widgets]]
id = "port"
kind = "hitbox"
x = 0
y = 189
w = 800
h = 32
action = "edit_port"
focusable = false

[[widgets]]
id = "default"
kind = "hitbox"
x = 40
y = 290
w = 260
h = 32
action = "default"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 380
y = 290
w = 340
h = 32
action = "back"
focusable = false
]=]
