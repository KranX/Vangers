-- Live AI/world-message prompt. The line text/timings come from
-- `ui/panels/world_messages` through the live bridge; ActInt still composes and
-- draws the prompt. The layout owns the world-message state and hit area, but
-- no longer binds the native prompt block: the panel is the whole message
-- surface, and C++ only checks that `aScrDisp->curPrompt` is visible.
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
]=]
