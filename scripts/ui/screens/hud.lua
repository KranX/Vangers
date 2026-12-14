-- Live in-game surface HUD: the native ActInt indicators/menus/buttons/
-- panels are bound from hud; drawing and input stay native.
local screen = vangers.api.require("ui/screen")

return screen.new("hud", {})
