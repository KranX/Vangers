-- C++ layout renderer bridge. The renderer owns pixels, input and focus; this
-- module owns the layout/screen model, resolves text keys, validates named
-- actions through ui/screens and keeps the screen stack in ui/state.
vangers.ui = vangers.ui or {}
local renderer = vangers.ui.renderer or {}
vangers.ui.renderer = renderer

vangers.api.require("data/toml")
vangers.api.require("ui/layout")
vangers.api.require("ui/screen")
vangers.api.require("ui/state")

local layout = vangers.ui.layout
local screen = vangers.ui.screen
local state = vangers.ui
local text = vangers.api.require("ui/text")
local text_api = vangers.content.text

renderer.state = nil

-- Screen transitions that are visible to the user. Screen modules still
-- validate the action; navigation only decides which layout becomes active.
renderer.navigation = {
	main_menu = {
		settings = "options",
		open_load = "load_menu",
		credits = "credits",
		new_game = "intro",
	},
	options = {
		back = "main_menu",
		graphics = "graphics",
		sound = "sound",
		controls = "controls",
	},
	graphics = {
		back = "options",
	},
	sound = {
		back = "options",
	},
	controls = {
		back = "options",
		movement = "controls_movement",
		utility = "controls_utility",
		combat = "controls_combat",
		camera = "controls_camera",
		misc = "controls_misc",
	},
	controls_movement = {
		back = "controls",
		more = "controls_utility",
	},
	controls_utility = {
		back = "controls",
		more = "controls_combat",
	},
	controls_combat = {
		back = "controls",
		more = "controls_camera",
	},
	controls_camera = {
		back = "controls",
		more = "controls_misc",
	},
	controls_misc = {
		back = "controls",
		more = "controls_movement",
	},
	credits = {
		back = "main_menu",
		logo0 = "credits0",
		logo1 = "credits1",
		logo2 = "credits2",
		logo3 = "credits5",
		logo4 = "credits6",
	},
	credits0 = {
		back = "credits",
		more = "credits4",
	},
	credits1 = {
		back = "credits",
	},
	credits2 = {
		back = "credits",
	},
	credits3 = {
		back = "credits4",
	},
	credits4 = {
		back = "credits0",
		more = "credits3",
	},
	credits5 = {
		back = "credits",
	},
	credits6 = {
		back = "credits",
		more = "credits7",
	},
	credits7 = {
		back = "credits6",
		more = "credits8",
	},
	credits8 = {
		back = "credits7",
	},
	intro = {
		back = "main_menu",
	},
	load_menu = {
		back = "main_menu",
	},
	settings = {
		back = "main_menu",
	},
}

-- Actions that the host turns into a session command instead of a screen
-- change. New Game opens the ported intro reader; multiplayer still uses its
-- legacy iScreen object until the network screens are migrated.
renderer.commands = {
	main_menu = {
		multiplayer = "legacy:Multiplayer screen",
		quit = "quit",
	},
	intro = {
		play = "new_game",
	},
	load_menu = {
		select = "load",
	},
}

local screen_cache = {}
local action_cache = {}
local model_cache = {}

local function get_screen(name)
	if type(name) ~= "string" or name == "" then
		error("screen name must be a non-empty string", 3)
	end
	if screen_cache[name] == nil then
		screen_cache[name] = vangers.api.require("ui/screens/" .. name)
	end
	return screen_cache[name]
end

local function allowed_actions(name, definition)
	if action_cache[name] == nil then
		local set = {}
		for action in pairs(definition.actions or {}) do
			set[action] = true
		end
		action_cache[name] = set
	end
	return action_cache[name]
end

