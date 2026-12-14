local mod = ...
mod.tag = "helper"
local saved_ctx

function mod:init(mod_schema)
end

function mod:start(ctx)
	saved_ctx = ctx
end

function mod:has_net()
	return saved_ctx ~= nil and saved_ctx.net ~= nil
end

function mod:try_write()
	local ok, error_message = pcall(function()
		saved_ctx.name = "changed"
	end)
	return ok, error_message
end

return mod
