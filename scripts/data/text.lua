-- UTF-8 text/localization bridge for dialogs and UI. Catalogs are plain Lua
-- tables keyed by stable names; the catalog, not the renderer, owns language
-- fallback and placeholder validation. Pixel text rendering remains C++.
local content = vangers.content
if content == nil then
	content = {}
	vangers.content = content
end
local text = content.text or {}
content.text = text

local function fail(message)
	error(message, 3)
end

local function check_strings(strings, label)
	if type(strings) ~= "table" then
		fail(label .. " must be a table")
	end
	for key, value in pairs(strings) do
		if type(key) ~= "string" or key == "" then
			fail(label .. " keys must be non-empty strings")
		end
		if type(value) ~= "string" then
			fail(label .. "[" .. key .. "] must be a string")
		end
	end
end

function text.validate(strings)
	check_strings(strings, "strings")
	return true
end

-- New catalog: `strings` is the primary language table, `fallback` is optional.
function text.new(language, strings, fallback)
	assert(type(language) == "string" and language ~= "", "language must be a string")
	check_strings(strings, "strings")
	if fallback ~= nil then
		check_strings(fallback, "fallback")
	end
	return {
		language = language,
		strings = strings,
		fallback = fallback,
	}
end

-- Parses `[strings]` plus optional `[fallback]` and a top-level `language`
-- key. This is the file-friendly localization format used by dialog/UI packs.
function text.from_toml(source, default_language)
	assert(type(source) == "string", "text TOML must be a string")
	if type(content.toml) ~= "table" or type(content.toml.parse) ~= "function" then
		fail("vangers.content.toml is not loaded; require data/toml first")
	end
	local parsed = content.toml.parse(source)
	local strings = parsed.strings or parsed
	local fallback = parsed.fallback
	return text.new(parsed.language or default_language or "en", strings, fallback)
end

function text.has(catalog, key)
	assert(type(catalog) == "table", "catalog must be a table")
	assert(type(key) == "string" and key ~= "", "text key must be a string")
	if catalog.strings[key] ~= nil then
		return true
	end
	return catalog.fallback ~= nil and catalog.fallback[key] ~= nil
end

local function replace_placeholders(value, variables, key)
	return (value:gsub("%$%(([%w_%-%.]+)%)", function(name)
		local replacement = variables[name]
		if replacement == nil then
			fail("missing placeholder '" .. name .. "' for text key '" .. key .. "'")
		end
		return tostring(replacement)
	end):gsub("{(%w+)}", function(name)
		local replacement = variables[name]
		if replacement == nil then
			fail("missing placeholder '" .. name .. "' for text key '" .. key .. "'")
		end
		return tostring(replacement)
	end))
end

-- Returns nil for a missing key. Raises on an invalid catalog or a missing
-- placeholder so a typo cannot silently render an unexpanded string.
function text.get(catalog, key, variables)
	assert(type(catalog) == "table", "catalog must be a table")
	assert(type(key) == "string" and key ~= "", "text key must be a string")
	local value = catalog.strings[key]
	if value == nil and catalog.fallback ~= nil then
		value = catalog.fallback[key]
	end
	if value == nil then
		return nil
	end
	if variables == nil then
		return value
	end
	if type(variables) ~= "table" then
		fail("text variables must be a table")
	end
	return replace_placeholders(value, variables, key)
end

function text.format(catalog, key, variables)
	local value = text.get(catalog, key, variables)
	if value == nil then
		return nil, "missing text key: " .. key
	end
	return value
end

function text.require(catalog, key, variables)
	local value, err = text.format(catalog, key, variables)
	if value == nil then
		error(err, 2)
	end
	return value
end

function text.merge(base, overlay)
	assert(type(base) == "table", "base catalog must be a table")
	assert(type(overlay) == "table", "overlay catalog must be a table")
	check_strings(base.strings, "base.strings")
	check_strings(overlay.strings, "overlay.strings")
	local strings = {}
	for key, value in pairs(base.strings) do
		strings[key] = value
	end
	for key, value in pairs(overlay.strings) do
		strings[key] = value
	end
	local fallback = overlay.fallback or base.fallback
	return text.new(overlay.language or base.language, strings, fallback)
end

-- Re-points an existing catalog at another language table. The catalog table
-- identity stays stable, so callers can keep a reference while the player
-- changes the language at runtime. English is used as the fallback for every
-- other language unless the catalog table is English itself.
function text.select(catalog, language, catalogs)
	assert(type(catalog) == "table", "catalog must be a table")
	assert(type(language) == "string" and language ~= "", "language must be a string")
	assert(type(catalogs) == "table", "catalogs must be a table")
	local strings = catalogs[language]
	if strings == nil then
		return nil, "unknown text language: " .. language
	end
	check_strings(strings, "catalogs." .. language)
	local fallback = catalogs.en
	if fallback == strings then
		fallback = nil
	end
	catalog.language = language
	catalog.strings = strings
	catalog.fallback = fallback
	return catalog
end

-- Dialog/UI helper: pick a localized phrase and fall back to the key itself
-- only when `allow_key` is true. This keeps missing data visible in tests.
function text.phrase(catalog, key, variables, allow_key)
	local value = text.get(catalog, key, variables)
	if value ~= nil then
		return value
	end
	if allow_key then
		return key
	end
	return nil
end
