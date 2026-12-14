-- World AI messages. The legacy game.lst NumMessage block is mirrored in
-- data/world_messages.lua; this module selects the active language and returns
-- the message lines while ActInt keeps the prompt rendering. Data-only pack
-- messages are appended lazily after the registry is sealed.
vangers.ui = vangers.ui or {}

local data = vangers.api.require("data/world_messages")

local world_messages = {}
local cached_messages
local cached_mod_count = -1

local function all()
	local mods = {}
	if vangers.content.data and vangers.content.data.mod_messages then
		mods = vangers.content.data.mod_messages()
	end
	if cached_messages and cached_mod_count == #mods then
		return cached_messages
	end
	local messages = {}
	for _, message in ipairs(data) do
		messages[#messages + 1] = message
	end
	for _, message in ipairs(mods) do
		messages[#messages + 1] = message
	end
	cached_messages = messages
	cached_mod_count = #mods
	return messages
end

local function language_code(language)
	return language == "ru" and "ru" or "en"
end

function world_messages.count()
	return #all()
end

-- Returns a flat stream for all messages. This is used by Lua-side tests and
-- tools; the live decision path stays below the engine's 32-result limit and
-- asks for one message at a time.
function world_messages.list(language)
	local messages = all()
	local code = language_code(language)
	local flat = { #messages }
	for _, message in ipairs(messages) do
		flat[#flat + 1] = message.type
		flat[#flat + 1] = #message.lines
		for _, line in ipairs(message.lines) do
			flat[#flat + 1] = line.time
			flat[#flat + 1] = line.color
			flat[#flat + 1] = line[code] or line.en
		end
	end
	return table.unpack(flat, 1, #flat)
end

-- One message as type, line_count, then time/color/text per line. The message
-- index is one-based and follows the legacy AI_MESSAGE_* order.
function world_messages.message(index, language)
	local messages = all()
	if math.type(index) ~= "integer" or index < 1 or index > #messages then
		error("message index out of range", 3)
	end
	local message = messages[index]
	local code = language_code(language)
	local flat = { message.type, #message.lines }
	for _, line in ipairs(message.lines) do
		flat[#flat + 1] = line.time
		flat[#flat + 1] = line.color
		flat[#flat + 1] = line[code] or line.en
	end
	return table.unpack(flat, 1, #flat)
end

function world_messages.decision(index, language)
	return world_messages.message(index, language)
end

vangers.ui.world_messages = world_messages
return world_messages
