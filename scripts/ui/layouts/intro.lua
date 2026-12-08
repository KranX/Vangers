-- New-game intro reader. The three lore texts are shown fifteen lines per
-- page; Next/Prev walk pages and texts, Play starts the game. The bitmap
-- buttons keep the original press animation (scale -150, then back to 256).
return [=[
name = "intro"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 50
text = "intro.prehistory"
font = 0
terrain = 4
level = 150
align = "center"
focusable = false

[[widgets]]
id = "text"
kind = "text_reader"
x = 0
y = 70
w = 800
h = 300
files = [ "resource/iscreen/text/prehist.txt", "resource/iscreen/text/genesis.txt", "resource/iscreen/text/present.txt" ]
titles = [ "intro.prehistory", "intro.genesis", "intro.present" ]
title_id = "title"
page_lines = 15
font = 0
space = 2
level = 200
align = "center"
focusable = false

[[widgets]]
id = "prev"
kind = "image"
x = 260
y = 380
w = 80
h = 37
file = "resource/iscreen/bitmap/prev_txt.bmp"
action = "prev"
font = 0
terrain = 2
level = 128
bmp_level = 90
press_scale = -150
focusable = false

[[widgets]]
id = "play"
kind = "image"
x = 358
y = 380
w = 83
h = 98
file = "resource/iscreen/bitmap/play_bt.bmp"
action = "play"
font = 0
terrain = 2
level = 128
bmp_level = 90
press_scale = -150
focusable = false

[[widgets]]
id = "next"
kind = "image"
x = 459
y = 380
w = 81
h = 37
file = "resource/iscreen/bitmap/next_txt.bmp"
action = "next"
font = 0
terrain = 2
level = 128
bmp_level = 90
press_scale = -150
focusable = false
]=]
