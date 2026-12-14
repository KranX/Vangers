local screen = vangers.api.require("ui/screen")
local pause = vangers.api.require("ui/screens/pause")

-- The in-game pause (ACS_PAUSE_SCREEN1) has the same actions as the escave
-- pause overlay; only the layout content differs.
return screen.new("pause_game", pause.actions)
