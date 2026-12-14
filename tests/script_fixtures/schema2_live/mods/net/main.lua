local mod = ...
local saved_ctx
local creation
local object
local marker_type
local round_ticks = 0

function mod:init(mod_schema)
	marker_type = mod_schema:add_object_type("net:marker", {
		visible_to = "everyone",
		properties = {
			value = {
				type = "int",
				min = 0,
				max = 100,
			},
		},
	})
	mod_schema:add_multiplayer_mode("net:round", {
		object_types = {
			marker = marker_type,
		},
		settings = {
			ticks = {
				type = "int",
				min = 1,
				max = 1000,
			},
		},
	})
end

function mod:start(ctx)
	saved_ctx = ctx
	local marker = mod:register_object_type("net:marker")
	marker:on_create(function(callback_ctx, instance)
		callback_ctx.log("create", instance:id())
	end)
	ctx.net.objects.on("created", function(instance)
		ctx.log("global_created", instance:id(), instance:get("value"))
	end)

	local mode = mod:register_multiplayer_mode("net:round")
	mode:set_title("Round")
	mode:set_setting_default("ticks", 2)
	mode:on_start(function(callback_ctx)
		round_ticks = 0
		callback_ctx.log("mode start", callback_ctx.multiplayer_mode.setting("ticks"))
		callback_ctx.multiplayer_mode.show_message("round start")
	end)
	mode:on_tick(function(callback_ctx, dt_ms)
		round_ticks = round_ticks + 1
		callback_ctx.log("mode tick", dt_ms, round_ticks)
		if round_ticks >= callback_ctx.multiplayer_mode.setting("ticks") then
			callback_ctx.multiplayer_mode.finish("round_done")
		end
	end)
	mode:on_finish(function(callback_ctx, reason)
		callback_ctx.log("mode finish", reason)
	end)
	mode:on_host_start(function(callback_ctx)
		callback_ctx.log("mode host")
	end)
end

function mod:net_create()
	creation = saved_ctx.net.objects.create("net:object/marker", {
		x = 8,
		y = 9,
		properties = {
			value = 4,
		},
	})
	creation:on_created(function(instance)
		object = instance
		saved_ctx.log("created_cb", instance:id(), instance:get("value"))
	end)
	creation:on_rejected(function(error)
		saved_ctx.log("rejected_cb", error.code, error.message)
	end)
	return creation:state()
end

function mod:net_set()
	object:set("value", 42)
	return object:revision()
end

function mod:net_state()
	return creation and creation:state() or "nil"
end

function mod:net_value()
	return object and object:get("value") or -1
end

function mod:net_find_value()
	local found = saved_ctx.net.objects.find({
		object_type = "net:object/marker",
		limit = 1,
	})
	return found[1] and found[1]:get("value") or -1
end

function mod:net_revision()
	return object and object:revision() or -1
end

function mod:on_stop(ctx)
	ctx.log("stop")
end

return mod
