-- Multiplayer entry page ("Multiplayer screen", the 800-offset page). The
-- native iscreen still draws the title and the Join/Create/Port/Main Menu
-- options and runs the original row events; this layout keeps the source CFG
-- rows (150/230/310/430) as invisible hit boxes with named actions. Clicks are
-- forwarded to the native screen, so the row selection, press animation and
-- screen transitions keep their original behavior.
--
-- The page lives at the 800 iscreen offset, so the hit boxes use absolute
-- canvas coordinates (local x + 800) exactly like the escave shop page.
return [=[
name = "lan"
width = 1600
height = 600

[[widgets]]
id = "join"
kind = "hitbox"
x = 800
y = 150
w = 800
h = 32
action = "join"
focusable = false

[[widgets]]
id = "create"
kind = "hitbox"
x = 800
y = 230
w = 800
h = 32
action = "create"
focusable = false

[[widgets]]
id = "port"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
action = "port"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 430
w = 800
h = 32
action = "back"
focusable = false
]=]
