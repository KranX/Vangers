return [=[
name = "settings"
width = 640
height = 480

[[widgets]]
id = "panel"
kind = "panel"
x = 64
y = 16
w = 512
h = 448

[[widgets]]
id = "title"
kind = "label"
x = 32
y = 24
w = 576
h = 40
text = "settings.title"

[[widgets]]
id = "music"
kind = "button"
x = 96
y = 96
w = 448
h = 32
text = "settings.music"
action = "set_volume"

[[widgets]]
id = "sound"
kind = "button"
x = 96
y = 144
w = 448
h = 32
text = "settings.sound"
action = "set_volume"

[[widgets]]
id = "fullscreen"
kind = "button"
x = 96
y = 192
w = 448
h = 32
text = "settings.fullscreen"
action = "set_fullscreen"

[[widgets]]
id = "back"
kind = "button"
x = 224
y = 400
w = 192
h = 40
text = "settings.back"
action = "back"
]=]