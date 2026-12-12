-- Credits page 1: Surmap technology and physics. The logo is decorative but
-- keeps the original press animation.
return [=[
name = "credits1"
width = 800
height = 600

[[widgets]]
id = "text_a"
kind = "text"
x = 0
y = 30
w = 800
h = 570
file = "resource/iscreen/text/credits41.txt"
font = 0
space = 2
level = 200
align = "center"
align_offs = 130
focusable = false

[[widgets]]
id = "text_b"
kind = "text"
x = 0
y = 90
w = 800
h = 510
file = "resource/iscreen/text/credits42.txt"
font = 0
space = 2
level = 200
align = "center"
focusable = false

[[widgets]]
id = "logo1"
kind = "image"
x = 39
y = 10
w = 221
h = 69
file = "resource/iscreen/bitmap/logo1.bmp"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 330
w = 800
h = 39
text = "credits.back"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "right"
align_offs = -21
focusable = false
]=]
