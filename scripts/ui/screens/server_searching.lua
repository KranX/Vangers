-- Searching page action validation. The page has no interactive rows; the
-- native timer and ESC cancel keep running in C++.
local screen = vangers.api.require("ui/screen")

return screen.new("server_searching", {})
