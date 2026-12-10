-- Network Hall of Fame ("HallOfFame screen", the 800-offset iscreen). The
-- native screen keeps the player columns and reads the selected game; the
-- layout maps the three game rows and the Back option at 461,539.
return [=[
name = "server_hall_of_fame"
width = 1600
height = 600

[[widgets]]
id = "van_war"
kind = "hitbox"
x = 800
y = 170
w = 800
h = 32
action = "van_war"
focusable = false

[[widgets]]
id = "mechosoma"
kind = "hitbox"
x = 800
y = 220
w = 800
h = 32
action = "mechosoma"
focusable = false

[[widgets]]
id = "passembloss"
kind = "hitbox"
x = 800
y = 270
w = 800
h = 32
action = "passembloss"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 1180
y = 539
w = 160
h = 32
action = "back"
focusable = false
]=]
