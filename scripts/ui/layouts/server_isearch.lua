-- Internet server list ("iSearch server screen", the 800-offset iscreen). The
-- native screen keeps drawing the names and running the list/back/update
-- events; the layout maps the same five rows and Up/Update/Down controls as the
-- LAN search page, with the iSearch Back option at 344,451.
return [=[
name = "server_isearch"
width = 1600
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 1144
y = 451
w = 200
h = 32
action = "back"
focusable = false

[[widgets]]
id = "list0"
kind = "hitbox"
x = 800
y = 100
w = 800
h = 32
action = "list0"
focusable = false

[[widgets]]
id = "list1"
kind = "hitbox"
x = 800
y = 150
w = 800
h = 32
action = "list1"
focusable = false

[[widgets]]
id = "list2"
kind = "hitbox"
x = 800
y = 200
w = 800
h = 32
action = "list2"
focusable = false

[[widgets]]
id = "list3"
kind = "hitbox"
x = 800
y = 250
w = 800
h = 32
action = "list3"
focusable = false

[[widgets]]
id = "list4"
kind = "hitbox"
x = 800
y = 300
w = 800
h = 32
action = "list4"
focusable = false

[[widgets]]
id = "up"
kind = "hitbox"
x = 800
y = 400
w = 250
h = 32
action = "up"
focusable = false

[[widgets]]
id = "update"
kind = "hitbox"
x = 1050
y = 400
w = 300
h = 32
action = "update"
focusable = false

[[widgets]]
id = "down"
kind = "hitbox"
x = 1350
y = 400
w = 250
h = 32
action = "down"
focusable = false
]=]
