local screen = vangers.api.require("ui/screen")

local function volume(payload)
	local channel = screen.name(payload.channel, "channel")
	if channel == nil then
		return nil, "channel must be a non-empty name"
	end
	local value = screen.int(payload.value, 0, 100, "volume")
	if value == nil then
		return nil, "volume must be an integer in 0..100"
	end
	return { channel = channel, value = value }
end

local function fullscreen(payload)
	local enabled = screen.bool(payload.enabled, "fullscreen")
	if enabled == nil then
		return nil, "fullscreen must be a boolean"
	end
	return { enabled = enabled }
end

return screen.new("settings", {
	set_volume = volume,
	set_fullscreen = fullscreen,
	back = function()
		return {}
	end,
})
