-- Diagen phrase/answer selection rules.
vangers.dialogs = vangers.dialogs or {}
local diagen = vangers.dialogs.diagen or {}
vangers.dialogs.diagen = diagen

-- DG_CELLSTATUS numeric values, kept equal to the legacy diagen header.
diagen.cell_status = {
	empty = 0,
	dormant = 1,
	used = 2,
	waiting = 3,
	opened = 4,
	exploded = 5,
	half_life = 6,
}

-- dgQuery::getIndex: selects the answer index for the current reply level.
-- Solid queries pick the first answer with exactly the current level;
-- progressive queries advance at most one answer per call.
function diagen.answer_index(solid, levels, lindex, level)
	assert(type(solid) == "boolean", "solid must be a boolean")
	assert(type(levels) == "table", "levels must be a table")
	assert(math.type(lindex) == "integer", "lindex must be an integer")
	assert(math.type(level) == "integer", "level must be an integer")

	if solid then
		for i = 1, #levels do
			if levels[i] == level then
				return i - 1
			end
		end
	elseif lindex + 1 < #levels and levels[lindex + 2] <= level then
		return lindex + 1
	end
	return lindex
end

-- dgAtom::getVcode: the first matching variant wins. Returns 0 when the
-- subject is absent; the comment is only returned together with a match.
function diagen.variant_code(subject, variants, comments, codes)
	assert(type(subject) == "string", "subject must be a string")
	assert(type(variants) == "table", "variants must be a table")
	assert(type(comments) == "table", "comments must be a table")
	assert(type(codes) == "table", "codes must be a table")

	for i = 1, #variants do
		if variants[i] == subject then
			return codes[i], comments[i]
		end
	end
	return 0
end

-- dgRoom::locateActiveMolecule scan: waiting accessible cells become opened;
-- the first opened non-empty cell is activated. Returns a 0-based index or -1.
function diagen.locate_cell(cells, clear_status)
	assert(type(cells) == "table", "cells must be a table")
	assert(type(clear_status) == "boolean", "clear_status must be a boolean")

	for i = 1, #cells do
		local cell = cells[i]
		assert(type(cell) == "table", "cell must be a table")
		assert(math.type(cell.status) == "integer", "cell.status must be an integer")
		assert(type(cell.accessible) == "boolean", "cell.accessible must be a boolean")
		assert(type(cell.empty) == "boolean", "cell.empty must be a boolean")

		local status = cell.status
		if status == diagen.cell_status.waiting then
			if cell.accessible then
				status = diagen.cell_status.opened
				cell.status = status
			end
		end
		if status == diagen.cell_status.opened then
			if not cell.empty and not clear_status then
				return i - 1
			end
		end
	end
	return -1
end

-- dgRoom::isEmptySession: whether any waiting accessible or opened non-empty
-- cell is present. Waiting cells only count when accessible.
function diagen.has_active_cell(cells, clear_status)
	assert(type(cells) == "table", "cells must be a table")
	assert(type(clear_status) == "boolean", "clear_status must be a boolean")

	for i = 1, #cells do
		local cell = cells[i]
		assert(type(cell) == "table", "cell must be a table")
		assert(math.type(cell.status) == "integer", "cell.status must be an integer")
		assert(type(cell.accessible) == "boolean", "cell.accessible must be a boolean")
		assert(type(cell.empty) == "boolean", "cell.empty must be a boolean")

		local candidate = false
		if cell.status == diagen.cell_status.waiting then
			candidate = cell.accessible
		elseif cell.status == diagen.cell_status.opened then
			candidate = true
		end
		if candidate and not cell.empty and not clear_status then
			return true
		end
	end
	return false
end

-- dgRoom::nextState: a dormant cell becomes waiting; unless it waits for a
-- command, its four neighbours are activated recursively. Coordinates and
-- dimensions are 1-based; cells are stored row-major.
function diagen.activate_cell(cells, width, height, x, y)
	assert(type(cells) == "table", "cells must be a table")
	assert(math.type(width) == "integer" and width >= 0, "width must be a non-negative integer")
	assert(math.type(height) == "integer" and height >= 0, "height must be a non-negative integer")
	assert(math.type(x) == "integer", "x must be an integer")
	assert(math.type(y) == "integer", "y must be an integer")

	if x < 1 or x > width or y < 1 or y > height then
		return
	end
	local cell = cells[(y - 1) * width + x]
	assert(type(cell) == "table", "cell must be a table")
	assert(type(cell.waiting) == "boolean", "cell.waiting must be a boolean")
	if cell.status ~= diagen.cell_status.dormant then
		return
	end
	cell.status = diagen.cell_status.waiting
	if cell.waiting then
		return
	end
	diagen.activate_cell(cells, width, height, x - 1, y)
	diagen.activate_cell(cells, width, height, x + 1, y)
	diagen.activate_cell(cells, width, height, x, y - 1)
	diagen.activate_cell(cells, width, height, x, y + 1)
