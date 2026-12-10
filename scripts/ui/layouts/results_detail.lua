-- Multiplayer per-player results page. The native "MultiGame Results screen 2"
-- owns the values and the back event; this page has no row events, so every row
-- is a label. The page is the 800-offset iscreen: widget coordinates stay
-- absolute (x + 800) and the legacy renderer scrolls them with iScreenOffs.
return [=[
name = "results_detail"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 20
text = "results.title"
terrain = 4
font = 0
level = 180
focusable = false

[[widgets]]
id = "place0"
kind = "label"
x = 820
y = 80
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name0"
kind = "label"
x = 900
y = 80
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score0"
kind = "label"
x = 1400
y = 80
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place1"
kind = "label"
x = 820
y = 120
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name1"
kind = "label"
x = 900
y = 120
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score1"
kind = "label"
x = 1400
y = 120
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place2"
kind = "label"
x = 820
y = 160
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name2"
kind = "label"
x = 900
y = 160
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score2"
kind = "label"
x = 1400
y = 160
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place3"
kind = "label"
x = 820
y = 200
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name3"
kind = "label"
x = 900
y = 200
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score3"
kind = "label"
x = 1400
y = 200
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place4"
kind = "label"
x = 820
y = 240
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name4"
kind = "label"
x = 900
y = 240
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score4"
kind = "label"
x = 1400
y = 240
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place5"
kind = "label"
x = 820
y = 280
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name5"
kind = "label"
x = 900
y = 280
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score5"
kind = "label"
x = 1400
y = 280
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place6"
kind = "label"
x = 820
y = 320
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name6"
kind = "label"
x = 900
y = 320
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score6"
kind = "label"
x = 1400
y = 320
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place7"
kind = "label"
x = 820
y = 360
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name7"
kind = "label"
x = 900
y = 360
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score7"
kind = "label"
x = 1400
y = 360
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place8"
kind = "label"
x = 820
y = 400
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name8"
kind = "label"
x = 900
y = 400
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score8"
kind = "label"
x = 1400
y = 400
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "place9"
kind = "label"
x = 820
y = 440
w = 70
h = 20
text = "results.place"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "name9"
kind = "label"
x = 900
y = 440
w = 500
h = 20
text = "results.player"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score9"
kind = "label"
x = 1400
y = 440
w = 180
h = 20
text = "results.rating"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 820
y = 500
w = 160
h = 20
text = "results.back"
action = "back"
terrain = 4
font = 0
level = 180
focusable = false
]=]
