-- "Failed screen": the native iscreen still runs the OK event back to the
-- server list; this layout owns the connection-failed text and the OK row.
return [=[
name = "server_failed"
width = 800
height = 600

[[widgets]]
id = "message"
kind = "label"
x = 0
y = 200
w = 800
h = 32
text = "failed.connect"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "ConnectStr"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 260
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
