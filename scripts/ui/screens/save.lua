local screen = vangers.api.require("ui/screen")

local function slot(payload)
	local value, error_message = screen.int(payload.slot or -1, 0, 7, "slot")
	if value == nil then
		return nil, error_message
	end
	return { slot = value }
end

return screen.new("save", {
	save_slot = slot,
	save_ok = function()
		return {}
	end,
	save_cancel = function()
		return {}
	end,
})
