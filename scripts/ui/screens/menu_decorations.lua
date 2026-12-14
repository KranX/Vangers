-- Shared menu decorations panel. The layout has no actions; the image widgets
-- only run their own click animation, which the renderer handles directly.
local screen = vangers.api.require("ui/screen")

return screen.new("menu_decorations", {})
