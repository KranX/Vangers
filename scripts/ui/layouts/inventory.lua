return [=[
name = "inventory"
width = 640
height = 480

[[widgets]]
id = "title"
kind = "label"
x = 24
y = 16
w = 592
h = 32
text = "inventory.title"

[[widgets]]
id = "items"
kind = "list"
x = 24
y = 64
w = 592
h = 320
text = "inventory.items"

[[widgets]]
id = "drop"
kind = "button"
x = 24
y = 400
w = 136
h = 40
text = "inventory.drop"
action = "drop"

[[widgets]]
id = "use"
kind = "button"
x = 176
y = 400
w = 136
h = 40
text = "inventory.use"
action = "use"

[[widgets]]
id = "back"
kind = "button"
x = 480
y = 400
w = 136
h = 40
text = "inventory.back"
action = "close"
]=]