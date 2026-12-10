-- Internet host setup ("INet Host screen"). The native iscreen keeps the host
-- name input, proxy trigger and the OK/back/resolve events; the layout maps the
-- HOST rows (100 + 50*n) and the two lower options.
return [=[
name = "server_host"
width = 800
height = 600

[[widgets]]
id = "host_name"
kind = "hitbox"
x = 0
y = 150
w = 800
h = 32
action = "edit_host"
focusable = false

[[widgets]]
id = "proxy"
kind = "hitbox"
x = 0
y = 250
w = 800
h = 32
action = "proxy"
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 140
y = 400
w = 200
h = 32
action = "ok"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 340
y = 400
w = 220
h = 32
action = "back"
focusable = false
]=]
