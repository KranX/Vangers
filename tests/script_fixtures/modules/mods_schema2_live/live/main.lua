local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("live:turret", {
		visible_to = "everyone",
		properties = {
			angle = {
				type = "int",
				min = 0,
				max = 4095,
				required = true,
			},
			enabled = {
				type = "bool",
			},
		},
	})
end

function mod:start(ctx)
	local turret = mod:register_object_type("live:turret")
	turret:set_model("BtrEng")
	turret:set_height(0)
	turret:set_scale(2.2)
	turret:set_label("Turret")

	turret:on_create(function(callback_ctx, object)
		callback_ctx.log("create", object:id(), object:get("angle"))
	end)

	turret:on_tick(function(callback_ctx, object, dt_ms)
		local angle = object:get("angle")
		object:set("angle", (angle + dt_ms) % 4096)
		callback_ctx.log("tick", object:id(), object:get("angle"))
	end)

	turret:on_damage(function(callback_ctx, object, amount, source_actor_id)
		callback_ctx.log("damage", object:id(), amount, source_actor_id)
	end)

	turret:on_destroy(function(callback_ctx, object, reason)
		callback_ctx.log("destroy", object:id(), reason)
	end)
end

function mod:on_stop(ctx)
	ctx.log("stop")
end

return mod
