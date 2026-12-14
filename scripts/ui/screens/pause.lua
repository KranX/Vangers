local screen = vangers.api.require("ui/screen")

local function volume(payload)
	local value, error_message = screen.int(payload.value or 0, 0, 256, "value")
	if value == nil then
		return nil, error_message
	end
	return { value = value }
end

return screen.new("pause", {
	pause_resume = function()
		return {}
	end,
	pause_abort = function()
		return {}
	end,
	pause_sound_mode = function()
		return {}
	end,
	pause_music_mode = function()
		return {}
	end,
	pause_tutorial_mode = function()
		return {}
	end,
	pause_autorun_mode = function()
		return {}
	end,
	pause_sound_volume = volume,
	pause_music_volume = volume,
})
