-- Live AI/world-message prompt: the native ActInt prompt text block is bound
-- from world_message; drawing and the line timer stay native.
local screen = vangers.api.require("ui/screen")

return screen.new("world_message", {})
