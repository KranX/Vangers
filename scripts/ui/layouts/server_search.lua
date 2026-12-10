-- LAN server list ("Search server screen", the 800-offset iscreen). The native
-- screen keeps drawing the server names and running the list/back/update
-- events; the layout maps the five source rows, the Up/Update/Down controls and
-- the language-specific Back option (40,20 English; 320,450 localized).
return [=[
name = "server_search"
width = 1600
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 840
y = 20
w = 300
h = 32
x_ru = 1120
y_ru = 450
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