local function screen_model(name)
	if model_cache[name] ~= nil then
		return model_cache[name]
	end
	local definition = get_screen(name)
	local loaded, error_message =
		layout.load("ui/layouts/" .. name, allowed_actions(name, definition))
	if loaded == nil then
		return nil, error_message
	end
	if loaded.name ~= name then
		return nil, "layout name does not match screen: " .. tostring(loaded.name)
	end
	local widgets = {}
	for _, widget in ipairs(loaded.widgets) do
		local label = ""
		if widget.text ~= nil then
			label = text_api.require(text, widget.text)
		end
		-- Trigger states are centered inside the widest state in the original
		-- iscreen object. The alternate catalog key lets the renderer compute
		-- that width without hardcoding language metrics.
		local alt_label = ""
		if widget.alt_text ~= nil then
			alt_label = text_api.require(text, widget.alt_text)
		end
		-- The original iscreen compiled separate X constants for the English
		-- and localized menus (PosX1/PosX2). A layout keeps the English
		-- geometry as its base and may override individual columns with x_ru.
		local x = widget.x
		local y = widget.y
		local w = widget.w
		local h = widget.h
		if text.language == "ru" then
			x = widget.x_ru or x
			y = widget.y_ru or y
			w = widget.w_ru or w
			h = widget.h_ru or h
		end
		-- ActInt fncMenu source rows. The C++ renderer validates the live menu
		-- against these labels/functions; the native menu keeps drawing.
		local rows = {}
		for _, row in ipairs(widget.rows or {}) do
			rows[#rows + 1] = {
				text = row.text,
				label = text_api.require(text, row.text),
				["function"] = row["function"],
				submenu = row.submenu,
				bitmap_submenu = row.bitmap_submenu,
			}
		end
		widgets[#widgets + 1] = {
			id = widget.id,
			kind = widget.kind,
			x = x,
			y = y,
			w = w,
			h = h,
			label = label,
			alt_label = alt_label,
			menu_type = widget.menu_type,
			visible_items = widget.visible_items,
			menu_range_font = widget.range_font or false,
			menu_bitmap = widget.bml or "",
			menu_ibs = widget.ibs or "",
			rows = rows,
			text = widget.text,
			action = widget.action or "",
			font = widget.font,
			terrain = widget.terrain,
			level = widget.level,
			scale = widget.scale,
			max_value = widget.max_value,
			control = widget.control,
			control_slot = widget.control_slot,
			space = widget.space,
			file = widget.file,
			variants = widget.variants,
			legacy_object = widget.legacy_object,
			native_object = widget.native_object,
			native_text = widget.native_text,
			native_center = widget.native_center,
			native_terrain = widget.native_terrain,
			acs_id = widget.acs_id,
			acs_font = widget.acs_font,
			acs_iscreen_font = widget.acs_iscreen_font,
			acs_string_len = widget.acs_string_len,
			acs_space = widget.acs_space,
			acs_align = widget.acs_align,
			acs_colors = widget.acs_colors,
			acs_resource = widget.acs_resource,
			acs_secondary_resource = widget.acs_secondary_resource,
			acs_active_w = widget.acs_active_w,
			acs_active_h = widget.acs_active_h,
			acs_background = widget.acs_background,
			acs_slot = widget.acs_slot,
			acs_sequence = widget.acs_sequence,
			acs_frame_start = widget.acs_frame_start,
			acs_frame_end = widget.acs_frame_end,
			acs_frame_delta = widget.acs_frame_delta,
			legacy_actint_button = widget.legacy_actint_button,
			legacy_actint_matrix = widget.legacy_actint_matrix,
			legacy_actint_counter = widget.legacy_actint_counter,
			legacy_actint_info_panel = widget.legacy_actint_info_panel,
			legacy_actint_ibs = widget.legacy_actint_ibs,
			legacy_actint_menu = widget.legacy_actint_menu,
			legacy_actint_panel_type = widget.legacy_actint_panel_type,
			legacy_actint_avi = widget.legacy_actint_avi,
			legacy_actint_quest_menu = widget.legacy_actint_quest_menu,
			legacy_actint_prompt = widget.legacy_actint_prompt,
			legacy_actint_indicator = widget.legacy_actint_indicator,
			files = widget.files,
			titles = widget.titles,
			title_id = widget.title_id,
			page_lines = widget.page_lines,
			press_scale = widget.press_scale,
			obj_x = widget.obj_x,
			obj_y = widget.obj_y,
			shadow_size = widget.shadow_size,
			align_y = widget.align_y,
			align_offs_y = widget.align_offs_y,
			bmp_level = widget.bmp_level,
			align = widget.align,
			align_offs = widget.align_offs,
			row_height = widget.row_height,
			focusable = widget.focusable,
			visible = widget.visible,
		}
	end
	local model = {
		name = name,
		width = loaded.width,
		height = loaded.height,
		acs_screen_id = loaded.acs_screen_id,
		acs_background_id = loaded.acs_background_id,
		acs_background = loaded.acs_background,
		widgets = widgets,
	}
	model_cache[name] = model
	return model
