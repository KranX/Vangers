-- Multiplayer results page. The native "MultiGame Results screen" owns the
-- player names, ratings, title and the row press/smooth events; the layout owns
-- the ten row hit boxes, the title and the back button. `legacy_object`
-- hydrates the live geometry, font/palette level and CP866 player text while
-- the original iscreen keeps drawing the columns.
return [=[
name = "results_chrome"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
legacy_object = "TitleStr"
x = 0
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
legacy_object = "Place0"
x = 20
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
kind = "button"
legacy_object = "Prm0"
x = 100
y = 80
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score0"
kind = "label"
legacy_object = "NumStr0"
x = 600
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
legacy_object = "Place1"
x = 20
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
kind = "button"
legacy_object = "Prm1"
x = 100
y = 120
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score1"
kind = "label"
legacy_object = "NumStr1"
x = 600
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
legacy_object = "Place2"
x = 20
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
kind = "button"
legacy_object = "Prm2"
x = 100
y = 160
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score2"
kind = "label"
legacy_object = "NumStr2"
x = 600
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
legacy_object = "Place3"
x = 20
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
kind = "button"
legacy_object = "Prm3"
x = 100
y = 200
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score3"
kind = "label"
legacy_object = "NumStr3"
x = 600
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
legacy_object = "Place4"
x = 20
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
kind = "button"
legacy_object = "Prm4"
x = 100
y = 240
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score4"
kind = "label"
legacy_object = "NumStr4"
x = 600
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
legacy_object = "Place5"
x = 20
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
kind = "button"
legacy_object = "Prm5"
x = 100
y = 280
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score5"
kind = "label"
legacy_object = "NumStr5"
x = 600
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
legacy_object = "Place6"
x = 20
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
kind = "button"
legacy_object = "Prm6"
x = 100
y = 320
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score6"
kind = "label"
legacy_object = "NumStr6"
x = 600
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
legacy_object = "Place7"
x = 20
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
kind = "button"
legacy_object = "Prm7"
x = 100
y = 360
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score7"
kind = "label"
legacy_object = "NumStr7"
x = 600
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
legacy_object = "Place8"
x = 20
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
kind = "button"
legacy_object = "Prm8"
x = 100
y = 400
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score8"
kind = "label"
legacy_object = "NumStr8"
x = 600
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
legacy_object = "Place9"
x = 20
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
kind = "button"
legacy_object = "Prm9"
x = 100
y = 440
w = 500
h = 20
text = "results.player"
action = "details"
terrain = 4
font = 3
space = 1
level = 180
focusable = false

[[widgets]]
id = "score9"
kind = "label"
legacy_object = "NumStr9"
x = 600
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
legacy_object = "Back Option"
x = 20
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
