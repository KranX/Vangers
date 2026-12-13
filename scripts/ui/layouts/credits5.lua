-- Credits page 5: community and re-release.
return [=[
name = "credits5"
width = 800
height = 600

[[widgets]]
id = "text"
kind = "text"
x = 0
y = 110
w = 800
h = 490
file = "resource/iscreen/text/credits6.txt"
font = 0
space = 2
level = 200
align = "center"
focusable = false

[[widgets]]
id = "logo1"
kind = "image"
x = 250
y = 10
w = 300
h = 100
file = "resource/iscreen/bitmap/community.bmp"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 30
w = 800
h = 39
text = "credits.back"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "right"
align_offs = -31
focusable = false
]=]
