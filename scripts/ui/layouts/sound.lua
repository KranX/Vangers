-- Sound options. Mirrors the original iscreen "Sound screen": label/value
-- rows over the heightmap, ON/OFF triggers per channel group and two segmented
-- volume sliders drawn from the legacy snd_shp bitmap. The geometry matches the
-- English iscreen constants (PosX1); the layout is shared by all catalogs.
--
-- The legacy triggers are not selectable objects, so they never rest engraved;
-- focusable is false for every button here and the rise animation is skipped.
return [=[
name = "sound"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 40
text = "sound.title"
font = 0
terrain = 4
level = 150
align = "center"

[[widgets]]
id = "sound_effects_label"
kind = "label"
x = 130
x_ru = 115
y = 80
w = 380
h = 40
text = "sound.effects"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "sound_effects"
kind = "button"
x = 530
x_ru = 510
y = 80
w = 100
h = 40
text = "sound.on"
alt_text = "sound.off"
action = "toggle_sound"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

[[widgets]]
id = "music_label"
kind = "label"
x = 220
x_ru = 213
y = 125
w = 380
h = 40
text = "sound.music"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "music"
kind = "button"
x = 530
x_ru = 510
y = 125
w = 100
h = 40
text = "sound.on"
alt_text = "sound.off"
action = "toggle_music"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

[[widgets]]
id = "panning_label"
kind = "label"
x = 130
x_ru = 122
y = 170
w = 380
h = 40
text = "sound.panning"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "panning"
kind = "button"
x = 530
x_ru = 510
y = 170
w = 100
h = 40
text = "sound.on"
alt_text = "sound.off"
action = "toggle_panning"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

[[widgets]]
id = "engine_noise_label"
kind = "label"
x = 170
x_ru = 108
y = 215
w = 340
h = 40
text = "sound.engine"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "engine_noise"
kind = "button"
x = 530
x_ru = 510
y = 215
w = 100
h = 40
text = "sound.on"
alt_text = "sound.off"
action = "toggle_engine_noise"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

[[widgets]]
id = "background_label"
kind = "label"
x = 110
x_ru = 146
y = 260
w = 400
h = 40
text = "sound.background"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "background"
kind = "button"
x = 530
x_ru = 510
y = 260
w = 100
h = 40
text = "sound.on"
alt_text = "sound.off"
action = "toggle_background"
font = 3
terrain = 4
level = 150
space = 2
focusable = false

[[widgets]]
id = "sound_volume_label"
kind = "label"
x = 160
x_ru = 122
y = 305
w = 260
h = 40
text = "sound.sound_volume"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "sound_volume"
kind = "slider"
x = 430
x_ru = 432
y = 305
w = 308
h = 30
action = "set_volume"
max_value = 26
focusable = false

[[widgets]]
id = "music_volume_label"
kind = "label"
x = 160
x_ru = 106
y = 350
w = 260
h = 40
text = "sound.music_volume"
font = 3
terrain = 2
level = 150
space = 2

[[widgets]]
id = "music_volume"
kind = "slider"
x = 430
x_ru = 432
y = 350
w = 308
h = 30
action = "set_volume"
max_value = 26
focusable = false

[[widgets]]
id = "back"
kind = "button"
x = 0
y = 400
w = 800
h = 40
text = "sound.back"
action = "back"
font = 3
terrain = 2
level = 150
space = 5
align = "center"
focusable = false
]=]
