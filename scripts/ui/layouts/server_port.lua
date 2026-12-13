-- Port setup ("Port screen"). The native iscreen keeps the port input and the
-- default/back events; the layout owns the title, input text and option labels.
-- The labels use the native object's English/localized positions, while the
-- wider hit boxes keep the original click targets.
return [=[
name = "server_port"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 200
y = 188
w = 600
h = 32
x_ru = 183
y_ru = 188
w_ru = 600
h_ru = 32
text = "port.title"
font = 0
space = 5
terrain = 2
level = 150
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "port_text"
kind = "label"
x = 502
y = 188
w = 298
h = 32
x_ru = 520
y_ru = 188
w_ru = 280
h_ru = 32
font = 0
space = 1
terrain = 4
level = 150
native_object = "PortStr"
native_text = true
focusable = false

[[widgets]]
id = "default_text"
kind = "label"
x = 210
y = 290
w = 240
h = 32
x_ru = 91
y_ru = 290
w_ru = 320
h_ru = 32
text = "port.default"
font = 0
space = 1
terrain = 2
level = 150
native_object = "Default Option"
focusable = false

[[widgets]]
id = "back_text"
kind = "label"
x = 460
y = 290
w = 200
h = 32
x_ru = 519
y_ru = 290
w_ru = 200
h_ru = 32
text = "server.back"
font = 0
space = 5
terrain = 2
level = 150
native_object = "Back Option"
focusable = false

[[widgets]]
id = "port"
kind = "hitbox"
x = 0
y = 189
w = 800
h = 32
action = "edit_port"
focusable = false

[[widgets]]
id = "default"
kind = "hitbox"
x = 40
y = 290
w = 260
h = 32
action = "default"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 380
y = 290
w = 340
h = 32
action = "back"
focusable = false
]=]
