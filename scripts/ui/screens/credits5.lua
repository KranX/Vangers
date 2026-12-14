local screen = vangers.api.require("ui/screen")

local function no_payload(payload)
	return {}
end

return screen.new("credits5", {
	back = no_payload,
})
