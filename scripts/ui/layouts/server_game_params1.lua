-- Game parameters, variant 1 ("Game Params 1", the 800-offset iscreen).
-- This variant adds the world/item rows; the native objects still own the
-- trigger state and the OK/Cancel events.
return [=[
name = "server_game_params1"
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
id = "world_label"
kind = "label"
x = 1100
y = 200
w = 100
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.world"
native_object = "WorldStr"
focusable = false
x_ru = 1101

[[widgets]]
id = "world_value"
kind = "hitbox"
x = 1205
y = 200
w = 160
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "world"
native_object = "WorldTrig"
native_text = true
native_center = true
focusable = false
x_ru = 1201

[[widgets]]
id = "item1_value"
kind = "hitbox"
x = 1010
y = 240
w = 120
h = 32
font = 3
space = 1
terrain = 2
level = 150
action = "item1"
native_object = "ItemStrTrig1"
native_text = true
native_center = true
focusable = false
x_ru = 1020

[[widgets]]
id = "item_count1"
kind = "hitbox"
x = 1150
y = 240
w = 120
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "item_count1"
native_object = "ItemsNumber1"
native_text = true
focusable = false
x_ru = 1160

[[widgets]]
id = "item2_value"
kind = "hitbox"
x = 1210
y = 240
w = 120
h = 32
font = 3
space = 1
terrain = 2
level = 150
action = "item2"
native_object = "ItemStrTrig2"
native_text = true
native_center = true
focusable = false
x_ru = 1220

[[widgets]]
id = "item_count2"
kind = "hitbox"
x = 1350
y = 240
w = 120
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "item_count2"
native_object = "ItemsNumber2"
native_text = true
focusable = false
x_ru = 1360

[[widgets]]
id = "one_time_label"
kind = "label"
x = 1020
y = 280
w = 260
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.one_at_a_time"
native_object = "OneTimeStr"
focusable = false
x_ru = 1027

[[widgets]]
id = "one_time_value"
kind = "hitbox"
x = 1310
y = 280
w = 120
h = 32
font = 3
space = 1
terrain = 4
level = 150
action = "one_time"
native_object = "OneTimeNum"
native_text = true
focusable = false
x_ru = 1352

[[widgets]]
id = "team_label"
kind = "label"
x = 1060
y = 320
w = 160
h = 32
font = 3
space = 1
terrain = 2
level = 150
text = "params.team_mode"
native_object = "TeamStr"
focusable = false
x_ru = 1051

[[widgets]]
id = "team_value"
kind = "hitbox"
x = 1245
y = 320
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
x_ru = 1313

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
