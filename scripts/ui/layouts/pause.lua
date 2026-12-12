-- Escave pause screen (ACS_PAUSE_SCREEN2, 800x600). The layout is the source
-- for the native ACS objects: background, input fields, scrollers and their
-- palette/font/geometry. C++ builds the same object graph without reading the
-- compiled .uib screen. EN geometry is the base; RU overrides the columns that
-- the original acs_str2.inc changed.
return [=[
name = "pause"
width = 800
height = 600
acs_screen_id = 2
acs_background_id = 26
acs_background = "resource/actint/iscreen/pause/back.bmo"

[[widgets]]
id = "sound_label"
kind = "acs_input"
acs_id = 29
x = 260
y = 250
w = 90
h = 32
x_ru = 250
w_ru = 100
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "pause.sound"
focusable = false

[[widgets]]
id = "game_paused"
kind = "acs_input"
acs_id = 28
x = 275
y = 170
w = 250
h = 32
acs_font = 0
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "pause.game_paused"
focusable = false

[[widgets]]
id = "sound_volume"
kind = "acs_scroller"
acs_id = 12
x = 430
y = 250
w = 100
h = 30
x_ru = 440
max_value = 256
acs_colors = [103, 80]
acs_resource = "resource/actint/iscreen/pause/scr.bmp"
acs_secondary_resource = "resource/actint/iscreen/pause/volume.bmp"
acs_active_w = 90
acs_active_h = 20
acs_background = true
action = "pause_sound_volume"
focusable = false

[[widgets]]
id = "music_volume"
kind = "acs_scroller"
acs_id = 11
x = 430
y = 285
w = 100
h = 30
x_ru = 440
max_value = 256
acs_colors = [103, 80]
acs_resource = "resource/actint/iscreen/pause/scr.bmp"
acs_secondary_resource = "resource/actint/iscreen/pause/volume.bmp"
acs_active_w = 90
acs_active_h = 20
acs_background = true
action = "pause_music_volume"
focusable = false

[[widgets]]
id = "sound_mode"
kind = "acs_input"
acs_id = 10
x = 360
y = 250
w = 50
h = 32
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
action = "pause_sound_mode"
focusable = false

[[widgets]]
id = "music_label"
kind = "acs_input"
acs_id = 30
x = 260
y = 285
w = 90
h = 32
x_ru = 240
w_ru = 110
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "pause.music"
focusable = false

[[widgets]]
id = "music_mode"
kind = "acs_input"
acs_id = 9
x = 360
y = 285
w = 50
h = 32
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
action = "pause_music_mode"
focusable = false

[[widgets]]
id = "tips_label"
kind = "acs_input"
acs_id = 31
x = 330
y = 320
w = 90
h = 32
x_ru = 300
w_ru = 155
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "pause.tips"
focusable = false

[[widgets]]
id = "tips_mode"
kind = "acs_input"
acs_id = 8
x = 430
y = 320
w = 50
h = 32
x_ru = 465
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
action = "pause_tutorial_mode"
focusable = false

[[widgets]]
id = "autorun_label"
kind = "acs_input"
acs_id = 32
x = 310
y = 355
w = 115
h = 32
x_ru = 250
w_ru = 215
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [304, -1, -1]
text = "pause.autorun"
focusable = false

[[widgets]]
id = "autorun_mode"
kind = "acs_input"
acs_id = 27
x = 435
y = 355
w = 50
h = 32
x_ru = 475
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
action = "pause_autorun_mode"
focusable = false

[[widgets]]
id = "resume"
kind = "acs_input"
acs_id = 6
x = 275
y = 215
w = 250
h = 32
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
text = "pause.resume_game"
action = "pause_resume"
focusable = false

[[widgets]]
id = "abort"
kind = "acs_input"
acs_id = 7
x = 275
y = 390
w = 250
h = 32
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [352, 272, 320]
text = "pause.abort_game"
action = "pause_abort"
focusable = false
]=]
