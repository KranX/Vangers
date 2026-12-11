-- Network Hall of Fame ("HallOfFame screen", the 800-offset iscreen). The
-- native screen keeps the ten player rows (place/name/rating) and the Back
-- event; the layout owns the title, the row boxes and reads each live column
-- with native_text. The native columns center their live string inside the
-- placeholder width, so every cell uses native_center for the exact element X.
return [=[
name = "server_hall_of_fame"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
text = "hall_of_fame.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "rating0"
kind = "label"
x = 1400
y = 80
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place0"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating1"
kind = "label"
x = 1400
y = 120
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place1"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating2"
kind = "label"
x = 1400
y = 160
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place2"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating3"
kind = "label"
x = 1400
y = 200
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place3"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating4"
kind = "label"
x = 1400
y = 240
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place4"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating5"
kind = "label"
x = 1400
y = 280
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place5"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating6"
kind = "label"
x = 1400
y = 320
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place6"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating7"
kind = "label"
x = 1400
y = 360
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place7"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating8"
kind = "label"
x = 1400
y = 400
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
native_object = "Place8"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "rating9"
kind = "label"
x = 1400
y = 440
w = 150
h = 32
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
w = 400
h = 32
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
w = 100
h = 32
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
h = 32
text = "server.back"
action = "back"
font = 0
terrain = 4
level = 150
native_object = "Back Option"
focusable = false
]=]
