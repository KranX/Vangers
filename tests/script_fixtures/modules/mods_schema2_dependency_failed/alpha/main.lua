local mod = ...
-- The schema and behavior sandboxes do not open coroutine; the live module
-- environment does. This makes alpha load in validation and fail in the live
-- loader, exercising manifest_dependency_failed for beta.
if type(coroutine) == "table" then
	error("live-only module failure")
end

function mod:init(mod_schema)
end

return mod
