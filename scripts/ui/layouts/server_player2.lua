-- Player settings ("Configuration screen 2"). Same rows and events as
-- server_player, but the second native page uses the small HD font (font 3,
-- space 2) for the name/color block.
return [=[
name = "server_player2"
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
font = 3
space = 2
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
font = 3
space = 2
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
font = 3
space = 2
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
font = 3
space = 2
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