end

-- dgRoom::endSession grid sweep: opened/exploded cells become waiting again
-- when looping, otherwise they activate neighbours and become used; half-life
-- cells become waiting. Other statuses are unchanged.
function diagen.finish_room(cells, width, height)
	assert(type(cells) == "table", "cells must be a table")
	assert(math.type(width) == "integer" and width >= 0, "width must be a non-negative integer")
	assert(math.type(height) == "integer" and height >= 0, "height must be a non-negative integer")

	for y = 1, height do
		for x = 1, width do
			local cell = cells[(y - 1) * width + x]
			assert(type(cell) == "table", "cell must be a table")
			assert(type(cell.looping) == "boolean", "cell.looping must be a boolean")
			assert(type(cell.waiting) == "boolean", "cell.waiting must be a boolean")

			local status = cell.status
			if status == diagen.cell_status.opened or status == diagen.cell_status.exploded then
				if cell.looping then
					cell.status = diagen.cell_status.waiting
				else
					diagen.activate_cell(cells, width, height, x - 1, y)
					diagen.activate_cell(cells, width, height, x + 1, y)
					diagen.activate_cell(cells, width, height, x, y - 1)
					diagen.activate_cell(cells, width, height, x, y + 1)
					cell.status = diagen.cell_status.used
				end
			elseif status == diagen.cell_status.half_life then
				cell.status = diagen.cell_status.waiting
			end
		end
	end
end

-- dgMolecule::getPhrase variable expansion. Every "$(Name)" reference is
-- replaced by values[Name]; unknown names are replaced by the name itself.
-- A known value must be shorter than the variable name, mirroring the legacy
-- in-place buffer check. Malformed references stop the expansion.
function diagen.expand_phrase(phrase, values)
	assert(type(phrase) == "string", "phrase must be a string")
	assert(type(values) == "table", "values must be a table")

	local result = {
		text = phrase,
		replaced = false,
		malformed = false,
		too_long = false,
	}
	while true do
		local marker = string.find(result.text, "$", 1, true)
		if marker == nil then
			break
		end
		if string.sub(result.text, marker + 1, marker + 1) ~= "(" then
			result.malformed = true
			break
		end
		local close = string.find(result.text, ")", marker + 2, true)
		if close == nil then
			result.malformed = true
			break
		end
		local name = string.sub(result.text, marker + 2, close - 1)
		local value = values[name]
		local replacement
		if value == nil then
			replacement = name
		else
			assert(type(value) == "string", "dialog variable value must be a string")
			if #value >= #name then
				result.too_long = true
				break
			end
			replacement = value
		end
		result.text = string.sub(result.text, 1, marker - 1) ..
			replacement .. string.sub(result.text, close + 1)
		result.replaced = true
	end
	return result
end

diagen.special_request = {
	prefix = "prefix",
	postfix = "postfix",
	empty = "empty",
	end_phrase = "end",
	block = "block",
	out = "out",
	dead = "dead",
}

diagen.special_phrase = {
	none = "none",
	prefix = "prefix",
	postfix = "postfix",
	empty = "empty",
	end_phrase = "end",
	end_empty = "end_empty",
	block = "block",
	out = "out",
	dead = "dead",
	last_letter = "last_letter",
}

