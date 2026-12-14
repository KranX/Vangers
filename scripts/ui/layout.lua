-- Renderer-free static layout pipeline. Layouts are authored as TOML, parsed
-- into a validated widget model, and exposed to the headless UI/screen code.
-- The renderer still owns fonts, sprites, input focus and pixels; this module
-- only guarantees that screen geometry/actions are data-driven and checked.
vangers.ui = vangers.ui or {}
local layout = vangers.ui.layout or {}
vangers.ui.layout = layout

layout.kind = {
	panel = "panel",
	label = "label",
	button = "button",
	list = "list",
	text = "text",
	text_reader = "text_reader",
	image = "image",
	-- An invisible interactive rectangle: the native screen keeps drawing its
	-- own text/art, while the layout owns the click geometry and action name.
	hitbox = "hitbox",
	input = "input",
	slider = "slider",
	key = "key",
	info_panel = "info_panel",
	-- Source model of a native ActInt fncMenu: the layout names the menu type,
	-- chrome assets and rows; C++ validates the live menu and ActInt keeps
	-- drawing and running it.
	actint_menu = "actint_menu",
	acs_input = "acs_input",
	acs_scroller = "acs_scroller",
	acs_base = "acs_base",
}

local valid_kinds = {
	panel = true,
	label = true,
	button = true,
	list = true,
	text = true,
	text_reader = true,
	image = true,
	hitbox = true,
	input = true,
	slider = true,
	key = true,
	info_panel = true,
	legacy_actint = true,
	actint_menu = true,
	acs_input = true,
	acs_scroller = true,
	acs_base = true,
}

local function fail(message)
	error(message, 3)
end

local function check_integer(value, label, minimum, maximum)
	if math.type(value) ~= "integer" then
		fail(label .. " must be an integer")
	end
	if minimum ~= nil and value < minimum then
		fail(label .. " must be at least " .. minimum)
	end
	if maximum ~= nil and value > maximum then
		fail(label .. " must be at most " .. maximum)
	end
end

local function check_string(value, label)
	if type(value) ~= "string" or value == "" then
		fail(label .. " must be a non-empty string")
	end
end

function layout.parse(source)
	assert(type(source) == "string", "layout source must be a TOML string")
	if type(vangers.content.toml) ~= "table" or type(vangers.content.toml.parse) ~= "function" then
		fail("vangers.content.toml is not loaded; require data/toml first")
	end
	return vangers.content.toml.parse(source)
end

