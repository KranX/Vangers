-- Join-server page ("Server screen", offset 0). The native iscreen still runs
-- the original Back/LAN/Internet events, including the server-list search and
-- INet-host transitions. The layout owns the title and the three source rows:
-- Back is at 20,20 in the English build and at 330,393 in the localized build;
-- LAN/Internet are the two centered rows at 170/250. Each row binds to its
-- native object so the live selection/press state stays original.
return [=[
name = "server"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 60
w = 800
h = 32
text = "server.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 20
y = 20
w = 300
h = 32
x_ru = 330
y_ru = 393
w_ru = 300
h_ru = 32
text = "server.back"
action = "back"
font = 0
terrain = 2
level = 150
native_object = "Back Option"
focusable = false

[[widgets]]
id = "lan"
kind = "hitbox"
x = 0
y = 170
w = 800
h = 32
text = "server.lan"
action = "lan"
font = 1
terrain = 2
level = 150
align = "center"
native_object = "LAN Option"
focusable = false

[[widgets]]
id = "inet"
kind = "hitbox"
x = 0
y = 250
w = 800
h = 32
text = "server.inet"
action = "inet"
font = 1
terrain = 2
level = 150
align = "center"
native_object = "Inet Option"
focusable = false
]=]
