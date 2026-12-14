-- Live multiplayer results page. The native iscreen keeps drawing the ten
-- Place/Prm/NumStr rows and running the row press/smooth events; the headless
-- `results` model stays a separate 640x480 summary screen.
local screen = vangers.api.require("ui/screen")

return screen.new("results_chrome", {
	details = function()
		return {}
	end,
	back = function()
		return {}
	end,
})
