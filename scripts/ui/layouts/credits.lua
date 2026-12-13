-- Credits hub ("Credits screen"). The five logo bitmaps open the credit
-- pages; the title and era subtitles are ordinary heightmap labels. Geometry
-- and bitmap null levels match the original iscreen objects.
return [=[
name = "credits"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 50
text = "credits.title"
font = 0
terrain = 4
level = 150
align = "center"
focusable = false

[[widgets]]
id = "subtitle_a"
kind = "label"
x = 0
y = 90
w = 800
h = 40
text = "credits.original"
font = 4
terrain = 3
level = 150
align = "center"
align_offs = -200
focusable = false

[[widgets]]
id = "subtitle_ba"
kind = "label"
x = 0
y = 90
w = 800
h = 40
text = "credits.community"
font = 4
terrain = 3
level = 150
align = "center"
align_offs = 200
focusable = false

[[widgets]]
id = "subtitle_bb"
kind = "label"
x = 0
y = 122
w = 800
h = 40
text = "credits.years"
font = 4
terrain = 3
level = 150
align = "center"
align_offs = 200
focusable = false

[[widgets]]
id = "subtitle_ca"
kind = "label"
x = 0
y = 250
w = 800
h = 40
text = "credits.rerelease"
font = 4
terrain = 3
level = 150
align = "center"
align_offs = 200
focusable = false

[[widgets]]
id = "subtitle_cb"
kind = "label"
x = 0
y = 282
w = 800
h = 40
text = "credits.present"
font = 4
terrain = 3
level = 150
align = "center"
align_offs = 200
focusable = false

[[widgets]]
id = "main_menu"
kind = "button"
x = 0
y = 470
w = 800
h = 50
text = "credits.main_menu"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
focusable = false

[[widgets]]
id = "logo0"
kind = "image"
x = 140
y = 140
w = 120
h = 120
file = "resource/iscreen/bitmap/logo0.bmp"
action = "logo0"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "logo1"
kind = "image"
x = 89
y = 290
w = 221
h = 69
file = "resource/iscreen/bitmap/logo1.bmp"
action = "logo1"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "logo2"
kind = "image"
x = 50
y = 390
w = 299
h = 53
file = "resource/iscreen/bitmap/logo2.bmp"
action = "logo2"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "logo3"
kind = "image"
x = 450
y = 160
w = 300
h = 100
file = "resource/iscreen/bitmap/community.bmp"
action = "logo3"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false

[[widgets]]
id = "logo4"
kind = "image"
x = 461
y = 340
w = 278
h = 97
file = "resource/iscreen/bitmap/kranx_logo.bmp"
action = "logo4"
font = 0
terrain = 4
level = 128
bmp_level = 148
focusable = false
]=]
