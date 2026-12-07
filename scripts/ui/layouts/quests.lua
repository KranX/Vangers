return [=[
name = "quests"
width = 640
height = 480

[[widgets]]
id = "title"
kind = "label"
x = 24
y = 16
w = 592
h = 32
text = "quests.title"

[[widgets]]
id = "active"
kind = "list"
x = 24
y = 64
w = 592
h = 320
text = "quests.active"

[[widgets]]
id = "accept"
kind = "button"
x = 24
y = 400
w = 136
h = 40
text = "quests.accept"
action = "accept"

[[widgets]]
id = "complete"
kind = "button"
x = 176
y = 400
w = 136
h = 40
text = "quests.complete"
action = "complete"

[[widgets]]
id = "back"
kind = "button"
x = 480
y = 400
w = 136
h = 40
text = "quests.back"
action = "close"
]=]