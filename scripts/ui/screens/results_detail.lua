-- Live per-player multiplayer results page. The native iscreen keeps drawing
-- the values and running the Back event; the rows on this page are not
-- selectable, so only `back` is validated by the layout.
local screen = vangers.api.require("ui/screen")

return screen.new("results_detail", {
	back = function()
		return {}
	end,
})
