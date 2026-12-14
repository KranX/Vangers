-- Join-server page actions. The native iScreen keeps drawing the page and
-- running the Back/LAN/Internet events; the layout only names the source
-- intents before the original click is forwarded.
local screen = vangers.api.require("ui/screen")

return screen.new("server", {
	back = function()
		return {}
	end,
	lan = function()
		return {}
	end,
	inet = function()
		return {}
	end,
})
