-- "Config Failed screen": the native iscreen still runs the OK event; this
-- layout owns the three source text rows and the OK prompt.
return [=[
name = "server_config_failed"
width = 800
height = 600

[[widgets]]
id = "line0"
kind = "label"
x = 0
y = 130
w = 800
h = 32
text = "config_failed.line0"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Str0"
focusable = false

[[widgets]]
id = "line1"
kind = "label"
x = 0
y = 180
w = 800
h = 32
text = "config_failed.line1"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Str1"
focusable = false

[[widgets]]
id = "line2"
kind = "label"
x = 0
y = 230
w = 800
h = 32
text = "config_failed.line2"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Str2"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 380
w = 800
h = 32
text = "failed.ok"
action = "back"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "Back Option"
focusable = false
]=]
