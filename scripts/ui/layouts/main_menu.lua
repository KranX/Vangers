-- Main menu layout. The C++ renderer keeps the ivMap heightmap background and
-- the legacy heightmap fonts; this file only defines object geometry, text
-- keys and named actions. Coordinates match the original iscreen main menu
-- (800x600), so the visible result is unchanged.
return [=[
name = "main_menu"
width = 800
height = 600

[[widgets]]
id = "new_game"
kind = "button"
x = 60
y = 20
w = 320
h = 40
text = "menu.new_game"
action = "new_game"
font = 1
terrain = 2
level = 150

[[widgets]]
id = "load_game"
kind = "button"
x = 60
y = 90
w = 320
h = 40
text = "menu.load_game"
action = "open_load"
font = 1
terrain = 2
level = 150

[[widgets]]
id = "settings"
kind = "button"
x = 160
y = 160
w = 320
h = 40
text = "menu.settings"
action = "settings"
font = 1
terrain = 2
level = 150

[[widgets]]
id = "multiplayer"
kind = "button"
x = 230
y = 240
w = 320
h = 40
text = "menu.multiplayer"
action = "multiplayer"
font = 1
terrain = 2
level = 150

[[widgets]]
id = "credits"
kind = "button"
x = 80
y = 310
w = 320
h = 40
text = "menu.credits"
action = "credits"
font = 1
terrain = 2
level = 150

[[widgets]]
id = "quit"
kind = "button"
x = 426
y = 380
w = 320
h = 40
text = "menu.quit"
action = "quit"
font = 1
terrain = 2
level = 150
]=]