-- Headless screen-flow state machine. Rendering, input, animation and widgets
-- stay in C++; this module only decides which screen is current and validates
-- named UI actions.
vangers.ui = vangers.ui or {}
local ui = vangers.ui

ui.screens = {
	main_menu = "main_menu",
	load_menu = "load_menu",
	options = "options",
	graphics = "graphics",
	sound = "sound",
	controls = "controls",
	controls_movement = "controls_movement",
	controls_utility = "controls_utility",
	controls_combat = "controls_combat",
	controls_camera = "controls_camera",
	controls_misc = "controls_misc",
	credits = "credits",
	credits0 = "credits0",
	credits1 = "credits1",
	credits2 = "credits2",
	credits3 = "credits3",
	credits4 = "credits4",
	credits5 = "credits5",
	credits6 = "credits6",
	credits7 = "credits7",
	credits8 = "credits8",
	intro = "intro",
	settings = "settings",
	new_game = "new_game",
	game = "game",
	escave = "escave",
	escave_chrome = "escave_chrome",
	escave_shop_chrome = "escave_shop_chrome",
	pause = "pause",
	pause_game = "pause_game",
	save = "save",
	save_scr01 = "save_scr01",
	save_scr02 = "save_scr02",
	shop = "shop",
	shop_actint = "shop_actint",
	inventory = "inventory",
	parameters = "parameters",
	dialog = "dialog",
	dialog_actint = "dialog_actint",
	world_message = "world_message",
	hud = "hud",
	results = "results",
	results_chrome = "results_chrome",
	results_detail = "results_detail",
	identification = "identification",
	lan = "lan",
	server = "server",
	server_create = "server_create",
	server_search = "server_search",
	server_isearch = "server_isearch",
	server_searching = "server_searching",
	server_player = "server_player",
	server_player2 = "server_player2",
	server_failed = "server_failed",
	server_register = "server_register",
	server_config_failed = "server_config_failed",
	server_info = "server_info",
	server_chat = "server_chat",
	server_select_game = "server_select_game",
	server_hall_of_fame = "server_hall_of_fame",
	server_game_params = "server_game_params",
	server_game_params1 = "server_game_params1",
	server_game_params2 = "server_game_params2",
	server_game_params3 = "server_game_params3",
	server_game_params4 = "server_game_params4",
	server_host = "server_host",
	server_port = "server_port",
	death = "death",
	quit = "quit",
}

local function screen_set(...)
	local set = {}
	for _, screen in ipairs({ ... }) do
		set[screen] = true
	end
	return set
end

ui.transitions = {
	main_menu = screen_set(
		"load_menu",
		"options",
		"settings",
		"new_game",
		"credits",
		"intro",
		"quit"
	),
	load_menu = screen_set("game", "main_menu"),
	options = screen_set("main_menu", "graphics", "sound", "controls"),
	graphics = screen_set("options"),
	sound = screen_set("options"),
	controls = screen_set(
		"options",
		"controls_movement",
		"controls_utility",
		"controls_combat",
		"controls_camera",
		"controls_misc"
	),
	controls_movement = screen_set("controls", "controls_utility"),
	controls_utility = screen_set("controls", "controls_combat"),
	controls_combat = screen_set("controls", "controls_camera"),
	controls_camera = screen_set("controls", "controls_misc"),
	controls_misc = screen_set("controls", "controls_movement"),
	credits = screen_set(
		"main_menu",
		"credits0",
		"credits1",
		"credits2",
		"credits5",
		"credits6"
	),
	credits0 = screen_set("credits", "credits4"),
	credits1 = screen_set("credits"),
	credits2 = screen_set("credits"),
	credits3 = screen_set("credits4"),
	credits4 = screen_set("credits0", "credits3"),
	credits5 = screen_set("credits"),
	credits6 = screen_set("credits", "credits7"),
	credits7 = screen_set("credits6", "credits8"),
	credits8 = screen_set("credits7"),
	intro = screen_set("main_menu"),
	settings = screen_set("main_menu"),
	new_game = screen_set("game"),
	game = screen_set(
		"escave",
		"shop",
		"inventory",
		"parameters",
		"dialog",
		"results",
		"death",
		"main_menu",
		"pause",
		"pause_game",
		"save",
		"save_scr01",
		"save_scr02"
	),
	escave = screen_set(
		"game",
		"shop",
		"inventory",
		"parameters",
		"death",
		"main_menu",
		"pause",
		"pause_game",
		"save",
		"save_scr01",
		"save_scr02"
	),
	pause = screen_set("game", "escave", "main_menu"),
	pause_game = screen_set("game", "escave", "main_menu"),
	save = screen_set("game", "escave", "main_menu"),
	save_scr01 = screen_set("game", "escave", "main_menu"),
	save_scr02 = screen_set("game", "escave", "main_menu"),
	shop = screen_set("game", "escave", "main_menu"),
	shop_actint = screen_set("shop", "game", "escave"),
	inventory = screen_set("game", "escave"),
	parameters = screen_set("game", "escave"),
	dialog = screen_set("game"),
	results = screen_set("main_menu", "game"),
	identification = {},
	lan = {},
	server = {},
	server_create = {},
	server_search = {},
	server_isearch = {},
	server_searching = {},
	server_player = {},
	server_player2 = {},
	server_failed = {},
	server_register = {},
	server_config_failed = {},
	server_info = {},
	server_chat = {},
	server_select_game = {},
	server_hall_of_fame = {},
	server_game_params = {},
	server_game_params1 = {},
	server_game_params2 = {},
	server_game_params3 = {},
	server_game_params4 = {},
	server_host = {},
	server_port = {},
	death = screen_set("main_menu", "load_menu"),
	quit = {},
}

