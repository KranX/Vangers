local function log()
	vangers.behavior_log = vangers.behavior_log or {}
	return vangers.behavior_log
end

local function append(value)
	local entries = log()
	entries[#entries + 1] = value
end

return {
	device_in = function(ctx)
		append(string.format("in:%d:%d:%d", ctx.id, ctx.owner_id, ctx.slot))
	end,
	device_out = function(ctx)
		append(string.format("out:%d:%d", ctx.id, ctx.owner_id))
	end,
	device_active = function(ctx)
		append(string.format("active:%d:%d", ctx.id, ctx.slot))
	end,
	device_deactive = function(ctx)
		append(string.format("deactive:%d", ctx.id))
	end,
	device_quant = function(ctx)
		append(string.format("quant:%d:%d:%d", ctx.id, ctx.ammo, ctx.cooldown))
	end,
	device_empty = function(ctx)
		append(string.format("empty:%d", ctx.id))
	end,
}
