-- Identification screen (both the single-player and multiplayer variants).
-- The native iScreen keeps the name/password input, the color trigger and the
-- connect/back events. This layout owns the title, labels, prompt rows and hit
-- boxes; the input and color rows read their live display string from the
-- native object with `native_text`, so typing and the trigger state stay
-- original.
return [=[
name = "identification"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 30
w = 800
h = 32
text = "identification.title"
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
id = "password_label"
kind = "label"
x = 0
y = 270
w = 800
h = 32
text = "identification.password"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "PassStr"
focusable = false

[[widgets]]
id = "password"
kind = "hitbox"
x = 0
y = 310
w = 800
h = 32
action = "edit_password"
font = 3
space = 2
terrain = 3
level = 150
align = "center"
native_object = "PassInStr"
native_text = true
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 0
y = 350
w = 800
h = 32
text = "failed.ok"
action = "ok"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Ok Option"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 390
w = 800
h = 32
text = "server.back"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
native_object = "Back Option"
focusable = false

[[widgets]]
id = "cancel"
kind = "label"
x = 0
y = 430
w = 800
h = 32
text = "searching.cancel"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "CancelHint"
focusable = false
]=]
