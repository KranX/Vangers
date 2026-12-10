-- In-game save screen (ACS_SAVE_SCREEN0, 800x600, scr00 art). The layout is
-- the source for the native ACS objects: the title input field, the eight slot
-- input fields and the OK/Cancel base objects. C++ builds the same object graph
-- without reading the compiled .uib screen; slot names and text input stay in
-- the native helpers. EN geometry is the base for all three save variants.
return [=[
name = "save"
width = 800
height = 600
acs_screen_id = 3
acs_background_id = 15
acs_background = "resource/actint/iscreen/save/scr00/back.bmp"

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
x = 640
y = 332
w = 66
h = 106
acs_resource = "resource/actint/iscreen/save/scr00/ok.bmo"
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
x = 92
y = 361
w = 84
h = 76
acs_resource = "resource/actint/iscreen/save/scr00/cancel.bmo"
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
x = 225
y = 140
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
x = 225
y = 188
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
x = 225
y = 236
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
x = 225
y = 284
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
x = 225
y = 332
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
x = 225
y = 380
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
x = 225
y = 428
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
x = 225
y = 476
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
