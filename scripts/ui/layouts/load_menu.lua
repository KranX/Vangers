-- Save-slot menu. C++ fills the list from savegame/saveNN.dat; the layout
-- owns geometry, labels and the named actions. The slot list keeps the
-- original Loading screen 800x600 positions and terrain font.
return [=[
name = "load_menu"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 40
text = "load.title"
font = 3
terrain = 4
level = 150
space = 1
align = "center"

[[widgets]]
id = "slots"
kind = "list"
x = 0
y = 70
w = 800
h = 400
row_height = 40
text = "load.slots"
action = "select"
font = 3
terrain = 4
level = 150
space = 1
align = "center"
align_offs = -190

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 450
w = 800
h = 40
text = "load.main_menu"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
]=]