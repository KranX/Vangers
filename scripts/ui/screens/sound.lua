local screen = vangers.api.require("ui/screen")

-- The legacy scroller uses 26 discrete steps; the renderer converts the click
-- position on the segmented bar into this raw value.
local function volume(payload)
	local channel = screen.name(payload.channel, "channel")
	if channel ~= "sound" and channel ~= "music" then
		return nil, "channel must be sound or music"
	end
	local value = screen.int(payload.value, 0, 26, "volume")
	if value == nil then
		return nil, "volume must be an integer in 0..26"
	end
	return { channel = channel, value = value }
end

return screen.new("sound", {
	toggle_sound = function()
		return {}
	end,
	toggle_music = function()
		return {}
	end,
	toggle_panning = function()
		return {}
	end,
	toggle_engine_noise = function()
		return {}
	end,
	toggle_background = function()
		return {}
	end,
	set_volume = volume,
	back = function()
		return {}
	end,
})
