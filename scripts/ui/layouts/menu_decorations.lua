-- Menu decorations: the eleven global Bug* objects from the original iscreen.
-- They are merged into every menu page as image widgets, so the layout owns
-- their geometry, bitmap and click animation while `DrawGlobalObjects` stops
-- drawing the native copies. The hit box keeps the full visual span (the source
-- object auto-sizes 15 px to the left by its shadow), while `obj_x` keeps the
-- original object position for the bitmap renderer.
return [=[
name = "menu_decorations"
width = 1600
height = 600

[[widgets]]
id = "Bug00"
kind = "image"
x = 40
y = 402
w = 71
h = 57
obj_x = 55
file = "resource/iscreen/bitmap/bug00.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug01"
kind = "image"
x = 0
y = 474
w = 63
h = 57
obj_x = 7
file = "resource/iscreen/bitmap/bug01.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug02"
kind = "image"
x = 79
y = 496
w = 65
h = 52
obj_x = 94
file = "resource/iscreen/bitmap/bug02.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug03"
kind = "image"
x = 318
y = 541
w = 67
h = 48
obj_x = 333
file = "resource/iscreen/bitmap/bug03.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug04"
kind = "image"
x = 408
y = 532
w = 63
h = 50
obj_x = 423
file = "resource/iscreen/bitmap/bug04.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug05"
kind = "image"
x = 617
y = 501
w = 72
h = 52
obj_x = 632
file = "resource/iscreen/bitmap/bug05.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug06"
kind = "image"
x = 696
y = 490
w = 70
h = 46
obj_x = 711
file = "resource/iscreen/bitmap/bug06.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug07"
kind = "image"
x = 834
y = 489
w = 68
h = 57
obj_x = 849
file = "resource/iscreen/bitmap/bug07.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug08"
kind = "image"
x = 1139
y = 538
w = 66
h = 48
obj_x = 1154
file = "resource/iscreen/bitmap/bug08.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug09"
kind = "image"
x = 1359
y = 481
w = 63
h = 53
obj_x = 1374
file = "resource/iscreen/bitmap/bug09.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false

[[widgets]]
id = "Bug10"
kind = "image"
x = 1432
y = 478
w = 72
h = 45
obj_x = 1447
file = "resource/iscreen/bitmap/bug10.bmp"
bmp_level = 0
shadow_size = 15
level = 128
press_scale = -200
focusable = false
]=]
