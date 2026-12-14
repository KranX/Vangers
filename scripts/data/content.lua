-- Validated Lua content definitions for items, mechs, worlds, towns, quests
-- and screens. This is the migration-side replacement for editing legacy
-- `.prm`/`.inc` files: packs are plain Lua tables, validation is deterministic,
-- and the registry is read-only from gameplay scripts. Rendering, physics and
-- the actual legacy data structures remain in C++.
local content = vangers.content
if content == nil then
	content = {}
	vangers.content = content
end

content.kind = {
	item = "items",
	mech = "mechs",
	world = "worlds",
	town = "towns",
	quest = "quests",
	screen = "screens",
	object = "objects",
	effect = "effects",
	bullet = "bullets",
	sensor = "sensors",
	engine = "engines",
	passage = "passages",
	bunch = "bunches",
	device = "devices",
	tabutask = "tabutasks",
	music = "music",
	sound = "sounds",
	message = "messages",
}

local arrays = {
	items = "items",
	mechs = "mechs",
	worlds = "worlds",
	towns = "towns",
	quests = "quests",
	screens = "screens",
	objects = "objects",
	effects = "effects",
	bullets = "bullets",
	sensors = "sensors",
	engines = "engines",
	passages = "passages",
	bunches = "bunches",
	devices = "devices",
	tabutasks = "tabutasks",
	music = "music",
	sounds = "sounds",
	messages = "messages",
}

-- These sections are startup-only runtime types. They are validated here and
-- delegated to the sealed C++ registry through vangers.content.types.register.
local type_sections = {
	objects = "object",
	effects = "effect",
	bullets = "bullet",
	sensors = "sensor",
	engines = "engine",
	passages = "passage",
	bunches = "bunch",
	devices = "device",
	tabutasks = "tabutask",
	music = "music",
	sounds = "sound",
	messages = "message",
}

local function fail(message)
	error(message, 3)
end

local function check_name(value, kind, index)
	if type(value) ~= "string" or value == "" then
		fail(kind .. "[" .. index .. "].name must be a non-empty string")
	end
	if #value > 64 then
		fail(kind .. "[" .. index .. "].name is too long")
	end
	if not value:match("^[%w_%-%.]+$") then
		fail(kind .. "[" .. index .. "].name contains unsupported characters")
	end
end

local function check_type_name(value, label)
	if type(value) ~= "string" or value == "" then
		fail(label .. " must be a non-empty string")
	end
	if #value > 96 then
		fail(label .. " is too long")
	end
	if not value:match("^[%w_%.:/-]+$") then
		fail(label .. " contains unsupported characters")
	end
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

local function check_array(value, label, length)
	if type(value) ~= "table" then
		fail(label .. " must be an array")
	end
	if length ~= nil and #value ~= length then
		fail(label .. " must contain " .. length .. " entries")
	end
end

local function validate_item(entry, index)
	check_name(entry.name, "items", index)
	check_integer(entry.type, "items[" .. index .. "].type", 0, 65535)
	check_integer(entry.size, "items[" .. index .. "].size", 0, 3)
	check_integer(entry.count, "items[" .. index .. "].count", 0, 4096)
	if entry.steeler_full ~= nil then
		check_integer(entry.steeler_full, "items[" .. index .. "].steeler_full", -1, 65535)
	end
	if entry.steeler_empty ~= nil then
		check_integer(
			entry.steeler_empty,
			"items[" .. index .. "].steeler_empty",
			-1,
			65535
		)
	end
	if entry.param1 ~= nil then
		check_integer(entry.param1, "items[" .. index .. "].param1")
	end
	if entry.param2 ~= nil then
		check_integer(entry.param2, "items[" .. index .. "].param2")
	end
end

local function validate_mech(entry, index)
	check_name(entry.name, "mechs", index)
	check_integer(entry.type, "mechs[" .. index .. "].type", 0, 4096)
	check_integer(entry.price, "mechs[" .. index .. "].price", 0)
	check_integer(entry.sell_price, "mechs[" .. index .. "].sell_price", 0)
	check_array(entry.box, "mechs[" .. index .. "].box", 4)
	for slot = 1, 4 do
		check_integer(entry.box[slot], "mechs[" .. index .. "].box[" .. slot .. "]", 0, 4096)
	end
	check_integer(entry.max_armor, "mechs[" .. index .. "].max_armor", 0)
	check_integer(entry.max_energy, "mechs[" .. index .. "].max_energy", 0)
	check_integer(entry.max_speed, "mechs[" .. index .. "].max_speed", 0)
	if entry.category ~= nil then
		check_integer(entry.category, "mechs[" .. index .. "].category", 0, 2)
	end
