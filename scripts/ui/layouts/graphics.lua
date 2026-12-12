-- Graphics options. The legacy screen is a text list over the heightmap:
-- label/value pairs for tutorial tips, resolution, FPS, deformation, terrain
-- keeping and fullscreen. Values are filled by the C++ renderer from the
-- legacy option table; actions toggle the matching option.
return [=[
name = "graphics"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 40
text = "graphics.title"
font = 0
terrain = 4
level = 150
align = "center"

[[widgets]]
id = "tutorial_label"
kind = "label"
x = 90
x_ru = 85
y = 50
w = 450
h = 40
text = "graphics.tips"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "tutorial"
kind = "button"
x = 600
x_ru = 614
y = 50
w = 180
h = 40
text = "graphics.on"
alt_text = "graphics.off"
action = "toggle_tutorial"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "resolution_label"
kind = "label"
x = 90
y = 100
w = 450
h = 40
text = "graphics.screen"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "resolution"
kind = "button"
x = 600
y = 100
w = 180
h = 40
text = "graphics.res_800"
alt_text = "graphics.res_hd"
action = "cycle_resolution"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "fps_label"
kind = "label"
x = 90
x_ru = 85
y = 150
w = 450
h = 40
text = "graphics.fps"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "fps"
kind = "button"
x = 600
x_ru = 614
y = 150
w = 180
h = 40
text = "graphics.fps20"
alt_text = "graphics.fps60"
action = "toggle_fps"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "deform_label"
kind = "label"
x = 90
y = 200
w = 450
h = 40
text = "graphics.deform"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "deform"
kind = "button"
x = 600
x_ru = 615
y = 200
w = 180
h = 40
text = "graphics.on"
alt_text = "graphics.off"
action = "toggle_deform"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "keep_label"
kind = "label"
x = 90
x_ru = 85
y = 250
w = 450
h = 40
text = "graphics.keep"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "keep"
kind = "button"
x = 600
x_ru = 614
y = 250
w = 180
h = 40
text = "graphics.on"
alt_text = "graphics.off"
action = "toggle_keep"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "fullscreen_label"
kind = "label"
x = 90
x_ru = 85
y = 300
w = 450
h = 40
text = "graphics.fullscreen"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "fullscreen"
kind = "button"
x = 600
x_ru = 614
y = 300
w = 180
h = 40
text = "graphics.off"
alt_text = "graphics.on"
action = "toggle_fullscreen"
focusable = false
font = 3
terrain = 4
level = 150
space = 2

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 400
w = 800
h = 40
text = "graphics.back"
action = "back"
focusable = false
font = 3
terrain = 2
level = 150
space = 5
align = "center"
]=]
