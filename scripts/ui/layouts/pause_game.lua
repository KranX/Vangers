-- In-game pause screen (ACS_PAUSE_SCREEN1, 640x480). It is a separate logical
-- screen from the escave pause overlay because the original source uses a
-- different background, substring geometry and palette. The layout carries the
-- exact ACS object graph; EN geometry is the base and RU uses the acs_str2.inc
-- column widths.
return [=[
name = "pause_game"
width = 640
height = 480
acs_screen_id = 1
acs_background_id = 14
acs_background = "resource/actint/640x480/pause/back.bmo"

[[widgets]]
id = "sound_label"
kind = "acs_input"
acs_id = 29
x = 185
y = 190
w = 90
h = 32
x_ru = 175
w_ru = 100
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [416, -1, -1]
text = "pause.sound"
focusable = false

[[widgets]]
id = "game_paused"
kind = "acs_input"
acs_id = 28
x = 195
y = 110
w = 250
h = 32
acs_font = 0
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [416, -1, -1]
text = "pause.game_paused"
focusable = false

[[widgets]]
id = "sound_volume"
kind = "acs_scroller"
acs_id = 12
x = 355
y = 190
w = 100
h = 30
x_ru = 365
max_value = 256
acs_colors = [103, 80]
acs_resource = "resource/actint/640x480/pause/scr.bmp"
acs_secondary_resource = "resource/actint/640x480/pause/volume.bmp"
acs_active_w = 90
acs_active_h = 20
acs_background = true
action = "pause_sound_volume"
focusable = false

[[widgets]]
id = "music_volume"
kind = "acs_scroller"
acs_id = 11
x = 355
y = 225
w = 100
h = 30
x_ru = 365
max_value = 256
acs_colors = [103, 80]
acs_resource = "resource/actint/640x480/pause/scr.bmp"
acs_secondary_resource = "resource/actint/640x480/pause/volume.bmp"
acs_active_w = 90
acs_active_h = 20
acs_background = true
action = "pause_music_volume"
focusable = false

[[widgets]]
id = "sound_mode"
kind = "acs_input"
acs_id = 10
x = 285
y = 190
w = 50
h = 32
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
action = "pause_sound_mode"
focusable = false

[[widgets]]
id = "music_label"
kind = "acs_input"
acs_id = 30
x = 185
y = 225
w = 90
h = 32
x_ru = 165
w_ru = 110
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [416, -1, -1]
text = "pause.music"
focusable = false

[[widgets]]
id = "music_mode"
kind = "acs_input"
acs_id = 9
x = 285
y = 225
w = 50
h = 32
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
action = "pause_music_mode"
focusable = false

[[widgets]]
id = "tips_label"
kind = "acs_input"
acs_id = 31
x = 255
y = 260
w = 90
h = 32
x_ru = 225
w_ru = 155
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [416, -1, -1]
text = "pause.tips"
focusable = false

[[widgets]]
id = "tips_mode"
kind = "acs_input"
acs_id = 8
x = 355
y = 260
w = 50
h = 32
x_ru = 390
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
action = "pause_tutorial_mode"
focusable = false

[[widgets]]
id = "autorun_label"
kind = "acs_input"
acs_id = 32
x = 235
y = 295
w = 115
h = 32
x_ru = 175
w_ru = 215
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [416, -1, -1]
text = "pause.autorun"
focusable = false

[[widgets]]
id = "autorun_mode"
kind = "acs_input"
acs_id = 27
x = 360
y = 295
w = 50
h = 32
x_ru = 400
w_ru = 80
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
action = "pause_autorun_mode"
focusable = false

[[widgets]]
id = "resume"
kind = "acs_input"
acs_id = 6
x = 195
y = 155
w = 250
h = 32
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
text = "pause.resume_game"
action = "pause_resume"
focusable = false

[[widgets]]
id = "abort"
kind = "acs_input"
acs_id = 7
x = 195
y = 330
w = 250
h = 32
acs_font = 1
acs_iscreen_font = true
acs_string_len = 20
acs_space = 1
acs_align = "center"
acs_colors = [344, 384, 0]
text = "pause.abort_game"
action = "pause_abort"
focusable = false
]=]
