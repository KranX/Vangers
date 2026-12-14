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
			active = {
				type = "bool",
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
	marker:on_destroy(function(callback_ctx, instance)
		callback_ctx.log("destroy", instance:id())
	end)
	ctx.net.objects.on("created", function(instance)
		ctx.log("global_created", instance:id(), instance:get("value"))
	end)
	ctx.net.objects.on("removed", function(instance, reason)
		ctx.log("global_removed", instance:id(), reason)
	end)
end

function mod:net_create()
	creation = saved_ctx.net.objects.create("net:object/marker", {
		x = 5,
		y = 6,
		properties = {
			value = 3,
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
	object:set("value", 10)
	object:set("value", 20)
	object:set("active", true)
	object:set_view({
		model = "Bug",
		label = "Marker",
		scale = 2.0,
	})
	object:set_visible_to("team", 4)
	return object:revision()
end

function mod:net_delete()
	return object:delete()
end

function mod:net_state()
	return creation and creation:state() or "nil"
end

function mod:net_object()
	return object
end

function mod:net_find_id()
	local found = saved_ctx.net.objects.find({
		object_type = "net:object/marker",
		limit = 1,
	})
	return found[1] and found[1]:id() or -1
end

function mod:net_get_value(id)
	local found = saved_ctx.net.objects.get(id)
	return found and found:get("value") or -1
end

return mod
