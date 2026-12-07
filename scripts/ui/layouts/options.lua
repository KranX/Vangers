-- Options screen II. Same heightmap text and 800x600 positions as the legacy
-- screen; Graphics and Sound have their own layouts, Controls still hands off
-- to the legacy page.
return [=[
name = "options"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 40
text = "options.title"
font = 0
terrain = 4
level = 150
align = "center"

[[widgets]]
id = "graphics"
kind = "button"
x = 0
y = 135
w = 800
h = 40
text = "options.graphics"
action = "graphics"
font = 1
terrain = 2
level = 150
align = "center"

[[widgets]]
id = "sound"
kind = "button"
x = 0
y = 210
w = 800
h = 40
text = "options.sound"
action = "sound"
font = 1
terrain = 2
level = 150
align = "center"

[[widgets]]
id = "controls"
kind = "button"
x = 0
y = 285
w = 800
h = 40
text = "options.controls"
action = "controls"
font = 1
terrain = 2
level = 150
align = "center"

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 400
w = 800
h = 40
text = "options.main_menu"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
]=]