end

local function validate_world(entry, index)
	check_name(entry.name, "worlds", index)
	check_integer(entry.x_power, "worlds[" .. index .. "].x_power", 4, 20)
	check_integer(entry.y_power, "worlds[" .. index .. "].y_power", 4, 20)
end

local function validate_town(entry, index)
	check_name(entry.name, "towns", index)
	check_string(entry.world, "towns[" .. index .. "].world")
	if entry.kind ~= nil and entry.kind ~= "escave" and entry.kind ~= "spot" then
		fail("towns[" .. index .. "].kind must be 'escave' or 'spot'")
	end
	check_integer(entry.x, "towns[" .. index .. "].x")
	check_integer(entry.y, "towns[" .. index .. "].y")
end

local function validate_quest(entry, index)
	check_name(entry.name, "quests", index)
	check_string(entry.title, "quests[" .. index .. "].title")
	check_integer(entry.reward_credits or 0, "quests[" .. index .. "].reward_credits", 0)
	check_array(entry.stages, "quests[" .. index .. "].stages")
	if #entry.stages == 0 then
		fail("quests[" .. index .. "].stages must not be empty")
	end
	for stage, text in ipairs(entry.stages) do
		check_string(text, "quests[" .. index .. "].stages[" .. stage .. "]")
	end
	if entry.giver ~= nil then
		check_string(entry.giver, "quests[" .. index .. "].giver")
	end
end

local function validate_screen(entry, index)
	check_name(entry.name, "screens", index)
	check_string(entry.layout, "screens[" .. index .. "].layout")
	if entry.widgets ~= nil then
		check_array(entry.widgets, "screens[" .. index .. "].widgets")
	end
	if entry.title_key ~= nil then
		check_string(entry.title_key, "screens[" .. index .. "].title_key")
	end
end

local function validate_type(entry, index, section)
	check_type_name(entry.name, section .. "[" .. index .. "].name")
	if entry.version ~= nil then
		check_integer(entry.version, section .. "[" .. index .. "].version", 1)
	end
	if entry.legacy_id ~= nil then
		fail(section .. "[" .. index .. "].legacy_id is reserved for base types")
	end
end

local validators = {
	items = validate_item,
	mechs = validate_mech,
	worlds = validate_world,
	towns = validate_town,
	quests = validate_quest,
	screens = validate_screen,
}

for section in pairs(type_sections) do
	local section_name = section
	validators[section] = function(entry, index)
		validate_type(entry, index, section_name)
	end
end

local function collect_names(entries, kind)
	local names = {}
	for index, entry in ipairs(entries) do
		if type(entry) ~= "table" then
			fail(kind .. "[" .. index .. "] must be a table")
		end
		if names[entry.name] ~= nil then
			fail("duplicate " .. kind .. " name: " .. tostring(entry.name))
		end
		names[entry.name] = index
	end
	return names
end

-- Parses a TOML pack (`[[items]]`, `[[mechs]]`, `[[worlds]]`, `[[towns]]`,
-- `[[quests]]`, `[[screens]]`) into the same table accepted by validate/register.
function content.from_toml(source)
	assert(type(source) == "string", "content TOML must be a string")
	if type(content.toml) ~= "table" or type(content.toml.parse) ~= "function" then
		fail("vangers.content.toml is not loaded; require data/toml first")
	end
	return content.toml.parse(source)
end

