local screen = vangers.api.require("ui/screen")

local function no_payload(payload)
	return {}
end

return screen.new("credits1", {
	back = no_payload,
})
