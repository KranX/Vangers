-- Live escave dialog overlay: the native answer menu and phrase panel are
-- bound from dialog_actint; selection/advance stay on the original ActInt
-- buttons and fncMenuSet events.
local screen = vangers.api.require("ui/screen")

return screen.new("dialog_actint", {})
