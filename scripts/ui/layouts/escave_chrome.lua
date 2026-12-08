-- Escave location chrome. The six bitmap buttons are the original iscreen
-- objects; `legacy_object` lets the live renderer copy the location-specific
-- geometry and bitmap (l0..l6 have different buttons/palettes) until the
-- coordinates move fully into TOML. The actions and focus order come from
-- ui/screens/escave_chrome.lua; the headless `escave` model stays separate.
return [=[
name = "escave_chrome"
width = 800
height = 600

[[widgets]]
id = "save"
kind = "image"
legacy_object = "Button00"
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

[[widgets]]
id = "leave"
kind = "image"
legacy_object = "Button01"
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

[[widgets]]
id = "next_phrase"
kind = "image"
legacy_object = "Button02"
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

[[widgets]]
id = "quests"
kind = "image"
legacy_object = "Button03"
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

[[widgets]]
id = "shop"
kind = "image"
legacy_object = "Button04"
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

[[widgets]]
id = "ask"
kind = "image"
legacy_object = "Button05"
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
]=]
