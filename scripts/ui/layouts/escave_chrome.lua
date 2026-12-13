-- Escave location chrome. The six bitmap buttons carry their l0..l6 geometry
-- and art from the old iscreen sources as explicit `variants`; the live
-- renderer selects the variant by `curLocData->ID` and the native iScreen
-- object keeps running the button events and animations. The actions and focus
-- order come from ui/screens/escave_chrome.lua; the headless `escave` model
-- stays separate.
return [=[
name = "escave_chrome"
width = 800
height = 600


[[widgets]]
id = "save"
kind = "image"
x = 22
y = 204
w = 54
h = 53
file = "resource/iscreen/ldata/l0/buttons/bt00.bmp"
action = "save"
terrain = -1
level = 180
bmp_level = 200
press_scale = -150
focusable = false

[[widgets.variants]]
location = 0
x = 22
y = 204
w = 54
h = 53
file = "resource/iscreen/ldata/l0/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 1
x = 37
y = 383
w = 58
h = 57
file = "resource/iscreen/ldata/l1/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 2
x = 50
y = 354
w = 58
h = 57
file = "resource/iscreen/ldata/l2/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 3
x = 99
y = 381
w = 58
h = 57
file = "resource/iscreen/ldata/l3/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 4
x = 13
y = 411
w = 58
h = 57
file = "resource/iscreen/ldata/l4/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 5
x = 167
y = 422
w = 58
h = 57
file = "resource/iscreen/ldata/l5/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 6
x = 161
y = 439
w = 54
h = 51
file = "resource/iscreen/ldata/l6/buttons/bt00.bmp"
level = 180
bmp_level = 200

[[widgets]]
id = "leave"
kind = "image"
x = 24
y = 25
w = 61
h = 91
file = "resource/iscreen/ldata/l0/buttons/bt01.bmp"
action = "leave"
terrain = -1
level = 185
bmp_level = 200
press_scale = -150
focusable = false

[[widgets.variants]]
location = 0
x = 24
y = 25
w = 61
h = 91
file = "resource/iscreen/ldata/l0/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 1
x = 24
y = 25
w = 61
h = 91
file = "resource/iscreen/ldata/l1/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 2
x = 18
y = 9
w = 72
h = 99
file = "resource/iscreen/ldata/l2/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 3
x = 20
y = 19
w = 69
h = 86
file = "resource/iscreen/ldata/l3/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 4
x = 18
y = 17
w = 76
h = 91
file = "resource/iscreen/ldata/l4/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 5
x = 33
y = 24
w = 71
h = 88
file = "resource/iscreen/ldata/l5/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets.variants]]
location = 6
x = 33
y = 24
w = 71
h = 88
file = "resource/iscreen/ldata/l6/buttons/bt01.bmp"
level = 185
bmp_level = 200

[[widgets]]
id = "next_phrase"
kind = "image"
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l0/buttons/bt02.bmp"
action = "next_phrase"
terrain = -1
level = 150
bmp_level = 200
press_scale = -150
focusable = false

[[widgets.variants]]
location = 0
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l0/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 1
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l1/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 2
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l2/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 3
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l3/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 4
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l4/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 5
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l5/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets.variants]]
location = 6
x = 728
y = 25
w = 36
h = 89
file = "resource/iscreen/ldata/l6/buttons/bt02.bmp"
level = 150
bmp_level = 200

[[widgets]]
id = "quests"
kind = "image"
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l0/buttons/bt03.bmp"
action = "quests"
terrain = -1
level = 200
bmp_level = 200
press_scale = -150
focusable = false

[[widgets.variants]]
location = 0
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l0/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l1/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l2/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 14
y = 496
w = 69
h = 76
file = "resource/iscreen/ldata/l3/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l4/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 17
y = 497
w = 66
h = 75
file = "resource/iscreen/ldata/l5/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 17
y = 496
w = 66
h = 76
file = "resource/iscreen/ldata/l6/buttons/bt03.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "shop"
kind = "image"
x = 688
y = 400
w = 86
h = 73
file = "resource/iscreen/ldata/l0/buttons/bt04.bmp"
action = "shop"
terrain = -1
level = 200
bmp_level = 200
press_scale = -180
focusable = false

[[widgets.variants]]
location = 0
x = 688
y = 400
w = 86
h = 73
file = "resource/iscreen/ldata/l0/buttons/bt04.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 696
y = 398
w = 80
h = 69
file = "resource/iscreen/ldata/l1/buttons/bt04.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 712
y = 402
w = 66
h = 60
file = "resource/iscreen/ldata/l2/buttons/bt04.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 3
x = 712
y = 402
w = 66
h = 60
file = "resource/iscreen/ldata/l3/buttons/bt04.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 4
x = 712
y = 402
w = 66
h = 60
file = "resource/iscreen/ldata/l4/buttons/bt04.bmp"
level = 180
bmp_level = 200

[[widgets.variants]]
location = 5
x = 670
y = 395
w = 100
h = 78
file = "resource/iscreen/ldata/l5/buttons/bt04.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 670
y = 395
w = 100
h = 78
file = "resource/iscreen/ldata/l6/buttons/bt04.bmp"
level = 200
bmp_level = 200

[[widgets]]
id = "ask"
kind = "image"
x = 714
y = 491
w = 63
h = 84
file = "resource/iscreen/ldata/l0/buttons/bt05.bmp"
action = "ask"
terrain = -1
level = 200
bmp_level = 200
press_scale = -180
focusable = false

[[widgets.variants]]
location = 0
x = 714
y = 491
w = 63
h = 84
file = "resource/iscreen/ldata/l0/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 1
x = 704
y = 491
w = 73
h = 84
file = "resource/iscreen/ldata/l1/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 2
x = 716
y = 491
w = 61
h = 84
file = "resource/iscreen/ldata/l2/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 3
x = 716
y = 491
w = 61
h = 84
file = "resource/iscreen/ldata/l3/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 4
x = 716
y = 491
w = 61
h = 84
file = "resource/iscreen/ldata/l4/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 5
x = 716
y = 491
w = 61
h = 84
file = "resource/iscreen/ldata/l5/buttons/bt05.bmp"
level = 200
bmp_level = 200

[[widgets.variants]]
location = 6
x = 716
y = 491
w = 61
h = 84
file = "resource/iscreen/ldata/l6/buttons/bt05.bmp"
level = 200
bmp_level = 200

]=]
