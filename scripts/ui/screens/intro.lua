local screen = vangers.api.require("ui/screen")

local function no_payload(payload)
	return {}
end

return screen.new("intro", {
	back = no_payload,
	next = no_payload,
	prev = no_payload,
	play = no_payload,
})
