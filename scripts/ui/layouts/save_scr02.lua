-- In-game save screen variant ACS_SAVE_SCREEN2 (800x600, scr02 art). The
-- original source shares save_scr.inc and only changes the background asset
-- and the title/slot column offsets.
return [=[
name = "save_scr02"
width = 800
height = 600
acs_screen_id = 5
acs_background_id = 15
acs_background = "resource/actint/iscreen/save/scr02/back.bmp"

[[widgets]]
id = "save_title"
kind = "acs_input"
acs_id = 36
x = 220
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
x = 632
y = 352
w = 75
h = 101
acs_resource = "resource/actint/iscreen/save/scr02/ok.bmo"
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
x = 74
y = 344
w = 90
h = 72
acs_resource = "resource/actint/iscreen/save/scr02/cancel.bmo"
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
x = 200
y = 145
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
x = 200
y = 193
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
x = 200
y = 241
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
x = 200
y = 289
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
x = 200
y = 337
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
x = 200
y = 385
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
x = 200
y = 433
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
x = 200
y = 481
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
