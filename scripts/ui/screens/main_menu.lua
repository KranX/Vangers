local screen = vangers.api.require("ui/screen")

local function no_payload(payload)
	return {}
end

local function has_save(payload)
	if payload.has_save ~= true then
		return nil, "continue requires a save"
	end
	return {}
end

local function load(payload)
	if payload.has_save ~= true then
		return nil, "load requires a save"
	end
	return {}
end

return screen.new("main_menu", {
	new_game = no_payload,
	continue_game = has_save,
	open_load = no_payload,
	load = load,
	settings = no_payload,
	multiplayer = no_payload,
	credits = no_payload,
	quit = no_payload,
})
