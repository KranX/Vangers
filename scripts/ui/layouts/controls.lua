-- Controls category menu. Mirrors the original iscreen "Controls screen2":
-- a plain text list over the heightmap that opens the five binding pages.
-- The legacy rows are not selectable objects, so they never rest engraved.
return [=[
name = "controls"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 40
text = "controls.title"
font = 0
terrain = 4
level = 150
align = "center"

[[widgets]]
id = "movement"
kind = "button"
x = 0
y = 95
w = 800
h = 40
text = "controls.movement"
action = "movement"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "utility"
kind = "button"
x = 0
y = 150
w = 800
h = 40
text = "controls.utility"
action = "utility"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "combat"
kind = "button"
x = 0
y = 205
w = 800
h = 40
text = "controls.combat"
action = "combat"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "camera"
kind = "button"
x = 0
y = 260
w = 800
h = 40
text = "controls.camera"
action = "camera"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "misc"
kind = "button"
x = 0
y = 315
w = 800
h = 40
text = "controls.misc"
action = "misc"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 400
w = 800
h = 40
text = "controls.back"
action = "back"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false
]=]
