-- Controls page generated from the original iscreen rows: action names on
-- the left, the two live key bindings on the right.
return [=[
name = "controls_combat"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 10
w = 800
h = 40
text = "controls.combat"
font = 0
terrain = 4
level = 150
align = "center"

[[widgets]]
id = "label_0"
kind = "label"
x = 0
y = 60
w = 355
h = 40
text = "controls.fire_all"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_18_0"
kind = "key"
x = 385
y = 60
w = 200
h = 40
control = 18
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_18_1"
kind = "key"
x = 605
y = 60
w = 195
h = 40
control = 18
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_1"
kind = "label"
x = 0
y = 100
w = 355
h = 40
text = "controls.fire_terminator"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_17_0"
kind = "key"
x = 385
y = 100
w = 200
h = 40
control = 17
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_17_1"
kind = "key"
x = 605
y = 100
w = 195
h = 40
control = 17
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_2"
kind = "label"
x = 0
y = 140
w = 355
h = 40
text = "controls.gluek"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_30_0"
kind = "key"
x = 385
y = 140
w = 200
h = 40
control = 30
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_30_1"
kind = "key"
x = 605
y = 140
w = 195
h = 40
control = 30
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_3"
kind = "label"
x = 0
y = 180
w = 355
h = 40
text = "controls.fire_1"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_14_0"
kind = "key"
x = 385
y = 180
w = 200
h = 40
control = 14
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_14_1"
kind = "key"
x = 605
y = 180
w = 195
h = 40
control = 14
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_4"
kind = "label"
x = 0
y = 220
w = 355
h = 40
text = "controls.fire_2"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_15_0"
kind = "key"
x = 385
y = 220
w = 200
h = 40
control = 15
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_15_1"
kind = "key"
x = 605
y = 220
w = 195
h = 40
control = 15
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_5"
kind = "label"
x = 0
y = 260
w = 355
h = 40
text = "controls.fire_3"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_16_0"
kind = "key"
x = 385
y = 260
w = 200
h = 40
control = 16
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_16_1"
kind = "key"
x = 605
y = 260
w = 195
h = 40
control = 16
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_6"
kind = "label"
x = 0
y = 300
w = 355
h = 40
text = "controls.vector"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_33_0"
kind = "key"
x = 385
y = 300
w = 200
h = 40
control = 33
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_33_1"
kind = "key"
x = 605
y = 300
w = 195
h = 40
control = 33
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "label_7"
kind = "label"
x = 0
y = 340
w = 355
h = 40
text = "controls.target"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_19_0"
kind = "key"
x = 385
y = 340
w = 200
h = 40
control = 19
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_19_1"
kind = "key"
x = 605
y = 340
w = 195
h = 40
control = 19
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "restore"
kind = "button"
x = 200
y = 395
w = 400
h = 40
text = "controls.restore"
action = "reset"
font = 0
terrain = 4
level = 150
space = 5
align = "center"
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 52
y = 395
w = 130
h = 40
text = "controls.back"
action = "back"
font = 0
terrain = 2
level = 150
space = 5
focusable = false

[[widgets]]
id = "more"
kind = "button"
x = 599
y = 395
w = 160
h = 40
text = "controls.more"
action = "more"
font = 0
terrain = 2
level = 150
space = 5
focusable = false

[[widgets]]
id = "menu"
kind = "button"
x = 0
y = 445
w = 800
h = 40
text = "controls.menu"
action = "back"
font = 0
terrain = 2
level = 150
space = 5
align = "center"
focusable = false
]=]
