-- "Config Failed screen": the native iscreen draws the failed-config text and
-- runs the Back event; the layout owns the Back prompt at CFG_FAILED row 5.
return [=[
name = "server_config_failed"
width = 800
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 380
w = 800
h = 32
action = "back"
focusable = false
]=]
