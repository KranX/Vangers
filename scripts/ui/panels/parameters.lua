-- Escave PARAMETERS overlay. The legacy fncMenu area redraws an InfoPanel with
-- the live Luck and Dominance values; the line structure lives in the
-- ui/layouts/parameters_panel TOML and the labels in the shared UI catalog.
-- Rendering stays in C++ (actint InfoPanel), including the CP866 conversion.
vangers.ui = vangers.ui or {}

vangers.api.require("data/toml")
vangers.api.require("ui/layout")
local layout = vangers.ui.layout
local catalog = vangers.api.require("ui/text")
local text = vangers.content.text

local parameters = {}

local model = nil
local function screen()
	if model == nil then
		local loaded, err = layout.load("ui/layouts/parameters_panel")
		if loaded == nil then
			error(err, 3)
		end
		model = loaded
	end
	return model
end

local function require_integer(value, label)
	if math.type(value) ~= "integer" then
		error(label .. " must be an integer", 3)
	end
	return value
end

-- Expands the layout lines into InfoPanel rows. A row with `value` produces a
-- second centered row with the live number, highlighted at `highlight_at`.
function parameters.lines(luck, dominance)
	require_integer(luck, "luck")
	require_integer(dominance, "dominance")
	local values = { luck = luck, dominance = dominance }
	local lines = {}
	for _, line in ipairs(screen().lines) do
		if line.text == "" then
			lines[#lines + 1] = { text = "", highlight = false }
		else
			lines[#lines + 1] = {
				text = text.require(catalog, line.text),
				highlight = false,
			}
		end
		if line.value ~= nil then
			local value = values[line.value]
			if value == nil then
				error("unknown parameters value: " .. line.value, 3)
			end
			lines[#lines + 1] = {
				text = tostring(value),
				value = value,
				highlight = value >= (line.highlight_at or 100),
			}
		end
	end
	return lines
end

-- Flat text/highlight pairs for ScriptEngine::CallDecision. Value rows send
-- the integer itself so the C++ bridge keeps the exact legacy number text.
function parameters.decision(luck, dominance)
	local lines = parameters.lines(luck, dominance)
	local result = {}
	for _, line in ipairs(lines) do
		result[#result + 1] = line.value ~= nil and line.value or line.text
		result[#result + 1] = line.highlight
	end
	return table.unpack(result, 1, #result)
end

vangers.ui.parameters = parameters
return parameters
