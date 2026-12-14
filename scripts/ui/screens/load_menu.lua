local screen = vangers.api.require("ui/screen")

return screen.new("load_menu", {
	select = function(payload)
		local slot = screen.int(payload.slot, 0, 9, "slot")
		if slot == nil then
			return nil, "slot must be an integer in 0..9"
		end
		if payload.has_save ~= true then
			return nil, "slot is empty"
		end
		return { slot = slot }
	end,
	back = function()
		return {}
	end,
})
