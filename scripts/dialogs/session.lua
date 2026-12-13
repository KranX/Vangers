-- Dialog event/session flow. Text data and the final renderer remain in C++;
-- this module validates the phrase/answer/command sequence.
vangers.dialogs = vangers.dialogs or {}
local session = vangers.dialogs.session or {}
vangers.dialogs.session = session

session.states = {
	idle = "idle",
	active = "active",
	waiting_answer = "waiting_answer",
	ended = "ended",
}

local function copy(state)
	local history = {}
	for i = 1, #state.history do
		history[i] = state.history[i]
	end
	return {
		room = state.room,
		state = state.state,
		phrase = state.phrase,
		last_answer = state.last_answer,
		history = history,
	}
end

local function record(state, event, data)
	state.history[#state.history + 1] = {
		event = event,
		data = data,
	}
end

function session.new(room)
	if type(room) ~= "string" or #room == 0 or #room > 64 then
		error("dialog room must be 1..64 bytes", 2)
	end
	return {
		room = room,
		state = "idle",
		phrase = nil,
		last_answer = nil,
		history = {},
	}
end

function session.start(state, phrase)
	if type(state) ~= "table" or session.states[state.state] == nil then
		return nil, "dialog state is invalid"
	end
	if state.state ~= "idle" then
		return nil, "dialog is already started"
	end
	if type(phrase) ~= "string" or #phrase == 0 then
		return nil, "dialog phrase must be a non-empty string"
	end
	local next_state = copy(state)
	next_state.state = "active"
	next_state.phrase = phrase
	record(next_state, "start", phrase)
	return next_state
end

function session.phrase(state, phrase, has_variants)
	if type(state) ~= "table" or state.state ~= "active" then
		return nil, "dialog is not active"
	end
	if type(phrase) ~= "string" or #phrase == 0 then
		return nil, "dialog phrase must be a non-empty string"
	end
	if type(has_variants) ~= "boolean" then
		return nil, "has_variants must be a boolean"
	end
	local next_state = copy(state)
	next_state.phrase = phrase
	next_state.state = has_variants and "waiting_answer" or "active"
	record(next_state, "phrase", phrase)
	return next_state
end

function session.answer(state, index)
	if type(state) ~= "table" or state.state ~= "waiting_answer" then
		return nil, "dialog is not waiting for an answer"
	end
	if math.type(index) ~= "integer" or index < 0 or index > 100 then
		return nil, "answer index must be an integer in 0..100"
	end
	local next_state = copy(state)
	next_state.last_answer = index
	next_state.state = "active"
	record(next_state, "answer", index)
	return next_state
end

function session.command(state, name, end_session)
	if type(state) ~= "table" or
		(state.state ~= "active" and state.state ~= "waiting_answer") then
		return nil, "dialog is not active"
	end
	if type(name) ~= "string" or #name == 0 then
		return nil, "dialog command must be a non-empty string"
	end
	if end_session ~= nil and type(end_session) ~= "boolean" then
		return nil, "end_session must be a boolean"
	end
	local next_state = copy(state)
	record(next_state, "command", name)
	if end_session == true then
		next_state.state = "ended"
	end
	return next_state
end

function session.finish(state)
	if type(state) ~= "table" or session.states[state.state] == nil then
		return nil, "dialog state is invalid"
	end
	local next_state = copy(state)
	next_state.state = "ended"
	record(next_state, "end", nil)
	return next_state
end

function session.current(state)
	if type(state) ~= "table" then
		return nil
	end
	return state.state
end
