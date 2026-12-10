-- Identification screen (both the single-player and multiplayer variants).
-- The native iScreen still draws the title, name/color/password rows and the
-- OK/Back prompts; this layout owns the interactive hit boxes and named
-- actions. Clicks are forwarded to the native screen, so text input, the color
-- trigger and the connect/back event lines keep their original behavior.
return [=[
name = "identification"
width = 800
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 390
w = 800
h = 32
action = "back"
focusable = false

[[widgets]]
id = "player_name"
kind = "hitbox"
x = 0
y = 150
w = 800
h = 32
action = "edit_name"
focusable = false

[[widgets]]
id = "color"
kind = "hitbox"
x = 0
y = 230
w = 800
h = 32
action = "color"
focusable = false

[[widgets]]
id = "password"
kind = "hitbox"
x = 0
y = 310
w = 800
h = 32
action = "edit_password"
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 0
y = 350
w = 800
h = 32
action = "ok"
focusable = false
]=]
