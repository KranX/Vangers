-- Escave shop chrome. The ten bitmap buttons carry their l0..l6 geometry and
-- art from the old `LocScreenXXShop` source blocks as explicit `variants`.
-- Widgets keep absolute canvas coordinates (the source local x plus the 800
-- page offset for Button06..12); the renderer selects the variant by
-- `curLocData->ID`. The shop's mechos sign exists only in l0/l2/l5, so the
-- other locations simply have no variant for it and the widget is hidden.
return [=[
name = "escave_shop_chrome"
width = 1600
height = 600


[[widgets]]
id = "weapons"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 886
y = 47
w = 75
h = 75
file = "resource/iscreen/ldata/l0/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 886
y = 47
w = 74
h = 75
file = "resource/iscreen/ldata/l1/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 886
y = 47
w = 74
h = 75
file = "resource/iscreen/ldata/l2/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 879
y = 47
w = 81
h = 75
file = "resource/iscreen/ldata/l3/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 880
y = 47
w = 82
h = 79
file = "resource/iscreen/ldata/l4/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 886
y = 47
w = 75
h = 75
file = "resource/iscreen/ldata/l5/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 886
y = 47
w = 75
h = 75
file = "resource/iscreen/ldata/l6/buttons/bt06.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "mechos"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 974
y = 10
w = 92
h = 50
file = "resource/iscreen/ldata/l0/buttons/bt07.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 975
y = 10
w = 91
h = 50
file = "resource/iscreen/ldata/l2/buttons/bt07.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 974
y = 10
w = 92
h = 50
file = "resource/iscreen/ldata/l5/buttons/bt07.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "items"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l0/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l1/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l2/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l3/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l4/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l5/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 1087
y = 47
w = 70
h = 80
file = "resource/iscreen/ldata/l6/buttons/bt08.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "leave"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 860
y = 404
w = 59
h = 64
file = "resource/iscreen/ldata/l0/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 1
x = 860
y = 404
w = 59
h = 64
file = "resource/iscreen/ldata/l1/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 2
x = 869
y = 447
w = 67
h = 59
file = "resource/iscreen/ldata/l2/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 3
x = 869
y = 447
w = 67
h = 59
file = "resource/iscreen/ldata/l3/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 4
x = 869
y = 447
w = 67
h = 59
file = "resource/iscreen/ldata/l4/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 5
x = 836
y = 418
w = 91
h = 78
file = "resource/iscreen/ldata/l5/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 6
x = 836
y = 418
w = 91
h = 78
file = "resource/iscreen/ldata/l6/buttons/bt09.bmp"
level = 180
bmp_level = 200

[[widgets]]
id = "prev"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 934
y = 411
w = 60
h = 32
file = "resource/iscreen/ldata/l0/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 1
x = 934
y = 411
w = 60
h = 32
file = "resource/iscreen/ldata/l1/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 2
x = 940
y = 422
w = 52
h = 30
file = "resource/iscreen/ldata/l2/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 3
x = 940
y = 420
w = 52
h = 32
file = "resource/iscreen/ldata/l3/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 4
x = 940
y = 418
w = 52
h = 34
file = "resource/iscreen/ldata/l4/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 5
x = 935
y = 426
w = 60
h = 26
file = "resource/iscreen/ldata/l5/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 6
x = 935
y = 426
w = 60
h = 26
file = "resource/iscreen/ldata/l6/buttons/bt10.bmp"
level = 128
bmp_level = 0

[[widgets]]
id = "menu"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 1004
y = 426
w = 52
h = 19
file = "resource/iscreen/ldata/l0/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 1004
y = 426
w = 52
h = 19
file = "resource/iscreen/ldata/l1/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 1006
y = 414
w = 45
h = 38
file = "resource/iscreen/ldata/l2/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 1007
y = 414
w = 44
h = 38
file = "resource/iscreen/ldata/l3/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 1006
y = 414
w = 50
h = 38
file = "resource/iscreen/ldata/l4/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 1011
y = 423
w = 32
h = 28
file = "resource/iscreen/ldata/l5/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 1011
y = 423
w = 32
h = 28
file = "resource/iscreen/ldata/l6/buttons/bt11.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "next"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 1066
y = 414
w = 61
h = 30
file = "resource/iscreen/ldata/l0/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 1
x = 1066
y = 414
w = 61
h = 30
file = "resource/iscreen/ldata/l1/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 2
x = 1065
y = 424
w = 55
h = 29
file = "resource/iscreen/ldata/l2/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 3
x = 1065
y = 423
w = 55
h = 30
file = "resource/iscreen/ldata/l3/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 4
x = 1065
y = 419
w = 55
h = 34
file = "resource/iscreen/ldata/l4/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 5
x = 1067
y = 425
w = 59
h = 26
file = "resource/iscreen/ldata/l5/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets.variants]]
location = 6
x = 1067
y = 425
w = 59
h = 26
file = "resource/iscreen/ldata/l6/buttons/bt12.bmp"
level = 128
bmp_level = 0

[[widgets]]
id = "cancel"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l0/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l1/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l2/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l3/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l4/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l5/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 911
y = 496
w = 64
h = 61
file = "resource/iscreen/ldata/l6/buttons/bt13.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "auto"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l0/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l1/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l2/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l3/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l4/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l5/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 1022
y = 495
w = 66
h = 64
file = "resource/iscreen/ldata/l6/buttons/bt14.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "buy"
kind = "image"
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

[[widgets.variants]]
location = 0
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l0/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l1/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l2/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l3/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l4/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l5/buttons/bt15.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 1132
y = 496
w = 46
h = 68
file = "resource/iscreen/ldata/l6/buttons/bt15.bmp"
level = 200
bmp_level = 200

]=]
