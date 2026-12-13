-- Credits page 3: two centered columns with the K-D Lab logo.
return [=[
name = "credits3"
width = 800
height = 600

[[widgets]]
id = "text_a"
kind = "text"
x = 0
y = 30
w = 800
h = 570
file = "resource/iscreen/text/credits31.txt"
font = 0
space = 2
level = 200
align = "center"
align_offs = -200
focusable = false

[[widgets]]
id = "text_b"
kind = "text"
x = 0
y = 30
w = 800
h = 570
file = "resource/iscreen/text/credits32.txt"
font = 0
space = 2
level = 200
align = "center"
align_offs = 200
focusable = false

[[widgets]]
id = "logo0"
kind = "image"
x = 540
y = 177
w = 120
h = 120
file = "resource/iscreen/bitmap/logo0.bmp"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 324
w = 800
h = 39
text = "credits.back"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
align_offs = 200
focusable = false
]=]
