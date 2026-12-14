-- Live escave shop ActInt overlay. The native fncMenu/invMatrix/InfoPanel
-- objects own selection and drawing; this screen currently validates the empty
-- overlay model while the ten shop buttons stay in `escave_shop_chrome`.
local screen = vangers.api.require("ui/screen")

return screen.new("shop_actint", {})
