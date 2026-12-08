-- ActInt escave pause screen. The native ACS objects keep their original
-- drawing; this layout owns the widget order, hit boxes and named actions.
-- Geometry matches the live dump from ui_escave_pause.
return [=[
name = "pause"
width = 800
height = 600

[[widgets]]
id = "game_paused"
kind = "legacy_acs"
legacy_acs_object = 28
x = 275
y = 170
w = 250
h = 32
focusable = false

[[widgets]]
id = "resume"
kind = "legacy_acs"
legacy_acs_object = 6
x = 275
y = 215
w = 250
h = 32
action = "pause_resume"
focusable = false

[[widgets]]
id = "sound_label"
kind = "legacy_acs"
legacy_acs_object = 29
x = 260
y = 250
w = 90
h = 32
focusable = false

[[widgets]]
id = "sound_mode"
kind = "legacy_acs"
legacy_acs_object = 10
x = 360
y = 250
w = 50
h = 32
action = "pause_sound_mode"
focusable = false

[[widgets]]
id = "sound_volume"
kind = "legacy_acs"
legacy_acs_object = 12
x = 430
y = 250
w = 100
h = 30
action = "pause_sound_volume"
focusable = false

[[widgets]]
id = "music_label"
kind = "legacy_acs"
legacy_acs_object = 30
x = 260
y = 285
w = 90
h = 32
focusable = false

[[widgets]]
id = "music_mode"
kind = "legacy_acs"
legacy_acs_object = 9
x = 360
y = 285
w = 50
h = 32
action = "pause_music_mode"
focusable = false

[[widgets]]
id = "music_volume"
kind = "legacy_acs"
legacy_acs_object = 11
x = 430
y = 285
w = 100
h = 30
action = "pause_music_volume"
focusable = false

[[widgets]]
id = "tips_label"
kind = "legacy_acs"
legacy_acs_object = 31
x = 330
y = 320
w = 90
h = 32
focusable = false

[[widgets]]
id = "tips_mode"
kind = "legacy_acs"
legacy_acs_object = 8
x = 430
y = 320
w = 50
h = 32
action = "pause_tutorial_mode"
focusable = false

[[widgets]]
id = "autorun_label"
kind = "legacy_acs"
legacy_acs_object = 32
x = 310
y = 355
w = 115
h = 32
focusable = false

[[widgets]]
id = "autorun_mode"
kind = "legacy_acs"
legacy_acs_object = 27
x = 435
y = 355
w = 50
h = 32
action = "pause_autorun_mode"
focusable = false

[[widgets]]
id = "abort"
kind = "legacy_acs"
legacy_acs_object = 7
x = 275
y = 390
w = 250
h = 32
action = "pause_abort"
focusable = false
]=]
