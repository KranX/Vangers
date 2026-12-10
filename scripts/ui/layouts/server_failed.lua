-- "Failed screen": the native iscreen draws the connection-failed text and
-- runs the Back event back to the server list; the layout owns the OK row.
return [=[
name = "server_failed"
width = 800
height = 600

[[widgets]]
id = "back"
kind = "hitbox"
x = 0
y = 260
w = 800
h = 32
action = "back"
focusable = false
]=]
