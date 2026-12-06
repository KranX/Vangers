-- Diagen condition helpers.
vangers.dialogs = vangers.dialogs or {}
local condition = vangers.dialogs.condition or {}
vangers.dialogs.condition = condition

condition.operators = {
	["=="] = "eq",
	[">="] = "ge",
	[">"] = "gt",
	["<="] = "le",
	["<"] = "lt",
}

-- Compares two integers with a diagen operator. Unknown operators are an error,
-- mirroring the legacy "Wrong operation" abort.
function condition.compare(op, a, b)
	assert(type(op) == "string", "op must be a string")
	assert(math.type(a) == "integer", "a must be an integer")
	assert(math.type(b) == "integer", "b must be an integer")
	local kind = condition.operators[op]
	if kind == nil then
		error("wrong dialog operation: " .. op, 2)
	end
	if kind == "eq" then
		return a == b
	elseif kind == "ge" then
		return a >= b
	elseif kind == "gt" then
		return a > b
	elseif kind == "le" then
		return a <= b
	end
	return a < b
end

-- Q::SUCCESS luck check: realRND(100) in [0, 100) is below the luck value.
function condition.success(roll, luck)
	assert(math.type(roll) == "integer", "roll must be an integer")
	assert(math.type(luck) == "integer", "luck must be an integer")
	return roll < luck
end

-- Q::FIASCO luck check: realRND(60) in [0, 60) is at or above the luck value.
function condition.fiasco(roll, luck)
	assert(math.type(roll) == "integer", "roll must be an integer")
	assert(math.type(luck) == "integer", "luck must be an integer")
	return roll >= luck
end
