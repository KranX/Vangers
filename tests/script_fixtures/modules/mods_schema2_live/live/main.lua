local mod = ...

function mod:init(mod_schema)
	local turret_type = mod_schema:add_object_type("live:turret", {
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

	mod_schema:add_multiplayer_mode("live:hold", {
		object_types = {
			turret = turret_type,
		},
		settings = {
			hold_ms = {
				type = "int",
				min = 1000,
				max = 60000,
			},
		},
	})
end

function mod:start(ctx)
	ctx.log("ctx mods", ctx.mods.helper and ctx.mods.helper.tag or "nil")
	local turret = mod:register_object_type("live:turret")
	turret:set_model("BtrEng")
	turret:set_height(0)
	turret:set_scale(2.2)
	turret:set_label("Turret")

	turret:on_create(function(callback_ctx, object)
		callback_ctx.log("create", object:id(), object:get("angle"))
		callback_ctx.log("long", string.rep("x", 2000))
	end)

	turret:on_tick(function(callback_ctx, object, dt_ms)
		local angle = object:get("angle")
		object:set("angle", (angle + dt_ms) % 4096)
		callback_ctx.diagnostics.counter("ticks", 1)
		callback_ctx.diagnostics.metric("last_angle", object:get("angle"))
		local report = callback_ctx.diagnostics.report()
		callback_ctx.log(
			"diag",
			report.counters.ticks,
			report.metrics.last_angle,
			report.events_dropped,
			report.callbacks_disabled
		)
		callback_ctx.log("tick", object:id(), object:get("angle"))
	end)

	turret:on_damage(function(callback_ctx, object, amount, source_actor_id)
		callback_ctx.log("damage", object:id(), amount, source_actor_id)
	end)

	turret:on_destroy(function(callback_ctx, object, reason)
		callback_ctx.log("destroy", object:id(), reason)
	end)

	local mode = mod:register_multiplayer_mode("live:hold")
	mode:set_title("Hold")
	mode:set_setting_default("hold_ms", 30000)
	mode:on_start(function(callback_ctx)
		local turret_type, type_error = callback_ctx.multiplayer_mode.object_type("turret")
		local mode_ctx = callback_ctx.multiplayer_mode.context()
		callback_ctx.log("mode start", callback_ctx.multiplayer_mode.setting("hold_ms"))
		callback_ctx.log("mode type", turret_type and turret_type.name or "nil", type_error or "")
		callback_ctx.log(
			"mode context",
			mode_ctx and mode_ctx.multiplayer_mode_name or "nil",
			mode_ctx and mode_ctx.settings.hold_ms or "nil"
		)
		callback_ctx.log("mode host flag", callback_ctx.multiplayer_mode.is_host())
		callback_ctx.log("net connected", callback_ctx.net.status().connected)
		local compass_ok, compass_error =
			callback_ctx.multiplayer_mode.set_compass(11, 22)
		local spawn_ok, spawn_error =
			callback_ctx.multiplayer_mode.set_spawn(33, 44)
		callback_ctx.log("mode compass", compass_ok and "ok" or compass_error)
		callback_ctx.log("mode spawn", spawn_ok and "ok" or spawn_error)
		if mode_ctx ~= nil then
			callback_ctx.log("mode world", mode_ctx.world_id)
			callback_ctx.log("mode tick", mode_ctx.tick)
			callback_ctx.log("mode time", mode_ctx.time_ms)
			callback_ctx.log("mode map", mode_ctx.map_size.x, mode_ctx.map_size.y)
		end

		local creation = callback_ctx.net.objects.create(turret_type, {
			x = 10,
			y = 20,
			properties = {
				angle = 7,
			},
		})
		callback_ctx.log("net creation state", creation:state())
		creation:on_created(function(object)
			created_object = object
			callback_ctx.log("net created", object:id(), object:get("angle"))
			local found = callback_ctx.net.objects.find({
				object_type = "live:object/turret",
				limit = 1,
			})
			callback_ctx.log("net find", #found)
			callback_ctx.log("net get", object:get("angle"), object:revision())
			object:set("angle", 11)
			callback_ctx.log("net set", object:get("angle"))
			callback_ctx.log("net delete", object:delete())
		end)
	end)
	mode:on_tick(function(callback_ctx, dt_ms)
		callback_ctx.log("mode tick", dt_ms)
	end)
	mode:on_finish(function(callback_ctx, reason)
		callback_ctx.log("mode finish", reason)
	end)
	mode:on_host_start(function(callback_ctx)
		callback_ctx.log("mode host")
	end)
end

function mod:on_stop(ctx)
	ctx.log("stop")
end

return mod