function content.validate(pack)
	if type(pack) ~= "table" then
		return nil, "content pack must be a table"
	end
	local ok, err = pcall(function()
		for key in pairs(pack) do
			if arrays[key] == nil then
				fail("unknown content section: " .. tostring(key))
			end
		end
		local names = {}
		for kind, array_name in pairs(arrays) do
			local entries = pack[array_name]
			if entries ~= nil then
				check_array(entries, array_name)
				names[kind] = collect_names(entries, array_name)
				for index, entry in ipairs(entries) do
					validators[array_name](entry, index)
				end
			end
		end
		-- Numeric ids are legacy keys too, so duplicates are rejected even when
		-- the names differ.
		for _, section in ipairs({ "items", "mechs" }) do
			local ids = {}
			for index, entry in ipairs(pack[section] or {}) do
				if ids[entry.type] ~= nil then
					fail(
						section .. "[" .. index .. "].type duplicates "
							.. tostring(entry.type)
					)
				end
				ids[entry.type] = true
			end
		end
		-- Cross references are checked only when both sides are present.
		if pack.towns ~= nil and pack.worlds ~= nil then
			for index, town in ipairs(pack.towns) do
				if names.worlds[town.world] == nil then
					fail(
						"towns[" .. index .. "].world references unknown world '"
							.. town.world .. "'"
					)
				end
			end
		end
		if pack.quests ~= nil and pack.towns ~= nil then
			for index, quest in ipairs(pack.quests) do
				if quest.giver ~= nil and names.towns[quest.giver] == nil then
					fail(
						"quests[" .. index .. "].giver references unknown town '"
							.. quest.giver .. "'"
					)
				end
			end
		end
	end)
	if not ok then
		return nil, tostring(err)
	end
	return true
end

local registry = {
	items = {},
	mechs = {},
	worlds = {},
	towns = {},
	quests = {},
	screens = {},
	objects = {},
	effects = {},
	bullets = {},
	sensors = {},
	engines = {},
	passages = {},
	bunches = {},
	devices = {},
	tabutasks = {},
	music = {},
	sounds = {},
	messages = {},
}

local function copy(value)
	if type(value) ~= "table" then
		return value
	end
	local result = {}
	for key, entry in pairs(value) do
		result[key] = copy(entry)
	end
	return result
end

local function freeze(value)
	return copy(value)
end

function content.register(pack)
	local valid, err = content.validate(pack)
	if not valid then
		return nil, err
	end
	for kind, array_name in pairs(arrays) do
		local entries = pack[array_name]
		if entries ~= nil then
			for _, entry in ipairs(entries) do
				if registry[kind][entry.name] ~= nil then
					return nil, "duplicate " .. kind .. " name in registry: " .. entry.name
				end
				if kind == "items" and content.data ~= nil and
					content.data.define_item ~= nil and
					content.data.item ~= nil then
					if content.data.item(entry.name) ~= nil or
						content.data.item(tostring(entry.type)) ~= nil then
						return nil, "item already exists in game data: " .. entry.name
					end
				end
			end
			for _, entry in ipairs(entries) do
				local type_category = type_sections[array_name]
				if type_category ~= nil then
					if content.types == nil or content.types.register == nil then
						return nil, "vangers.content.types is unavailable; run with --ext-types=on"
					end
					local ok, type_err = pcall(content.types.register, {
						category = type_category,
						name = entry.name,
						version = entry.version,
					})
					if not ok then
						return nil, "type registration failed for " .. entry.name .. ": "
							.. tostring(type_err)
					end
				end
				registry[kind][entry.name] = freeze(copy(entry))
				if kind == "items" and content.data ~= nil and
					content.data.define_item ~= nil then
					local ok, define_err = pcall(content.data.define_item, entry)
					if not ok then
						return nil, "define_item failed for " .. entry.name .. ": "
							.. tostring(define_err)
					end
				end
			end
		end
	end
	return true
end

function content.find(kind, name)
	assert(content.kind[kind] ~= nil, "unknown content kind: " .. tostring(kind))
	assert(type(name) == "string", "content name must be a string")
	local entry = registry[content.kind[kind]][name]
	return entry ~= nil and copy(entry) or nil
end

function content.list(kind)
	assert(content.kind[kind] ~= nil, "unknown content kind: " .. tostring(kind))
	local result = {}
	for _, entry in pairs(registry[content.kind[kind]]) do
		result[#result + 1] = copy(entry)
	end
	table.sort(result, function(left, right)
		return left.name < right.name
	end)
	return result
end

function content.count(kind)
	assert(content.kind[kind] ~= nil, "unknown content kind: " .. tostring(kind))
	local count = 0
	for _ in pairs(registry[content.kind[kind]]) do
		count = count + 1
	end
	return count
end

function content.clear()
	for kind in pairs(registry) do
		registry[kind] = {}
	end
end

return content