-- DiagenDispatcher special phrase selection. Only `dead` consults the room
-- prefix and spummy-death flag; callers fetch the selected data key themselves.
function diagen.select_special_phrase(
	request,
	has_room,
	has_variant,
	clear_status,
	room_prefix_p,
	spummy_death
)
	assert(type(request) == "string", "request must be a string")
	assert(type(has_room) == "boolean", "has_room must be a boolean")
	assert(type(has_variant) == "boolean", "has_variant must be a boolean")
	assert(type(clear_status) == "boolean", "clear_status must be a boolean")
	assert(type(room_prefix_p) == "boolean", "room_prefix_p must be a boolean")
	assert(type(spummy_death) == "boolean", "spummy_death must be a boolean")

	local phrase = diagen.special_phrase
	if not has_room then
		return phrase.none
	end
	if request == diagen.special_request.prefix then
		return has_variant and phrase.none or phrase.prefix
	elseif request == diagen.special_request.postfix then
		return has_variant and phrase.none or phrase.postfix
	elseif request == diagen.special_request.empty then
		return phrase.empty
	elseif request == diagen.special_request.end_phrase then
		return clear_status and phrase.end_empty or phrase.end_phrase
	elseif request == diagen.special_request.block then
		return phrase.block
	elseif request == diagen.special_request.out then
		return phrase.out
	elseif request == diagen.special_request.dead then
		if room_prefix_p and spummy_death then
			return phrase.last_letter
		end
		return phrase.dead
	end
	return phrase.none
end

-- dgRoom::updateLevel bios mapping: 0..3 are the four status levels.
function diagen.level_for_bios(bios)
	assert(math.type(bios) == "integer", "bios must be an integer")
	if bios >= 0 and bios <= 3 then
		return bios
	end
	return -1
end

-- dgRoom::startSession: solid queries for bios 1, and V-rooms are empty unless
-- the Boorawchick flag is set.
function diagen.session_start(bios, room_starts_v, has_boorawchick)
	assert(math.type(bios) == "integer", "bios must be an integer")
	assert(type(room_starts_v) == "boolean", "room_starts_v must be a boolean")
	assert(type(has_boorawchick) == "boolean", "has_boorawchick must be a boolean")
	return {
		level = diagen.level_for_bios(bios),
		solid_query = bios == 1,
		escave_empty = room_starts_v and not has_boorawchick,
	}
end

-- Dialog CYCLE_EXIST: a known world needs escaves and an available stage.
function diagen.cycle_exists(has_escaves, stage_unavailable)
	assert(type(has_escaves) == "boolean", "has_escaves must be a boolean")
	assert(type(stage_unavailable) == "boolean", "stage_unavailable must be a boolean")
	return has_escaves and not stage_unavailable
end

-- Dialog command effects: promotion increments a status.
function diagen.promote_status(status)
	assert(math.type(status) == "integer", "status must be an integer")
	return status + 1
end

-- Degradation lowers a positive status, applies a -15 luck penalty and clears
-- the ker/pip game results.
function diagen.degrade_status(status)
	assert(math.type(status) == "integer", "status must be an integer")
	local plan = { status = status, luck_delta = 0, reset_game_results = true }
	if status ~= 0 then
		plan.status = status - 1
		plan.luck_delta = -15
	end
	return plan
end

-- MAKE_WEEZYK sets zStatus to 2, REGISTER_WEEZYK to 1.
function diagen.weezyk_status(make)
	assert(type(make) == "boolean", "make must be a boolean")
	if make then
		return 2
	end
	return 1
end

-- ELR_WAITING_DECREASE: RACE_WAIT = 5 * RACE_WAIT / 6.
function diagen.scale_race_wait(wait)
	assert(math.type(wait) == "integer", "wait must be an integer")
	local value = 5 * wait / 6
	if value >= 0 then
		return math.floor(value)
	end
	return math.ceil(value)
end

-- Credit gifts/penalties clamp at zero; ZERO_CASH caps the balance.
function diagen.apply_credit_delta(credits, delta)
	assert(math.type(credits) == "integer", "credits must be an integer")
	assert(math.type(delta) == "integer", "delta must be an integer")
	local result = credits + delta
	if result < 0 then
		return 0
	end
	return result
end

function diagen.cap_credits(credits, cap)
	assert(math.type(credits) == "integer", "credits must be an integer")
	assert(math.type(cap) == "integer", "cap must be an integer")
	if credits > cap then
		return cap
	end
	return credits
end

function diagen.increase_fury_level(level)
	assert(math.type(level) == "integer", "level must be an integer")
	return level + 1
end

function diagen.decrease_fury_level(level)
	assert(math.type(level) == "integer", "level must be an integer")
	if level > 0 then
		return level - 1
	end
	return level
end

