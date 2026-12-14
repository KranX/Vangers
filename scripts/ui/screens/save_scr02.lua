local screen = vangers.api.require("ui/screen")
local save = vangers.api.require("ui/screens/save")

-- The three save screens share save_scr.inc in the original source; only the
-- background art and slot offsets differ.
return screen.new("save_scr02", save.actions)
