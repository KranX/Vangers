local screen = vangers.api.require("ui/screen")

return screen.new("parameters", {
	select_mech = function(payload)
		local mech = screen.name(payload.mech, "mech")
		if mech == nil then
			return nil, "mech must be a non-empty name"
		end
		return { mech = mech }
	end,
	close = function()
		return {}
	end,
})
