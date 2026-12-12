return [=[
name = "dialog"
width = 640
height = 480

[[widgets]]
id = "speaker"
kind = "label"
x = 24
y = 16
w = 592
h = 32
text = "dialog.speaker"

[[widgets]]
id = "phrase"
kind = "panel"
x = 24
y = 64
w = 592
h = 160
text = "dialog.phrase"

[[widgets]]
id = "answers"
kind = "list"
x = 24
y = 240
w = 592
h = 120
text = "dialog.answers"

[[widgets]]
id = "accept"
kind = "button"
x = 24
y = 392
w = 136
h = 40
text = "dialog.accept"
action = "accept"

[[widgets]]
id = "decline"
kind = "button"
x = 176
y = 392
w = 136
h = 40
text = "dialog.decline"
action = "decline"
]=]