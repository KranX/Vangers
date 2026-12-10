-- Join-server page ("Server screen", offset 0). The native iscreen still draws
-- the title and runs the original Back/LAN/Internet events, including the
-- server-list search and INet-host transitions. The layout keeps the source
-- rows: Back is at 20,20 in the English build and at 330,393 in the localized
-- build; LAN/Internet are the two centered rows at 170/250.
return [=[
name = "server"
width = 800
height = 600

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
action = "back"
focusable = false

[[widgets]]
id = "lan"
kind = "hitbox"
x = 0
y = 170
w = 800
h = 32
action = "lan"
focusable = false

[[widgets]]
id = "inet"
kind = "hitbox"
x = 0
y = 250
w = 800
h = 32
action = "inet"
focusable = false
]=]
