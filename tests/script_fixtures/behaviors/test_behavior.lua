local function log()
	vangers.behavior_log = vangers.behavior_log or {}
	return vangers.behavior_log
end

local function append(value)
	local entries = log()
	entries[#entries + 1] = value
end

return {
	spawn = function(ctx)
		append(string.format(
			"spawn:%s:%s:%d:%d",
			ctx.type,
			ctx.name,
			ctx.id,
			ctx.tick
		))
	end,
	tick = function(ctx)
		append(string.format("tick:%d:%d:%d", ctx.id, ctx.x, ctx.tick))
	end,
	touch = function(ctx, other)
		append(string.format("touch:%d:%d", ctx.id, other.id))
	end,
	destroy = function(ctx)
		append("destroy:" .. ctx.id)
	end,
}
