-- Escave shop chrome. The shop page is the 800-offset iscreen; widgets keep
-- absolute canvas coordinates and the legacy renderer scrolls them with
-- iScreenOffs. Geometry/art are hydrated from the location-specific
-- Button06..Button15 objects, so l0..l6 keep their own shop buttons.
return [=[
name = "escave_shop_chrome"
width = 1600
height = 600

[[widgets]]
id = "weapons"
kind = "image"
legacy_object = "Button06"
x = 886
y = 47
w = 75
h = 75
file = "resource/iscreen/ldata/l0/buttons/bt06.bmp"
action = "weapons"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "mechos"
kind = "image"
legacy_object = "Button07"
x = 974
y = 10
w = 92
h = 50
file = "resource/iscreen/ldata/l0/buttons/bt07.bmp"
action = "mechos"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "items"
kind = "image"
legacy_object = "Button08"
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l0/buttons/bt08.bmp"
action = "items"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "leave"
kind = "image"
legacy_object = "Button09"
x = 860
y = 404
w = 59
h = 64
file = "resource/iscreen/ldata/l0/buttons/bt09.bmp"
action = "leave"
terrain = -1
level = 180
bmp_level = 200
focusable = false

[[widgets]]
id = "prev"
kind = "image"
legacy_object = "Button10"
x = 934
y = 411
w = 60
h = 32
file = "resource/iscreen/ldata/l0/buttons/bt10.bmp"
action = "prev"
terrain = -1
level = 128
bmp_level = 0
focusable = false

[[widgets]]
id = "menu"
kind = "image"
legacy_object = "Button11"
x = 1004
y = 426
w = 52
h = 19
file = "resource/iscreen/ldata/l0/buttons/bt11.bmp"
action = "menu"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "next"
kind = "image"
legacy_object = "Button12"
x = 1066
y = 414
w = 61
h = 30
file = "resource/iscreen/ldata/l0/buttons/bt12.bmp"
action = "next"
terrain = -1
level = 128
bmp_level = 0
focusable = false

[[widgets]]
id = "cancel"
kind = "image"
legacy_object = "Button13"
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l0/buttons/bt13.bmp"
action = "cancel"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "auto"
kind = "image"
legacy_object = "Button14"
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l0/buttons/bt14.bmp"
action = "auto"
terrain = -1
level = 200
bmp_level = 200
focusable = false

[[widgets]]
id = "buy"
kind = "image"
legacy_object = "Button15"
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l0/buttons/bt15.bmp"
action = "buy"
terrain = -1
level = 200
bmp_level = 200
focusable = false
]=]
