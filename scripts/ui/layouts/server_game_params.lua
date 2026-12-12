-- Game parameters, variant 0 ("Game Params 0", the 800-offset iscreen).
-- The native page keeps the trigger/input objects and the OK/Cancel events;
-- the layout owns the labels, rows and live text bindings.
return [=[
name = "server_game_params"
width = 1600
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 800
y = 20
w = 800
h = 32
font = 0
terrain = 4
level = 150
align = "center"
text = "params.title"
native_object = "TitleStr"
focusable = false
x_ru = 800

[[widgets]]
id = "cash_label"
kind = "label"
x = 980
y = 80
w = 220
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.cash"
native_object = "CashStr"
focusable = false
x_ru = 990

[[widgets]]
id = "beebos_label"
kind = "label"
x = 1320
y = 80
w = 100
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.beebos"
native_object = "BeebosStr"
focusable = false
x_ru = 1395

[[widgets]]
id = "beebos_value"
kind = "hitbox"
x = 1191
y = 80
w = 140
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "beebos"
native_object = "BeebosNumberStr"
native_text = true
focusable = false
x_ru = 1281

[[widgets]]
id = "artefacts_label"
kind = "label"
x = 1040
y = 120
w = 260
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.artefacts"
native_object = "ArtefactsStr"
focusable = false
x_ru = 968

[[widgets]]
id = "artefacts_value"
kind = "hitbox"
x = 1280
y = 120
w = 140
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "artefacts"
native_object = "ArtefactsTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1391

[[widgets]]
id = "time_value"
kind = "hitbox"
x = 1250
y = 160
w = 100
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "time"
native_object = "TimeTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1335

[[widgets]]
id = "escave_time_label"
kind = "label"
x = 1010
y = 160
w = 260
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.escave_time"
native_object = "EscaveTimeStr"
focusable = false
x_ru = 988

[[widgets]]
id = "min_label"
kind = "label"
x = 1300
y = 160
w = 100
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.min"
native_object = "EscaveMinStr"
focusable = false
x_ru = 1371

[[widgets]]
id = "nascency_label"
kind = "label"
x = 1045
y = 200
w = 160
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.nascency"
native_object = "BirthStr"
focusable = false
x_ru = 1035

[[widgets]]
id = "nascency_value"
kind = "hitbox"
x = 1205
y = 200
w = 140
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "nascency"
native_object = "BirthTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1218

[[widgets]]
id = "team_label"
kind = "label"
x = 1060
y = 240
w = 160
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.team_mode"
native_object = "TeamStr"
focusable = false
x_ru = 1044

[[widgets]]
id = "team_value"
kind = "hitbox"
x = 1245
y = 240
w = 120
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "team"
native_object = "TeamTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1299

[[widgets]]
id = "access_label"
kind = "label"
x = 1045
y = 280
w = 120
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.access"
native_object = "AccessStr"
focusable = false
x_ru = 1063

[[widgets]]
id = "access_value"
kind = "hitbox"
x = 1180
y = 280
w = 160
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "access"
native_object = "AccessTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1200

[[widgets]]
id = "max_kills_label"
kind = "label"
x = 1080
y = 320
w = 140
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.max_kills"
native_object = "MaxKillsStr"
focusable = false
x_ru = 1046

[[widgets]]
id = "max_kills_value"
kind = "hitbox"
x = 1240
y = 320
w = 140
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "max_kills"
native_object = "MaxKillsNumberStr"
native_text = true
focusable = false
x_ru = 1309

[[widgets]]
id = "max_time_label"
kind = "label"
x = 1070
y = 360
w = 100
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.time"
native_object = "MaxTimeStr"
focusable = false
x_ru = 1072

[[widgets]]
id = "max_time_value"
kind = "hitbox"
x = 1180
y = 360
w = 140
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "max_time"
native_object = "MaxTimeNumberStr"
native_text = true
focusable = false
x_ru = 1191

[[widgets]]
id = "max_time_min"
kind = "label"
x = 1270
y = 360
w = 100
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.min"
native_object = "MaxTimeMinStr"
focusable = false
x_ru = 1280

[[widgets]]
id = "ok"
kind = "hitbox"
x = 1049
y = 410
w = 200
h = 32
font = 0
terrain = 2
level = 150
text = "params.ok"
action = "ok"
native_object = "Ok Option"
focusable = false
x_ru = 1045

[[widgets]]
id = "cancel"
kind = "hitbox"
x = 1167
y = 410
w = 200
h = 32
font = 0
terrain = 2
level = 150
text = "params.cancel"
action = "cancel"
native_object = "Back Option"
focusable = false
x_ru = 1223
]=]
