local mod = ...

function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("control_point:marker", {
		visible_to = "everyone",
		properties = {
			holder_station = {
				type = "int",
				min = 0,
				max = 255,
			},
			active = {
				type = "bool",
			},
		},
	})

	local result_type = mod_schema:add_object_type("control_point:result", {
		visible_to = "everyone",
		properties = {
			finished = {
				type = "bool",
			},
			winner_station = {
				type = "int",
				min = 0,
				max = 255,
			},
		},
	})

	mod_schema:add_multiplayer_mode("control_point:hold", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
			result = result_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
			result = {
				create = "host",
				update = "everyone",
				delete = "host",
			},
		},
		settings = {
			hold_ms = {
				type = "int",
				min = 1000,
				max = 600000,
			},
		},
	})
end

function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("control_point:hold")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)

	local held_ms = 0
	local finished = false

	mode:on_start(function(callback_ctx)
		callback_ctx.multiplayer_mode.show_message("Hold the center")
	end)

	mode:on_tick(function(callback_ctx, dt_ms)
		if finished then
			return
		end
		held_ms = held_ms + dt_ms
		if held_ms >= callback_ctx.settings.hold_ms then
			finished = true
			callback_ctx.multiplayer_mode.finish("held")
		end
	end)

	mode:on_finish(function(callback_ctx, reason)
		if reason == "held" then
			callback_ctx.multiplayer_mode.show_message("Control point secured")
		end
	end)
end

return mod
