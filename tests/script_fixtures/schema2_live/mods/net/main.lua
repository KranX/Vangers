local mod = ...
local saved_ctx
local creation
local object

function mod:init(mod_schema)
	mod_schema:add_object_type("net:marker", {
		visible_to = "everyone",
		properties = {
			value = {
				type = "int",
				min = 0,
				max = 100,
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

return mod
