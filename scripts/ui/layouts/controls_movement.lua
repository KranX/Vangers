-- Controls page generated from the original iscreen rows: action names on
-- the left, the two live key bindings on the right.
return [=[
name = "controls_movement"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 10
w = 800
h = 40
text = "controls.movement"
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
text = "controls.move_forward"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_3_0"
kind = "key"
x = 385
y = 60
w = 200
h = 40
control = 3
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_3_1"
kind = "key"
x = 605
y = 60
w = 195
h = 40
control = 3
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
text = "controls.move_backward"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_4_0"
kind = "key"
x = 385
y = 100
w = 200
h = 40
control = 4
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_4_1"
kind = "key"
x = 605
y = 100
w = 195
h = 40
control = 4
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
text = "controls.turn_left"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_1_0"
kind = "key"
x = 385
y = 140
w = 200
h = 40
control = 1
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_1_1"
kind = "key"
x = 605
y = 140
w = 195
h = 40
control = 1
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
text = "controls.turn_right"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_2_0"
kind = "key"
x = 385
y = 180
w = 200
h = 40
control = 2
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_2_1"
kind = "key"
x = 605
y = 180
w = 195
h = 40
control = 2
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
text = "controls.spring_jump"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_9_0"
kind = "key"
x = 385
y = 220
w = 200
h = 40
control = 9
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_9_1"
kind = "key"
x = 605
y = 220
w = 195
h = 40
control = 9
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
text = "controls.handbrake"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_29_0"
kind = "key"
x = 385
y = 260
w = 200
h = 40
control = 29
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_29_1"
kind = "key"
x = 605
y = 260
w = 195
h = 40
control = 29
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
text = "controls.accelerate"
font = 3
terrain = 2
level = 150
space = 1
align = "right"

[[widgets]]
id = "key_10_0"
kind = "key"
x = 385
y = 300
w = 200
h = 40
control = 10
control_slot = 0
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "key_10_1"
kind = "key"
x = 605
y = 300
w = 195
h = 40
control = 10
control_slot = 1
font = 4
terrain = 4
level = 150
space = 1

[[widgets]]
id = "auto_label"
kind = "label"
x = 0
y = 340
w = 355
h = 40
text = "controls.auto"
font = 3
terrain = 2
level = 150
space = 2
align = "right"

[[widgets]]
id = "auto_acceleration"
kind = "button"
x = 385
y = 340
w = 200
h = 40
text = "controls.on"
alt_text = "controls.off"
action = "toggle_auto_acceleration"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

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
