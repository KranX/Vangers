-- "Searching screen" has no interactive rows. The native iscreen keeps drawing
-- the Searching/Please wait/Cancel hint text and the C++ search code keeps the
-- ESC cancel timer, so the page map is intentionally empty.
return [=[
name = "server_searching"
width = 800
height = 600

widgets = []
]=]
