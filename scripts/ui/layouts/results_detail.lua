-- Multiplayer per-player results page ("MultiGame Results screen 2", the
-- 800-offset iscreen). The rows are place/stat/value labels read from the live
-- Place/Prm/NumStr elements; the native page keeps the Back event.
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
text = "results.game_title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "score0"
kind = "label"
x = 1400
y = 80
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum0"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name0"
kind = "label"
x = 900
y = 80
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm0"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place0"
kind = "label"
x = 820
y = 80
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place0"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score1"
kind = "label"
x = 1400
y = 120
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum1"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name1"
kind = "label"
x = 900
y = 120
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm1"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place1"
kind = "label"
x = 820
y = 120
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place1"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score2"
kind = "label"
x = 1400
y = 160
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum2"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name2"
kind = "label"
x = 900
y = 160
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm2"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place2"
kind = "label"
x = 820
y = 160
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place2"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score3"
kind = "label"
x = 1400
y = 200
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum3"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name3"
kind = "label"
x = 900
y = 200
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm3"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place3"
kind = "label"
x = 820
y = 200
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place3"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score4"
kind = "label"
x = 1400
y = 240
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum4"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name4"
kind = "label"
x = 900
y = 240
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm4"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place4"
kind = "label"
x = 820
y = 240
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place4"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score5"
kind = "label"
x = 1400
y = 280
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum5"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name5"
kind = "label"
x = 900
y = 280
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm5"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place5"
kind = "label"
x = 820
y = 280
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place5"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score6"
kind = "label"
x = 1400
y = 320
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum6"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name6"
kind = "label"
x = 900
y = 320
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm6"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place6"
kind = "label"
x = 820
y = 320
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place6"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score7"
kind = "label"
x = 1400
y = 360
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum7"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name7"
kind = "label"
x = 900
y = 360
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm7"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place7"
kind = "label"
x = 820
y = 360
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place7"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score8"
kind = "label"
x = 1400
y = 400
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum8"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name8"
kind = "label"
x = 900
y = 400
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm8"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place8"
kind = "label"
x = 820
y = 400
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place8"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "score9"
kind = "label"
x = 1400
y = 440
w = 180
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "PrmNum9"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "name9"
kind = "label"
x = 900
y = 440
w = 500
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Prm9"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "place9"
kind = "label"
x = 820
y = 440
w = 70
h = 20
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place9"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 1261
y = 539
w = 160
h = 20
text = "results.ok"
action = "back"
font = 0
terrain = 4
level = 150
native_object = "Back Option"
focusable = false
]=]
