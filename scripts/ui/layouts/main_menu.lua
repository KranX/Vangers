-- Main menu layout. Rendering/widgets remain C++; this TOML model is the
-- validated geometry/action source used by the headless screen flow.
return [=[
name = "main_menu"
width = 640
height = 480

[[widgets]]
id = "title"
kind = "label"
x = 32
y = 32
w = 576
h = 48
text = "menu.title"

[[widgets]]
id = "new_game"
kind = "button"
x = 224
y = 152
w = 192
h = 40
text = "menu.new_game"
action = "new_game"

[[widgets]]
id = "load_game"
kind = "button"
x = 224
y = 208
w = 192
h = 40
text = "menu.load_game"
action = "load_game"

[[widgets]]
id = "settings"
kind = "button"
x = 224
y = 264
w = 192
h = 40
text = "menu.settings"
action = "settings"

[[widgets]]
id = "quit"
kind = "button"
x = 224
y = 320
w = 192
h = 40
text = "menu.quit"
action = "quit"
]=]