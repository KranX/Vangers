-- Deterministic headless UI snapshots for scenario tests.
vangers.ui = vangers.ui or {}
local snapshot = vangers.ui.snapshot or {}
vangers.ui.snapshot = snapshot

function snapshot.capture(state)
	if type(state) ~= "table" or type(state.stack) ~= "table" or #state.stack == 0 then
		return nil, "ui state is invalid"
	end
	local stack = {}
	for i = 1, #state.stack do
		stack[i] = state.stack[i]
	end
	return string.format(
		"screen=%s;stack=%s;last=%s;revision=%d",
		state.stack[#state.stack],
		table.concat(stack, "/"),
		tostring(state.last_action or "none"),
		state.revision or 0
	)
end

function snapshot.screen_result(result)
	if type(result) ~= "table" then
		return "invalid"
	end
	local fields = {}
	if type(result.fields) == "table" then
		local keys = {}
		for key in pairs(result.fields) do
			keys[#keys + 1] = key
		end
		table.sort(keys)
		for _, key in ipairs(keys) do
			fields[#fields + 1] = tostring(key) .. "=" .. tostring(result.fields[key])
		end
	end
	return result.screen .. "." .. result.action .. "(" .. table.concat(fields, ",") .. ")"
end
