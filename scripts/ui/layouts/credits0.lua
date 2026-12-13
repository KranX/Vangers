-- Credits page 0: K-D Lab team. Back returns to the hub, More opens page 4.
return [=[
name = "credits0"
width = 800
height = 600

[[widgets]]
id = "text"
kind = "text"
x = 0
y = 20
w = 800
h = 580
file = "resource/iscreen/text/credits1.txt"
font = 0
space = 2
level = 200
align = "center"
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 270
w = 800
h = 39
text = "credits.back"
action = "back"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
align_offs = -330
focusable = false

[[widgets]]
id = "more"
kind = "button"
x = 0
y = 270
w = 800
h = 39
text = "credits.more"
action = "more"
font = 3
space = 2
terrain = 2
level = 150
align = "center"
align_offs = 330
focusable = false
]=]