end

-- Selects the UI catalog language and drops resolved screen models so the next
-- start/model call resolves every label again. The catalog object itself stays
-- stable, which keeps callers that already hold it valid.
function renderer.set_language(language)
	local code = text.select(language)
	for name in pairs(model_cache) do
		model_cache[name] = nil
	end
	return code
end

function renderer.language()
	return text.language
end

-- Resolves one catalog key for C++-generated labels (save slots, status
-- messages) so they follow the same language as the layout model.
function renderer.text(key)
	return text_api.require(text, key)
end

function renderer.start(name)
	local definition = get_screen(name)
	local model, error_message = screen_model(name)
	if model == nil then
		return nil, error_message
	end
	renderer.state = state.new(definition.name)
	return model
end

function renderer.current()
	return state.current(renderer.state)
end

function renderer.model(name)
	local model, error_message = screen_model(name)
	if model == nil then
		return nil, error_message
	end
	return model
end

local function payload_fields(payload)
	if payload == nil then
		return {}
	end
	if type(payload) ~= "table" then
		error("ui payload must be a table", 3)
	end
	return payload
end

function renderer.activate(name, action, payload)
	if renderer.state == nil then
		local _, error_message = renderer.start(name)
		if renderer.state == nil then
			return nil, error_message
		end
	end
	local current = renderer.current()
	if current ~= name then
		return nil, "screen is not active: " .. name
	end
	local definition = get_screen(name)
	if not screen.can(definition, action) then
		return nil, "unknown screen action: " .. tostring(action)
	end
	local fields, error_message = screen.validate(definition, action, payload_fields(payload))
	if fields == nil then
		return nil, error_message
	end

	local target = renderer.navigation[name] and renderer.navigation[name][action]
	if target ~= nil then
		local next_state, transition_error = state.push(renderer.state, target)
		if next_state == nil then
			return nil, transition_error
		end
		renderer.state = next_state
		return {
			ok = true,
			action = action,
			screen = target,
			fields = fields,
		}
	end

	if action == "back" or action == "close" then
		local next_state, transition_error = state.pop(renderer.state)
		if next_state == nil then
			return nil, transition_error
		end
		renderer.state = next_state
		return {
			ok = true,
			action = action,
			screen = state.current(next_state),
			fields = fields,
		}
	end

	local command = renderer.commands[name] and renderer.commands[name][action]
	return {
		ok = true,
		action = action,
		screen = name,
		command = command,
		fields = fields,
	}
end

-- Focus is owned by the C++ renderer; these helpers only validate the layout
-- order and keep the headless tests on the same rules.
function renderer.focus_order(name)
	local model, error_message = screen_model(name)
	if model == nil then
		return nil, error_message
	end
	return layout.focus_order(model)
end

function renderer.next_focus(name, current_id, delta)
	local model, error_message = screen_model(name)
	if model == nil then
		return nil, error_message
	end
	return layout.next_focus(model, current_id, delta)
end

function renderer.hit_test(name, x, y)
	local model, error_message = screen_model(name)
	if model == nil then
		return nil, error_message
	end
	return layout.hit_test(model, x, y)
end

return renderer
