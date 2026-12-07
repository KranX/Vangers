-- Save-slot menu. C++ fills the list from savegame/saveNN.dat; the layout
-- owns geometry, labels and the named actions.
return [=[
name = "load_menu"
width = 640
height = 480

[[widgets]]
id = "panel"
kind = "panel"
x = 48
y = 16
w = 544
h = 448

[[widgets]]
id = "title"
kind = "label"
x = 32
y = 32
w = 576
h = 48
text = "load.title"

[[widgets]]
id = "slots"
kind = "list"
x = 64
y = 88
w = 512
h = 296
text = "load.slots"
action = "select"

[[widgets]]
id = "back"
kind = "button"
x = 224
y = 400
w = 192
h = 40
text = "load.back"
action = "back"
]=]