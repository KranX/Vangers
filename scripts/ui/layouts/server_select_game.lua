-- Game selection ("Select Game" and "Select Game2"). The native iscreen keeps
-- the game titles/selection state and opens the matching parameters page; the
-- layout maps the three source rows (170/220/270) and the language-specific
-- Back option (20,20 English; 330,411 localized).
return [=[
name = "server_select_game"
width = 800
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 20
y = 20
w = 300
h = 32
x_ru = 330
y_ru = 411
action = "back"
focusable = false

[[widgets]]
id = "van_war"
kind = "hitbox"
x = 0
y = 170
w = 800
h = 32
action = "van_war"
focusable = false

[[widgets]]
id = "mechosoma"
kind = "hitbox"
x = 0
y = 220
w = 800
h = 32
action = "mechosoma"
focusable = false

[[widgets]]
id = "passembloss"
kind = "hitbox"
x = 0
y = 270
w = 800
h = 32
action = "passembloss"
focusable = false
]=]
