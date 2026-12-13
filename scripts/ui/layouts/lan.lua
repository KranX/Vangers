-- Multiplayer entry page ("Multiplayer screen", the 800-offset page). The
-- native iscreen still runs the Join/Create/Port/Main Menu selection, press
-- animation and screen-transition events; this layout owns the visible text and
-- the source rows (150/230/310/430). Each row binds to its native object so the
-- renderer reads the live height scale and smooth level while drawing.
--
-- The page lives at the 800 iscreen offset, so the widgets use absolute canvas
-- coordinates (local x + 800) exactly like the escave shop page.
return [=[
name = "lan"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
text = "lan.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "join"
kind = "hitbox"
x = 800
y = 150
w = 800
h = 32
text = "lan.join"
action = "join"
font = 1
terrain = 2
level = 150
align = "center"
native_object = "Join Option"
focusable = false

[[widgets]]
id = "create"
kind = "hitbox"
x = 800
y = 230
w = 800
h = 32
text = "lan.create"
action = "create"
font = 1
terrain = 2
level = 150
align = "center"
native_object = "Create Option"
focusable = false

[[widgets]]
id = "port"
kind = "hitbox"
x = 800
y = 310
w = 800
h = 32
text = "lan.port"
action = "port"
font = 1
terrain = 2
level = 150
align = "center"
native_object = "Port Option"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 800
y = 430
w = 800
h = 32
text = "lan.back"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Main Menu Option"
focusable = false
]=]
