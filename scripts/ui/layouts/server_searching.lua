-- "Searching screen" is static text. The native iscreen still owns the search
-- state and the ESC cancel timer; this layout draws the three source strings
-- from the native object scale state.
return [=[
name = "server_searching"
width = 800
height = 600

[[widgets]]
id = "search"
kind = "label"
x = 0
y = 200
w = 800
h = 32
text = "searching.title"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "SearchStr"
focusable = false

[[widgets]]
id = "wait"
kind = "label"
x = 0
y = 250
w = 800
h = 32
text = "searching.wait"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "WaitStr"
focusable = false

[[widgets]]
id = "cancel"
kind = "label"
x = 0
y = 300
w = 800
h = 32
text = "searching.cancel"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "CancelHint"
focusable = false
]=]
