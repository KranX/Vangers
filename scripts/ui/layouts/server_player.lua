-- Player settings ("Configuration screen"). The native iscreen keeps the name
-- input, the color trigger state and the connect/back events; this layout owns
-- the title, labels and row geometry. The input and trigger rows read their
-- live display text from the native object (`native_text`), so the current
-- player name and color stay native while the layout draws them.
return [=[
name = "server_player"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 60
w = 800
h = 32
text = "player.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "name_label"
kind = "label"
x = 0
y = 110
w = 800
h = 32
text = "player.name"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "NameStr"
focusable = false

[[widgets]]
id = "player_name"
kind = "hitbox"
x = 0
y = 150
w = 800
h = 32
action = "edit_name"
font = 0
terrain = 3
level = 150
align = "center"
native_object = "PlayerStr"
native_text = true
focusable = false

[[widgets]]
id = "color_label"
kind = "label"
x = 0
y = 190
w = 800
h = 32
text = "player.color"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "ColorStr"
focusable = false

[[widgets]]
id = "color"
kind = "hitbox"
x = 0
y = 230
w = 800
h = 32
action = "color"
font = 0
terrain = 3
level = 150
align = "center"
native_object = "ColorTrig"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 400
w = 800
h = 32
text = "server.back"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Back Option"
focusable = false
]=]