-- Dialog CMD effect evaluation. The caller supplies the mutable dialog state
-- (statuses, luck, credits, fury, wait, game ratings) and receives a copy plus
-- host action names; engine event delivery stays in the caller.
local command_effects = {
	continue = function(state, actions)
		state.continue_count = (state.continue_count or 0) + 1
	end,
	clear = function(state)
		state.clear = true
	end,
	ePromotion = function(state)
		state.eStatus = state.eStatus + 1
	end,
	bPromotion = function(state)
		state.bStatus = state.bStatus + 1
	end,
	sPromotion = function(state)
		state.sStatus = state.sStatus + 1
	end,
	bDegradation = function(state, actions)
		local plan = vangers.dialogs.diagen.degrade_status(state.bStatus)
		state.bStatus = plan.status
		if plan.luck_delta ~= 0 then
			state.luck = state.luck + plan.luck_delta
			actions[#actions + 1] = "luck:" .. plan.luck_delta
		end
		if plan.reset_game_results then
			state.game_ker_result = 0
			state.game_pip_result = 0
		end
	end,
	fury_level_increase = function(state)
		state.fury = vangers.dialogs.diagen.increase_fury_level(state.fury)
	end,
	fury_level_decrease = function(state)
		state.fury = vangers.dialogs.diagen.decrease_fury_level(state.fury)
	end,
	elr_waiting_decrease = function(state)
		state.race_wait = vangers.dialogs.diagen.scale_race_wait(state.race_wait)
	end,
	elp_prize_gift = function(state)
		state.credits = vangers.dialogs.diagen.apply_credit_delta(state.credits, 3000)
	end,
	bbr_prize_gift = function(state)
		state.credits = vangers.dialogs.diagen.apply_credit_delta(state.credits, 5000)
	end,
	penalty1000 = function(state)
		state.credits = vangers.dialogs.diagen.apply_credit_delta(state.credits, -1000)
	end,
	penalty10000 = function(state)
		state.credits = vangers.dialogs.diagen.apply_credit_delta(state.credits, -10000)
	end,
	zeroCash = function(state)
		state.credits = vangers.dialogs.diagen.cap_credits(state.credits, 600)
	end,
	makeWeezyk = function(state)
		state.zStatus = vangers.dialogs.diagen.weezyk_status(true)
	end,
	registerWeezyk = function(state)
		state.zStatus = vangers.dialogs.diagen.weezyk_status(false)
	end,
	comingOzero = function(state)
		state.coming_counter_zero = true
	end,
	zeroKERrating = function(state)
		state.game_ker_result = 0
	end,
	zeroPIPrating = function(state)
		state.game_pip_result = 0
	end,
	Rubeecation = function(state)
		state.rubeecated = true
	end,
}

local command_actions = {
	abort = "kick_out_from_escave",
	quit = "abort_escave_session",
	block = "block_shop",
	unblock = "unblock_shop",
	expropriation = "expropriation",
	LampassoTHE_END = "lampasso_the_end",
	key2glorx_gift = "world_link:0:1",
	key2necross_gift = "world_link:1:2",
	key2xplo_gift = "world_link:1:3",
	key2weexow_gift = "world_link:0:6",
	key2boozeena_gift = "world_link:2:5",
	key2khox_gift = "world_link:1:4",
	key2arkaznoy_gift = "world_link:2:9",
	key2threall_gift = "world_link:3:8",
	transition2V = "transition:VigBoo",
	transition2L = "transition:Lampasso",
	transition2O = "transition:Ogorod",
	transition2B = "transition:B-Zone",
	change2raffa = "change_to_raffa",
	acceptRubbox = "accept_rubbox",
	addRubbox = "add_rubbox",
	addProtractorKill = "add_protractor_kill",
	addMessiahKill = "add_messiah_kill",
	openH00 = "open_crypt:0:0",
	openH01 = "open_crypt:0:1",
	openH10 = "open_crypt:1:0",
	openH11 = "open_crypt:1:1",
	zeroBoorawchick = "zero_boorawchick",
	zeroArkaznoy = "zero_arkaznoy",
}

-- Sorted list used by tests and docs.
diagen.command_names = {}
for name in pairs(command_effects) do
	diagen.command_names[#diagen.command_names + 1] = name
end
for name in pairs(command_actions) do
	diagen.command_names[#diagen.command_names + 1] = name
end
table.sort(diagen.command_names)

-- Applies one dialog CMD by name. Returns nil plus an error for an unknown
-- command; otherwise returns {state = copy, actions = {...}}.
function diagen.apply_command(name, state)
	assert(type(name) == "string", "command name must be a string")
	assert(type(state) == "table", "command state must be a table")
	local next_state = {
		eStatus = state.eStatus or 0,
		bStatus = state.bStatus or 0,
		sStatus = state.sStatus or 0,
		zStatus = state.zStatus or 0,
		luck = state.luck or 0,
		credits = state.credits or 0,
		fury = state.fury or 0,
		race_wait = state.race_wait or 0,
		game_ker_result = state.game_ker_result or 0,
		game_pip_result = state.game_pip_result or 0,
		continue_count = state.continue_count or 0,
		clear = state.clear or false,
		coming_counter_zero = state.coming_counter_zero or false,
		rubeecated = state.rubeecated or false,
	}
	local actions = {}
	local effect = command_effects[name]
	if effect then
		effect(next_state, actions)
	elseif command_actions[name] then
		actions[#actions + 1] = command_actions[name]
	else
		return nil, "unknown dialog command: " .. name
	end
	return { state = next_state, actions = actions }
end

-- One dispatcher turn over a room's molecule list. Molecules are 1-based Lua
-- tables { phrase, mood, has_variants }. When the current molecule has no
-- phrase, or the list is exhausted, the room end phrase ends the session.
function diagen.plan_turn(state)
	assert(type(state) == "table", "turn state must be a table")
	assert(type(state.event_out) == "boolean", "event_out must be a boolean")
	local next_index = state.next_index or 1
	assert(math.type(next_index) == "integer", "next_index must be an integer")
	local plan = {
		has_phrase = false,
		phrase = nil,
		mood = 0,
		has_variants = false,
		end_session = false,
		next_index = next_index,
	}
	if state.event_out then
		plan.end_session = true
		return plan
	end

	local molecules = state.molecules
	if molecules ~= nil then
		assert(type(molecules) == "table", "molecules must be a table")
	end
	local molecule = molecules and molecules[next_index] or nil
	if molecule ~= nil then
		assert(type(molecule) == "table", "molecule must be a table")
		assert(math.type(molecule.mood) == "integer", "molecule mood must be an integer")
		plan.mood = molecule.mood
		plan.next_index = next_index + 1
		if molecule.phrase ~= nil then
			assert(type(molecule.phrase) == "string", "molecule phrase must be a string")
			plan.has_phrase = true
			plan.phrase = molecule.phrase
			plan.has_variants = molecule.has_variants == true
			return plan
		end
	end

	if state.end_phrase ~= nil then
		assert(type(state.end_phrase) == "string", "end phrase must be a string")
		plan.has_phrase = true
		plan.phrase = state.end_phrase
	end
	plan.end_session = true
	return plan
end

-- dgCell::isACCESS/expressACCESS boolean composition. `tokens` is a 1-based
-- array of {kind = "value", value = boolean} or {kind = "open"/"close"/
-- "and"/"or"}. Returns -1 for an empty program, 0/1 otherwise, or nil plus an
-- error message for a malformed expression.
function diagen.evaluate_access(tokens)
	assert(type(tokens) == "table", "tokens must be a table")
	local index = 1
	local function combine(accumulated, value, logic_and)
		if accumulated == -1 then
			return value
		end
		if logic_and then
			return (accumulated == 1 and value == 1) and 1 or 0
		end
		return (accumulated == 1 or value == 1) and 1 or 0
	end
	local function evaluate_sub()
		local first = tokens[index]
		if first == nil then
			return nil, "Expected ')' missing"
		end
		-- Legacy analyzes the first token of a group even when it is a
		-- parenthesis or operator; unknown queries evaluate as false.
		local result = first.kind == "value" and first.value and 1 or 0
		index = index + 1
		local logic_and = true
		while index <= #tokens do
			local token = tokens[index]
			if token.kind == "close" then
				index = index + 1
				return result
			elseif token.kind == "open" then
				return nil, "Unexpected '('"
			elseif token.kind == "and" then
				logic_and = true
				index = index + 1
			elseif token.kind == "or" then
				logic_and = false
				index = index + 1
			else
				result = combine(result, token.value and 1 or 0, logic_and)
				index = index + 1
			end
		end
		return nil, "Expected ')' missing"
	end

	local result = -1
	local logic_and = true
	while index <= #tokens do
		local token = tokens[index]
		if token.kind == "open" then
			index = index + 1
			local nested, message = evaluate_sub()
			if nested == nil then
				return nil, message
			end
			result = combine(result, nested, logic_and)
		elseif token.kind == "and" then
			logic_and = true
			index = index + 1
		elseif token.kind == "or" then
			logic_and = false
			index = index + 1
		else
			result = combine(result, token.value and 1 or 0, logic_and)
			index = index + 1
		end
	end
	return result
end