local function check_screen(screen)
	if type(screen) ~= "string" then
		return "screen must be a string"
	end
	if ui.screens[screen] == nil then
		return "unknown screen: " .. screen
	end
	return nil
end

function ui.can_transition(from, to)
	if check_screen(from) or check_screen(to) then
		return false
	end
	return ui.transitions[from][to] == true
end

function ui.current(state)
	if type(state) ~= "table" or type(state.stack) ~= "table" then
		return nil
	end
	return state.stack[#state.stack]
end

local function copy(state)
	return {
		stack = { table.unpack(state.stack) },
		last_action = state.last_action,
		revision = state.revision,
	}
end

function ui.new(screen)
	local error_message = check_screen(screen)
	if error_message then
		error(error_message, 2)
	end
	return {
		stack = { screen },
		last_action = nil,
		revision = 0,
	}
end

function ui.push(state, screen)
	if type(state) ~= "table" or type(state.stack) ~= "table" or #state.stack == 0 then
		return nil, "ui state is invalid"
	end
	local error_message = check_screen(screen)
	if error_message then
		return nil, error_message
	end
	local from = state.stack[#state.stack]
	if not ui.can_transition(from, screen) then
		return nil, "transition not allowed: " .. from .. " -> " .. screen
	end
	local next_state = copy(state)
	next_state.stack[#next_state.stack + 1] = screen
	next_state.last_action = "open"
	next_state.revision = state.revision + 1
	return next_state
end

function ui.pop(state)
	if type(state) ~= "table" or type(state.stack) ~= "table" then
		return nil, "ui state is invalid"
	end
	if #state.stack <= 1 then
		return nil, "ui stack is empty"
	end
	local next_state = copy(state)
	next_state.stack[#next_state.stack] = nil
	next_state.last_action = "back"
	next_state.revision = state.revision + 1
	return next_state
end

function ui.replace(state, screen)
	if type(state) ~= "table" or type(state.stack) ~= "table" or #state.stack == 0 then
		return nil, "ui state is invalid"
	end
	local error_message = check_screen(screen)
	if error_message then
		return nil, error_message
	end
	local from = state.stack[#state.stack]
	if not ui.can_transition(from, screen) then
		return nil, "transition not allowed: " .. from .. " -> " .. screen
	end
	local next_state = copy(state)
	next_state.stack[#next_state.stack] = screen
	next_state.last_action = "replace"
	next_state.revision = state.revision + 1
	return next_state
end

ui.actions = {
	open = "open",
	back = "back",
	close = "close",
	replace = "replace",
	focus = "focus",
	select = "select",
	scroll = "scroll",
	confirm = "confirm",
	cancel = "cancel",
}

local passive_actions = {
	focus = true,
	select = true,
	scroll = true,
	confirm = true,
	cancel = true,
}

function ui.apply(state, action, payload)
	if type(state) ~= "table" or type(state.stack) ~= "table" then
		return nil, "ui state is invalid"
	end
	if type(action) ~= "string" or ui.actions[action] == nil then
		return nil, "unknown ui action: " .. tostring(action)
	end
	payload = payload or {}
	if type(payload) ~= "table" then
		return nil, "ui payload must be a table"
	end
	if action == "open" then
		if payload.screen == nil then
			return nil, "open requires a screen"
		end
		return ui.push(state, payload.screen)
	elseif action == "back" or action == "close" then
		return ui.pop(state)
	elseif action == "replace" then
		if payload.screen == nil then
			return nil, "replace requires a screen"
		end
		return ui.replace(state, payload.screen)
	end
	if passive_actions[action] then
		if action == "focus" and math.type(payload.index) ~= "integer" then
			return nil, "focus requires an integer index"
		end
		if action == "scroll" and math.type(payload.delta) ~= "integer" then
			return nil, "scroll requires an integer delta"
		end
		local next_state = copy(state)
		next_state.last_action = action
		next_state.revision = state.revision + 1
		next_state.payload = {
			index = payload.index,
			delta = payload.delta,
			name = payload.name,
		}
		return next_state
	end
	return nil, "unsupported ui action: " .. action
end
