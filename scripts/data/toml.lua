-- Minimal deterministic TOML subset for static content and UI layouts.
-- It supports comments, bare keys, quoted strings, integers, booleans,
-- arrays, [sections] and [[array-of-tables]] entries. It intentionally does
-- not support dates, floats, multiline strings or inline tables; invalid input
-- raises a descriptive error so content authors get a hard failure.
local content = vangers.content
if content == nil then
	content = {}
	vangers.content = content
end
local toml = content.toml or {}
content.toml = toml

local function trim(value)
	return value:match("^%s*(.-)%s*$")
end

local function strip_comment(line)
	local quoted = false
	local escaped = false
	for index = 1, #line do
		local character = line:sub(index, index)
		if escaped then
			escaped = false
		elseif character == "\\" and quoted then
			escaped = true
		elseif character == '"' then
			quoted = not quoted
		elseif character == "#" and not quoted then
			return line:sub(1, index - 1)
		end
	end
	if quoted then
		error("unterminated string in TOML line: " .. line, 3)
	end
	return line
end

local escapes = {
	n = "\n",
	r = "\r",
	t = "\t",
	['"'] = '"',
	["\\"] = "\\",
}

local function parse_string(raw)
	local value = raw:sub(2, -2)
	local result = {}
	local index = 1
	while index <= #value do
		local character = value:sub(index, index)
		if character == "\\" then
			local escaped = value:sub(index + 1, index + 1)
			local replacement = escapes[escaped]
			if replacement == nil then
				error("unsupported TOML escape \\" .. escaped, 4)
			end
			result[#result + 1] = replacement
			index = index + 2
		else
			result[#result + 1] = character
			index = index + 1
		end
	end
	return table.concat(result)
end

local function split_array(body, line)
	local values = {}
	local start = 1
	local quoted = false
	local escaped = false
	local depth = 0
	for index = 1, #body do
		local character = body:sub(index, index)
		if escaped then
			escaped = false
		elseif character == "\\" and quoted then
			escaped = true
		elseif character == '"' then
			quoted = not quoted
		elseif not quoted and character == "[" then
			depth = depth + 1
		elseif not quoted and character == "]" then
			depth = depth - 1
			if depth < 0 then
				error("unbalanced array in TOML line: " .. line, 4)
			end
		elseif not quoted and character == "," and depth == 0 then
			values[#values + 1] = trim(body:sub(start, index - 1))
			start = index + 1
		end
	end
	if quoted then
		error("unterminated string in TOML line: " .. line, 4)
	end
	local tail = trim(body:sub(start))
	if tail ~= "" then
		values[#values + 1] = tail
	end
	return values
end

local function parse_value(raw, line)
	local value = trim(raw)
	if value == "" then
		error("missing TOML value in line: " .. line, 4)
	end
	if value:sub(1, 1) == '"' then
		if value:sub(-1) ~= '"' or #value < 2 then
			error("unterminated TOML string in line: " .. line, 4)
		end
		return parse_string(value)
	end
	if value == "true" then
		return true
	end
	if value == "false" then
		return false
	end
	if value:sub(1, 1) == "[" then
		if value:sub(-1) ~= "]" then
			error("unterminated TOML array in line: " .. line, 4)
		end
		local result = {}
		for _, item in ipairs(split_array(value:sub(2, -2), line)) do
			result[#result + 1] = parse_value(item, line)
		end
		return result
	end
	local integer = tonumber(value)
	if integer ~= nil and math.type(integer) == "integer" then
		return integer
	end
	error("unsupported TOML value '" .. value .. "' in line: " .. line, 4)
end

local function require_table(parent, key, line)
	local value = parent[key]
	if value == nil then
		value = {}
		parent[key] = value
	elseif type(value) ~= "table" then
		error("TOML key '" .. key .. "' is not a table in line: " .. line, 4)
	end
	return value
end

-- Standard TOML allows dotted array-of-tables names such as
-- `[[widgets.variants]]`. Resolve every parent segment, descending into the
-- last entry of an existing array-of-tables, then append to the final array.
local function table_array(root, name, line)
	local segments = {}
	for segment in name:gmatch("[^%.]+") do
		segments[#segments + 1] = segment
	end
	if #segments == 0 then
		error("empty TOML table array name", 3)
	end
	local current = root
	for index = 1, #segments - 1 do
		local key = segments[index]
		local value = current[key]
		if value == nil then
			value = {}
			current[key] = value
		elseif type(value) ~= "table" then
			error("TOML key '" .. key .. "' is not a table in line: " .. line, 4)
		end
		if #value > 0 and type(value[#value]) == "table" then
			value = value[#value]
		end
		current = value
	end
	local key = segments[#segments]
	local list = current[key]
	if list == nil then
		list = {}
		current[key] = list
	elseif type(list) ~= "table" then
		error("TOML key '" .. key .. "' is not a table in line: " .. line, 4)
	end
	local entry = {}
	list[#list + 1] = entry
	return entry
end

function toml.parse(text)
	assert(type(text) == "string", "TOML text must be a string")
	local root = {}
	local current = root
	local current_name = nil

	for raw_line in (text .. "\n"):gmatch("([^\n]*)\n") do
		local line = trim(strip_comment(raw_line))
		if line ~= "" then
			local array_name = line:match("^%[%[(.-)%]%]$")
			if array_name ~= nil then
				local name = trim(array_name)
				if name == "" then
					error("empty TOML table array name", 3)
				end
				current = table_array(root, name, line)
				current_name = name
			else
				local section_name = line:match("^%[(.-)%]$")
				if section_name ~= nil then
					local name = trim(section_name)
					if name == "" then
						error("empty TOML section name", 3)
					end
					current = require_table(root, name, line)
					current_name = name
				else
					local key, raw_value = line:match("^([%w_%-%.]+)%s*=%s*(.+)$")
					if key == nil then
						error(
							"expected 'key = value' or a table header in TOML line: " .. line,
							3
						)
					end
					if current[key] ~= nil then
						error(
							"duplicate TOML key '" .. key .. "' in section '"
								.. tostring(current_name or "<root>") .. "'",
							3
						)
					end
					current[key] = parse_value(raw_value, line)
				end
			end
		end
	end
	return root
end

return toml
