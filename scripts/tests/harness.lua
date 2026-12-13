-- Small deterministic assertion harness for the Lua-only rule suite.
-- The C++ runner loads this file, then every other tests/*.lua file, then calls
-- run_tests(). Tests register themselves with test(name, fn).

local cases = {}

function test(name, fn)
	assert(type(name) == "string" and #name > 0, "test name must be a string")
	assert(type(fn) == "function", "test body must be a function")
	cases[#cases + 1] = { name = name, fn = fn }
end

local function fail(message)
	error(message, 3)
end

function expect_true(value, label)
	if value ~= true then
		fail((label or "value") .. ": expected true, got " .. tostring(value))
	end
end

function expect_false(value, label)
	if value ~= false then
		fail((label or "value") .. ": expected false, got " .. tostring(value))
	end
end

function expect_equal(actual, expected, label)
	if actual ~= expected then
		fail(
			(label or "value")
				.. ": expected "
				.. tostring(expected)
				.. ", got "
				.. tostring(actual)
		)
	end
end

function expect_table(value, label)
	if type(value) ~= "table" then
		fail((label or "value") .. ": expected table, got " .. type(value))
	end
end

function expect_number(value, label)
	if type(value) ~= "number" then
		fail((label or "value") .. ": expected number, got " .. type(value))
	end
end

function expect_nil(value, label)
	if value ~= nil then
		fail((label or "value") .. ": expected nil, got " .. tostring(value))
	end
end

function expect_function(value, label)
	if type(value) ~= "function" then
		fail((label or "value") .. ": expected function, got " .. type(value))
	end
end

function expect_error(fn, label)
	local ok = pcall(fn)
	if ok then
		fail((label or "call") .. ": expected an error")
	end
end

function run_tests()
	local failed = 0
	for _, case in ipairs(cases) do
		local ok, err = pcall(case.fn)
		if not ok then
			failed = failed + 1
			vangers.log("FAIL: " .. case.name .. ": " .. tostring(err))
		end
	end
	vangers_test_total = #cases
	vangers_test_failed = failed
	return failed
end
