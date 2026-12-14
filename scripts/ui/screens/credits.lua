local screen = vangers.api.require("ui/screen")

local function no_payload(payload)
	return {}
end

return screen.new("credits", {
	back = no_payload,
	logo0 = no_payload,
	logo1 = no_payload,
	logo2 = no_payload,
	logo3 = no_payload,
	logo4 = no_payload,
})
