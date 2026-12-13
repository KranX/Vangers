-- Internet server list ("iSearch server screen", the 800-offset iscreen). The
-- native screen keeps the server names (element IDs ServerStr0..4 inside
-- List00..04) and running the list/back/update events. The layout maps the same
-- five rows and Up/Update/Down controls as the LAN search page, with the
-- iSearch Back option at 344,451.
return [=[
name = "server_isearch"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
text = "server_isearch.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 1144
y = 451
w = 200
h = 32
text = "server.back"
action = "back"
font = 0
terrain = 2
level = 150
native_object = "Back Option"
focusable = false

[[widgets]]
id = "list0"
kind = "hitbox"
x = 800
y = 100
w = 800
h = 32
action = "list0"
font = 3
space = 1
terrain = 2
level = 150
align = "center"
native_object = "List00"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "list1"
kind = "hitbox"
x = 800
y = 150
w = 800
h = 32
action = "list1"
font = 3
space = 1
terrain = 2
level = 150
align = "center"
native_object = "List01"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "list2"
kind = "hitbox"
x = 800
y = 200
w = 800
h = 32
action = "list2"
font = 3
space = 1
terrain = 2
level = 150
align = "center"
native_object = "List02"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "list3"
kind = "hitbox"
x = 800
y = 250
w = 800
h = 32
action = "list3"
font = 3
space = 1
terrain = 2
level = 150
align = "center"
native_object = "List03"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "list4"
kind = "hitbox"
x = 800
y = 300
w = 800
h = 32
action = "list4"
font = 3
space = 1
terrain = 2
level = 150
align = "center"
native_object = "List04"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "update"
kind = "hitbox"
x = 800
y = 400
w = 800
h = 32
text = "server_isearch.update"
action = "update"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "Update Option"
focusable = false

[[widgets]]
id = "up"
kind = "hitbox"
x = 830
y = 400
w = 200
h = 32
x_ru = 855
text = "server_isearch.up"
action = "up"
font = 0
terrain = 4
level = 150
native_object = "Up Option"
focusable = false

[[widgets]]
id = "down"
kind = "hitbox"
x = 1460
y = 400
w = 140
h = 32
x_ru = 1417
text = "server_isearch.down"
action = "down"
font = 0
terrain = 4
level = 150
native_object = "Down Option"
focusable = false
]=]
