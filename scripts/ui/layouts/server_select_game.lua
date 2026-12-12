-- Game selection ("Select Game" and "Select Game2"). The native iscreen keeps
-- the game title strings/selection state and opens the matching parameters
-- page; the layout maps the title, the three source rows (170/220/270) and the
-- language-specific Back option (20,20 English; 330,411 localized).
return [=[
name = "server_select_game"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 60
w = 800
h = 32
text = "select_game.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 20
y = 20
w = 300
h = 32
x_ru = 330
y_ru = 411
text = "server.back"
action = "back"
font = 0
terrain = 2
level = 150
native_object = "Back Option"
focusable = false

[[widgets]]
id = "van_war"
kind = "hitbox"
x = 0
y = 170
w = 800
h = 32
action = "van_war"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "GameObj0"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "mechosoma"
kind = "hitbox"
x = 0
y = 220
w = 800
h = 32
action = "mechosoma"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "GameObj1"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "passembloss"
kind = "hitbox"
x = 0
y = 270
w = 800
h = 32
action = "passembloss"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "GameObj2"
native_text = true
native_center = true
focusable = false
]=]
