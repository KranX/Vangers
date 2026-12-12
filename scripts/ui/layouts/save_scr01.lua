-- In-game save screen variant ACS_SAVE_SCREEN1 (800x600, scr01 art). The
-- original source shares save_scr.inc and only changes the background asset
-- and the slot column/row offsets.
return [=[
name = "save_scr01"
width = 800
height = 600
acs_screen_id = 4
acs_background_id = 15
acs_background = "resource/actint/iscreen/save/scr01/back.bmp"

[[widgets]]
id = "save_title"
kind = "acs_input"
acs_id = 36
x = 250
y = 40
w = 300
h = 50
acs_font = 0
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "save.title"
focusable = false

[[widgets]]
id = "save_ok"
kind = "acs_base"
acs_id = 24
x = 621
y = 375
w = 59
h = 105
acs_resource = "resource/actint/iscreen/save/scr01/ok.bmo"
acs_sequence = 1
acs_frame_start = 0
acs_frame_end = -1
acs_frame_delta = 1
action = "save_ok"
focusable = false

[[widgets]]
id = "save_cancel"
kind = "acs_base"
acs_id = 25
x = 87
y = 391
w = 93
h = 69
acs_resource = "resource/actint/iscreen/save/scr01/cancel.bmo"
acs_sequence = 1
acs_frame_start = 0
acs_frame_end = -1
acs_frame_delta = 1
action = "save_cancel"
focusable = false

[[widgets]]
id = "save_slot_0"
kind = "acs_input"
acs_id = 16
acs_slot = 0
x = 215
y = 155
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_1"
kind = "acs_input"
acs_id = 17
acs_slot = 1
x = 215
y = 203
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_2"
kind = "acs_input"
acs_id = 18
acs_slot = 2
x = 215
y = 251
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_3"
kind = "acs_input"
acs_id = 19
acs_slot = 3
x = 215
y = 299
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_4"
kind = "acs_input"
acs_id = 20
acs_slot = 4
x = 215
y = 347
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_5"
kind = "acs_input"
acs_id = 21
acs_slot = 5
x = 215
y = 395
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_6"
kind = "acs_input"
acs_id = 22
acs_slot = 6
x = 215
y = 443
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false

[[widgets]]
id = "save_slot_7"
kind = "acs_input"
acs_id = 23
acs_slot = 7
x = 215
y = 491
w = 360
h = 40
acs_font = 0
acs_iscreen_font = true
acs_string_len = 15
acs_space = 1
acs_align = "center"
acs_colors = [304, 320, 352]
action = "save_slot"
focusable = false
]=]
