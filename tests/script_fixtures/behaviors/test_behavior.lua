local log = vangers.behavior_log or {}
vangers.behavior_log = log

return {
	spawn = function(ctx)
		log[#log + 1] = string.format(
			"spawn:%s:%s:%d:%d",
			ctx.type,
			ctx.name,
			ctx.id,
			ctx.tick
		)
	end,
	tick = function(ctx)
		log[#log + 1] = string.format("tick:%d:%d:%d", ctx.id, ctx.x, ctx.tick)
	end,
	touch = function(ctx, other)
		log[#log + 1] = string.format("touch:%d:%d", ctx.id, other.id)
	end,
	destroy = function(ctx)
		log[#log + 1] = "destroy:" .. ctx.id
	end,
}
