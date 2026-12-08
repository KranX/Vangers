-- Live AI/world-message prompt. The line text/timings come from
-- `ui/panels/world_messages` through the live bridge; ActInt still composes and
-- draws the prompt. The layout binds the native prompt block and owns its
-- structure/hit box while the native text timer keeps running.
return [=[
name = "world_message"
width = 800
height = 600

[[widgets]]
id = "prompt_backdrop"
kind = "panel"
x = 0
y = 0
w = 800
h = 600
focusable = false

[[widgets]]
id = "prompt"
kind = "legacy_actint"
x = 0
y = 0
w = 800
h = 600
legacy_actint_prompt = 1
focusable = false
]=]
