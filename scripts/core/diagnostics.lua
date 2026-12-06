-- Lua diagnostics on top of the host snapshot `vangers.diagnostics.stats()`.
-- Profiles, counters and gauges are development metrics; they are not saved.
vangers.diagnostics = vangers.diagnostics or {}
local diagnostics = vangers.diagnostics

diagnostics.profiles = diagnostics.profiles or {}
diagnostics.counters = diagnostics.counters or {}
diagnostics.metrics = diagnostics.metrics or {}

-- Run `fn(...)` and record the instruction delta. Errors are counted and
-- rethrown unchanged.
function diagnostics.profile(name, fn, ...)
	assert(type(name) == "string", "profile name must be a string")
	assert(type(fn) == "function", "profile target must be a function")

	local before = diagnostics.stats()
	local ok, result = pcall(fn, ...)
	local after = diagnostics.stats()

	local record = diagnostics.profiles[name]
	if not record then
		record = { calls = 0, instructions = 0, peak = 0, errors = 0 }
		diagnostics.profiles[name] = record
	end

	local delta = after.instructions - before.instructions
	record.calls = record.calls + 1
	record.instructions = record.instructions + delta
	if delta > record.peak then
		record.peak = delta
	end
	if not ok then
		record.errors = record.errors + 1
		error(result, 0)
	end
	return result
end

-- Deterministically sorted profile rows (name order).
function diagnostics.report()
	local names = {}
	for name in pairs(diagnostics.profiles) do
		names[#names + 1] = name
	end
	table.sort(names)

	local rows = {}
	for index, name in ipairs(names) do
		local record = diagnostics.profiles[name]
		rows[index] = {
			name = name,
			calls = record.calls,
			instructions = record.instructions,
			peak = record.peak,
			errors = record.errors,
			average = record.calls > 0 and record.instructions // record.calls or 0,
		}
	end
	return rows
end

function diagnostics.counter(name, amount)
	assert(type(name) == "string", "counter name must be a string")
	amount = amount == nil and 1 or amount
	assert(type(amount) == "number", "counter amount must be a number")
	diagnostics.counters[name] = (diagnostics.counters[name] or 0) + amount
	return diagnostics.counters[name]
end

function diagnostics.metric(name, value)
	assert(type(name) == "string", "metric name must be a string")
	assert(type(value) == "number", "metric value must be a number")
	diagnostics.metrics[name] = value
	return value
end

function diagnostics.trace(...)
	vangers.log("[trace]", ...)
end

-- Console helper: evaluates one chunk in the sandbox and returns its first
-- result. Intended for the developer console and tests, not gameplay code.
function diagnostics.console(chunk)
	assert(type(chunk) == "string", "console chunk must be a string")
	return vangers.diagnostics.eval(chunk)
end

function diagnostics.snapshot()
	return {
		stats = diagnostics.stats(),
		counters = diagnostics.counters,
		metrics = diagnostics.metrics,
	}
end

-- Clears Lua-side profiles/counters/metrics; engine stats keep accumulating.
function diagnostics.reset()
	diagnostics.profiles = {}
	diagnostics.counters = {}
	diagnostics.metrics = {}
end