function layout.validate(screen, allowed_actions)
	if type(screen) ~= "table" then
		return nil, "layout must be a table"
	end
	local ok, err = pcall(function()
		check_string(screen.name, "layout.name")
		check_integer(screen.width, "layout.width", 1, 8192)
		check_integer(screen.height, "layout.height", 1, 8192)
		if screen.acs_screen_id ~= nil then
			check_integer(screen.acs_screen_id, "layout.acs_screen_id", 0, 65535)
		end
		if screen.acs_background_id ~= nil then
			check_integer(screen.acs_background_id, "layout.acs_background_id", 1, 65535)
		end
		if screen.acs_background ~= nil then
			check_string(screen.acs_background, "layout.acs_background")
		end
		if screen.widgets == nil then
			fail("layout.widgets must be an array")
		end
		if type(screen.widgets) ~= "table" then
			fail("layout.widgets must be an array")
		end
		local ids = {}
		local acs_ids = {}
		local has_info_panel = false
		for index, widget in ipairs(screen.widgets) do
			local label = "layout.widgets[" .. index .. "]"
			if type(widget) ~= "table" then
				fail(label .. " must be a table")
			end
			check_string(widget.id, label .. ".id")
			if ids[widget.id] ~= nil then
				fail("duplicate widget id: " .. widget.id)
			end
			ids[widget.id] = true
			check_string(widget.kind, label .. ".kind")
			if not valid_kinds[widget.kind] then
				fail(label .. ".kind is unsupported: " .. widget.kind)
			end
			if widget.kind == "info_panel" then
				has_info_panel = true
			end
			check_integer(widget.x, label .. ".x", 0, screen.width)
			check_integer(widget.y, label .. ".y", 0, screen.height)
			check_integer(widget.w, label .. ".w", 1, screen.width)
			check_integer(widget.h, label .. ".h", 1, screen.height)
			if widget.x + widget.w > screen.width or widget.y + widget.h > screen.height then
				fail(label .. " falls outside the screen bounds")
			end
			if widget.x_ru ~= nil then
				check_integer(widget.x_ru, label .. ".x_ru", 0, screen.width)
			end
			if widget.y_ru ~= nil then
				check_integer(widget.y_ru, label .. ".y_ru", 0, screen.height)
			end
			if widget.w_ru ~= nil then
				check_integer(widget.w_ru, label .. ".w_ru", 1, screen.width)
			end
			if widget.h_ru ~= nil then
				check_integer(widget.h_ru, label .. ".h_ru", 1, screen.height)
			end
			local ru_x = widget.x_ru or widget.x
			local ru_y = widget.y_ru or widget.y
			local ru_w = widget.w_ru or widget.w
			local ru_h = widget.h_ru or widget.h
			if ru_x + ru_w > screen.width or ru_y + ru_h > screen.height then
				fail(label .. " falls outside the screen bounds in the RU layout")
			end
			if widget.kind == "actint_menu" then
				check_integer(widget.menu_type, label .. ".menu_type", 1, 65535)
				check_integer(widget.visible_items, label .. ".visible_items", 1, 64)
				if widget.range_font ~= nil and type(widget.range_font) ~= "boolean" then
					fail(label .. ".range_font must be a boolean")
				end
				if widget.bml ~= nil then
					check_string(widget.bml, label .. ".bml")
				end
				if widget.ibs ~= nil then
					check_string(widget.ibs, label .. ".ibs")
				end
				if type(widget.rows) ~= "table" or #widget.rows == 0 then
					fail(label .. ".rows must describe the function-menu content")
				end
				for row_index, row in ipairs(widget.rows) do
					local row_label = label .. ".rows[" .. row_index .. "]"
					if type(row) ~= "table" then
						fail(row_label .. " must be a table")
					end
					check_string(row.text, row_label .. ".text")
					check_integer(row["function"], row_label .. ".function", 0, 65535)
					if row.submenu ~= nil then
						check_integer(row.submenu, row_label .. ".submenu", 1, 65535)
					end
					if row.bitmap_submenu ~= nil then
						check_integer(row.bitmap_submenu, row_label .. ".bitmap_submenu", 1, 65535)
					end
				end
			elseif widget.rows ~= nil then
				fail(label .. ".rows requires an actint_menu widget")
			end
			if widget.kind == "label" or widget.kind == "button" then
				if widget.native_text ~= true then
					check_string(widget.text, label .. ".text")
				end
			end
			if (widget.kind == "text" or widget.kind == "image") then
				check_string(widget.file, label .. ".file")
			end
			if widget.variants ~= nil then
				if type(widget.variants) ~= "table" then
					fail(label .. ".variants must be an array")
				end
				local seen_locations = {}
				for variant_index, variant in ipairs(widget.variants) do
					local vlabel = label .. ".variants[" .. variant_index .. "]"
					if type(variant) ~= "table" then
						fail(vlabel .. " must be a table")
					end
					check_integer(variant.location, vlabel .. ".location", 0, 63)
					if seen_locations[variant.location] ~= nil then
						fail("duplicate location variant: " .. variant.location)
					end
					seen_locations[variant.location] = true
					check_integer(variant.x, vlabel .. ".x", 0, screen.width)
					check_integer(variant.y, vlabel .. ".y", 0, screen.height)
					check_integer(variant.w, vlabel .. ".w", 1, screen.width)
					check_integer(variant.h, vlabel .. ".h", 1, screen.height)
					if variant.x + variant.w > screen.width or
						variant.y + variant.h > screen.height then
						fail(vlabel .. " falls outside the screen bounds")
					end
					check_string(variant.file, vlabel .. ".file")
					if variant.level ~= nil then
						check_integer(variant.level, vlabel .. ".level", 0, 255)
					end
					if variant.bmp_level ~= nil then
						check_integer(variant.bmp_level, vlabel .. ".bmp_level", 0, 255)
					end
				end
			end
			if widget.legacy_object ~= nil then
				check_string(widget.legacy_object, label .. ".legacy_object")
			end
			if widget.native_object ~= nil then
				check_string(widget.native_object, label .. ".native_object")
			end
			if widget.native_text ~= nil then
				if type(widget.native_text) ~= "boolean" then
					fail(label .. ".native_text must be a boolean")
				end
			end
			if widget.native_center ~= nil then
				if type(widget.native_center) ~= "boolean" then
					fail(label .. ".native_center must be a boolean")
				end
			end
			if widget.native_terrain ~= nil then
				if type(widget.native_terrain) ~= "boolean" then
					fail(label .. ".native_terrain must be a boolean")
				end
			end
			if widget.kind == "acs_input" or widget.kind == "acs_scroller" or
				widget.kind == "acs_base" then
				check_integer(widget.acs_id, label .. ".acs_id", 1, 65535)
				if acs_ids[widget.acs_id] ~= nil then
					fail("duplicate acs_id: " .. widget.acs_id)
				end
				acs_ids[widget.acs_id] = true
				if widget.kind == "acs_input" then
					check_integer(widget.acs_font, label .. ".acs_font", 0, 7)
					check_integer(widget.acs_string_len, label .. ".acs_string_len", 1, 255)
					check_integer(widget.acs_space, label .. ".acs_space", 0, 32)
					if widget.acs_align == nil then
						widget.acs_align = "center"
					end
					if widget.acs_align ~= "left" and widget.acs_align ~= "center" then
						fail(label .. ".acs_align must be left or center")
					end
					if type(widget.acs_colors) ~= "table" or #widget.acs_colors ~= 3 then
						fail(label .. ".acs_colors must have three entries")
					end
					for index, color in ipairs(widget.acs_colors) do
						check_integer(color, label .. ".acs_colors[" .. index .. "]", -1, 65535)
					end
				end
				if widget.kind == "acs_scroller" then
					check_string(widget.acs_resource, label .. ".acs_resource")
					if widget.acs_secondary_resource ~= nil then
						check_string(widget.acs_secondary_resource,
							label .. ".acs_secondary_resource")
					end
					check_integer(widget.max_value, label .. ".max_value", 1, 65535)
					check_integer(widget.acs_active_w, label .. ".acs_active_w", 0, 8192)
					check_integer(widget.acs_active_h, label .. ".acs_active_h", 0, 8192)
					if type(widget.acs_colors) ~= "table" or #widget.acs_colors ~= 2 then
						fail(label .. ".acs_colors must have two entries")
					end
					check_integer(widget.acs_colors[1], label .. ".acs_colors[1]", -1, 65535)
					check_integer(widget.acs_colors[2], label .. ".acs_colors[2]", -1, 65535)
					if widget.acs_background ~= nil and
						type(widget.acs_background) ~= "boolean" then
						fail(label .. ".acs_background must be a boolean")
					end
				end
				if widget.kind == "acs_base" then
					check_string(widget.acs_resource, label .. ".acs_resource")
					if widget.acs_sequence ~= nil then
						check_integer(widget.acs_sequence, label .. ".acs_sequence", 1, 65535)
						if widget.acs_frame_start == nil then
							widget.acs_frame_start = 0
						end
						if widget.acs_frame_end == nil then
							widget.acs_frame_end = -1
						end
						if widget.acs_frame_delta == nil then
							widget.acs_frame_delta = 1
						end
						check_integer(widget.acs_frame_start, label .. ".acs_frame_start", -1, 65535)
						check_integer(widget.acs_frame_end, label .. ".acs_frame_end", -1, 65535)
						check_integer(widget.acs_frame_delta, label .. ".acs_frame_delta", -255, 255)
					end
				end
				if widget.acs_slot ~= nil then
					check_integer(widget.acs_slot, label .. ".acs_slot", 0, 255)
				end
			end
			if widget.kind == "legacy_actint" then
				local bindings = 0
				if widget.legacy_actint_button ~= nil then
					check_integer(widget.legacy_actint_button, label .. ".legacy_actint_button", 1, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_matrix ~= nil then
					check_integer(widget.legacy_actint_matrix, label .. ".legacy_actint_matrix", 0, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_counter ~= nil then
					check_integer(widget.legacy_actint_counter, label .. ".legacy_actint_counter", 1, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_info_panel ~= nil then
					check_integer(widget.legacy_actint_info_panel, label .. ".legacy_actint_info_panel", 1, 3)
					bindings = bindings + 1
				end
				if widget.legacy_actint_ibs ~= nil then
					check_integer(widget.legacy_actint_ibs, label .. ".legacy_actint_ibs", 0, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_menu ~= nil then
					check_integer(widget.legacy_actint_menu, label .. ".legacy_actint_menu", 1, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_panel_type ~= nil then
					check_integer(widget.legacy_actint_panel_type, label .. ".legacy_actint_panel_type", 1, 9999)
					bindings = bindings + 1
				end
				if widget.legacy_actint_avi ~= nil then
					check_integer(widget.legacy_actint_avi, label .. ".legacy_actint_avi", 1, 1)
					bindings = bindings + 1
				end
				if widget.legacy_actint_quest_menu ~= nil then
					check_integer(widget.legacy_actint_quest_menu, label .. ".legacy_actint_quest_menu", 1, 1)
					bindings = bindings + 1
				end
				if widget.legacy_actint_prompt ~= nil then
					check_integer(widget.legacy_actint_prompt, label .. ".legacy_actint_prompt", 1, 1)
					bindings = bindings + 1
				end
				if widget.legacy_actint_indicator ~= nil then
					check_integer(widget.legacy_actint_indicator, label .. ".legacy_actint_indicator", 0, 9999)
					bindings = bindings + 1
				end
				if bindings ~= 1 then
					fail(label .. " must name exactly one ActInt binding")
				end
			end
			if widget.kind == "text_reader" then
				if type(widget.files) ~= "table" or #widget.files == 0 then
					fail(label .. ".files must be a non-empty array")
				end
				for index, file in ipairs(widget.files) do
					check_string(file, label .. ".files[" .. index .. "]")
				end
				if type(widget.titles) ~= "table" or #widget.titles ~= #widget.files then
					fail(label .. ".titles must match files")
				end
				for index, title in ipairs(widget.titles) do
					check_string(title, label .. ".titles[" .. index .. "]")
				end
				check_string(widget.title_id, label .. ".title_id")
				if widget.page_lines == nil then
					fail(label .. ".page_lines is required")
				end
				check_integer(widget.page_lines, label .. ".page_lines", 1, 100)
			end
			if widget.press_scale ~= nil then
				check_integer(widget.press_scale, label .. ".press_scale", -255, 0)
			end
			if widget.obj_x ~= nil then
				check_integer(widget.obj_x, label .. ".obj_x", 0, screen.width)
			end
			if widget.obj_y ~= nil then
				check_integer(widget.obj_y, label .. ".obj_y", 0, screen.height)
			end
			if widget.shadow_size ~= nil then
				check_integer(widget.shadow_size, label .. ".shadow_size", 0, 255)
			end
			if widget.bmp_level ~= nil then
				check_integer(widget.bmp_level, label .. ".bmp_level", 0, 255)
			end
			if widget.align_y ~= nil then
				if widget.align_y ~= "top" and widget.align_y ~= "center" and
					widget.align_y ~= "bottom" then
					fail(label .. ".align_y must be top, center or bottom")
				end
			end
			if widget.kind == "button" then
				check_string(widget.action, label .. ".action")
			end
			if widget.alt_text ~= nil then
				check_string(widget.alt_text, label .. ".alt_text")
			end
			if widget.kind == "key" then
				-- iKEY_MAX_ID is 38; IDs 1..37 are the legacy control slots.
				check_integer(widget.control, label .. ".control", 1, 37)
				if widget.control_slot == nil then
					widget.control_slot = 0
				end
				check_integer(widget.control_slot, label .. ".control_slot", 0, 1)
			end
			if widget.action ~= nil then
				check_string(widget.action, label .. ".action")
				if allowed_actions ~= nil and allowed_actions[widget.action] ~= true then
					fail(label .. ".action is not registered: " .. widget.action)
				end
			end
			if widget.focusable ~= nil and type(widget.focusable) ~= "boolean" then
				fail(label .. ".focusable must be a boolean")
			end
			if widget.visible ~= nil and type(widget.visible) ~= "boolean" then
				fail(label .. ".visible must be a boolean")
			end
			if widget.font ~= nil then
				check_integer(widget.font, label .. ".font", 0, 7)
			end
			if widget.terrain ~= nil then
				check_integer(widget.terrain, label .. ".terrain", -1, 15)
			end
			if widget.level ~= nil then
				check_integer(widget.level, label .. ".level", 0, 255)
			end
			if widget.scale ~= nil then
				check_integer(widget.scale, label .. ".scale", 1, 1024)
			end
			if widget.max_value ~= nil then
				local max_value_limit = widget.kind == "acs_scroller" and 65535 or 255
				check_integer(widget.max_value, label .. ".max_value", 1, max_value_limit)
			end
			if widget.space ~= nil then
				check_integer(widget.space, label .. ".space", 0, 32)
			end
			if widget.align ~= nil then
				if widget.align ~= "left" and widget.align ~= "center" and
					widget.align ~= "right" then
					fail(label .. ".align must be left, center or right")
				end
			end
			if widget.align_offs ~= nil then
				check_integer(widget.align_offs, label .. ".align_offs", -2048, 2048)
			end
			if widget.align_offs_y ~= nil then
				check_integer(widget.align_offs_y, label .. ".align_offs_y", -2048, 2048)
			end
			if widget.row_height ~= nil then
				check_integer(widget.row_height, label .. ".row_height", 1, 512)
			end
		end
		if has_info_panel then
			if type(screen.lines) ~= "table" or #screen.lines == 0 then
				fail("layout.lines must describe the info_panel content")
			end
			for index, line in ipairs(screen.lines) do
				local label = "layout.lines[" .. index .. "]"
				if type(line) ~= "table" then
					fail(label .. " must be a table")
				end
				if type(line.text) ~= "string" then
					fail(label .. ".text must be a string")
				end
				if line.value ~= nil then
					check_string(line.value, label .. ".value")
				end
				if line.highlight_at ~= nil then
					check_integer(line.highlight_at, label .. ".highlight_at", 0, 1000)
				end
			end
		elseif screen.lines ~= nil then
			fail("layout.lines requires an info_panel widget")
		end
	end)
	if not ok then
		return nil, tostring(err)
	end
	return true
end

function layout.load(module_name, allowed_actions)
	assert(type(module_name) == "string", "layout module name must be a string")
	local source = vangers.api.require(module_name)
	if type(source) ~= "string" then
		return nil, "layout module did not return TOML text: " .. module_name
	end
	local screen = layout.parse(source)
	local ok, err = layout.validate(screen, allowed_actions)
	if not ok then
		return nil, err
	end
	return screen
end

local function focusable(widget)
	if widget.visible == false then
		return false
	end
	if widget.focusable ~= nil then
		return widget.focusable
	end
	return widget.kind == "button" or widget.kind == "list" or widget.kind == "input"
end

function layout.focus_order(screen)
	assert(type(screen) == "table", "screen must be a table")
	local focus = {}
	for _, widget in ipairs(screen.widgets or {}) do
		if focusable(widget) then
			focus[#focus + 1] = widget
		end
	end
	table.sort(focus, function(left, right)
		if left.y ~= right.y then
			return left.y < right.y
		end
		if left.x ~= right.x then
			return left.x < right.x
		end
		return left.id < right.id
	end)
	return focus
end

function layout.next_focus(screen, current_id, delta)
	assert(type(screen) == "table", "screen must be a table")
	assert(type(current_id) == "string", "current widget id must be a string")
	assert(math.type(delta) == "integer", "focus delta must be an integer")
	local focus = layout.focus_order(screen)
	if #focus == 0 then
		return nil
	end
	local current = nil
	for index, widget in ipairs(focus) do
		if widget.id == current_id then
			current = index
			break
		end
	end
	if current == nil then
		return focus[1].id
	end
	local next_index = (current - 1 + delta) % #focus + 1
	return focus[next_index].id
end

function layout.find(screen, id)
	assert(type(screen) == "table", "screen must be a table")
	assert(type(id) == "string", "widget id must be a string")
	for _, widget in ipairs(screen.widgets or {}) do
		if widget.id == id then
			return widget
		end
	end
	return nil
end

-- Topmost widget under a point; later widgets are drawn above earlier ones.
function layout.hit_test(screen, x, y)
	assert(type(screen) == "table", "screen must be a table")
	check_integer(x, "hit-test x")
	check_integer(y, "hit-test y")
	local hit = nil
	for _, widget in ipairs(screen.widgets or {}) do
		if widget.visible ~= false and x >= widget.x and y >= widget.y and
			x < widget.x + widget.w and y < widget.y + widget.h then
			hit = widget
		end
	end
	return hit
end

-- Deterministic text reference used by layout snapshots and docs.
function layout.describe(screen)
	assert(type(screen) == "table", "screen must be a table")
	local parts = {
		screen.name .. " " .. tostring(screen.width) .. "x" .. tostring(screen.height),
	}
	for _, widget in ipairs(screen.widgets or {}) do
		parts[#parts + 1] = string.format(
			"%s:%s@%d,%d,%d,%d",
			widget.id,
			widget.kind,
			widget.x,
			widget.y,
			widget.w,
			widget.h
		)
	end
	return table.concat(parts, ";")
end
