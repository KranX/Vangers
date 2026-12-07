-- Session decision state machine. The C++ RTO loop still owns loading,
-- rendering and timing; this module decides the next logical screen.
vangers.session = vangers.session or {}
local session = vangers.session

session.states = {
	boot = "boot",
	main_menu = "main_menu",
	new_game = "new_game",
	load_menu = "load_menu",
	game = "game",
	escave = "escave",
	death = "death",
	results = "results",
	quit = "quit",
}

session.actions = {
	boot_done = "boot_done",
	new_game = "new_game",
	continue_game = "continue_game",
	open_load = "open_load",
	load = "load",
	cancel = "cancel",
	start = "start",
	enter_escave = "enter_escave",
	leave_escave = "leave_escave",
	die = "die",
	finish = "finish",
	return_to_menu = "return_to_menu",
	quit = "quit",
}

local function valid_state(state)
	return type(state) == "string" and session.states[state] ~= nil
end

local function need_save(flags)
	return type(flags) == "table" and flags.has_save == true
end

-- Returns { next = state, action = action, valid = true } or nil, error.
function session.plan(state, action, flags)
	if not valid_state(state) then
		return nil, "unknown session state: " .. tostring(state)
	end
	if type(action) ~= "string" or session.actions[action] == nil then
		return nil, "unknown session action: " .. tostring(action)
	end
	flags = flags or {}
	if type(flags) ~= "table" then
		return nil, "session flags must be a table"
	end

	local function allow(next_state)
		return { next = next_state, action = action, valid = true }
	end

	if action == "boot_done" and state == "boot" then
		return allow("main_menu")
	elseif action == "new_game" and state == "main_menu" then
		return allow("new_game")
	elseif action == "continue_game" and state == "main_menu" then
		if not need_save(flags) then
			return nil, "no save to continue"
		end
		return allow("game")
	elseif action == "open_load" and state == "main_menu" then
		return allow("load_menu")
	elseif action == "load" and state == "load_menu" then
		if not need_save(flags) then
			return nil, "no save to load"
		end
		return allow("game")
	elseif action == "cancel" and state == "load_menu" then
		return allow("main_menu")
	elseif action == "start" and state == "new_game" then
		return allow("game")
	elseif action == "enter_escave" and state == "game" then
		return allow("escave")
	elseif action == "leave_escave" and state == "escave" then
		return allow("game")
	elseif action == "die" and (state == "game" or state == "escave") then
		return allow("death")
	elseif action == "finish" and state == "game" then
		return allow("results")
	elseif action == "return_to_menu"
		and (state == "game" or state == "escave" or state == "death" or state == "results") then
		return allow("main_menu")
	elseif action == "quit" and state == "main_menu" then
		return allow("quit")
	end
	return nil, "action " .. action .. " is not valid in " .. state
end

function session.new(state)
	if not valid_state(state) then
		error("unknown session state: " .. tostring(state), 2)
	end
	return { name = state, last_action = nil, revision = 0 }
end

function session.apply(current, action, flags)
	if type(current) ~= "table" or not valid_state(current.name) then
		return nil, "session state is invalid"
	end
	local plan, error_message = session.plan(current.name, action, flags)
	if plan == nil then
		return nil, error_message
	end
	return {
		name = plan.next,
		last_action = action,
		revision = current.revision + 1,
	}
end

-- Runs a sequence of action strings or { action, has_save, load_ok } tables.
function session.run(initial, events)
	local current = session.new(initial)
	local history = {}
	for index, event in ipairs(events) do
		local action = event
		local flags = {}
		if type(event) == "table" then
			action = event.action
			flags = event
		end
		local next_state, error_message = session.apply(current, action, flags)
		if next_state == nil then
			return nil, "event " .. index .. ": " .. error_message
		end
		history[#history + 1] = action
		current = next_state
	end
	return current, history
end
