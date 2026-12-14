-- Deployable turret side mod (schema 2).
-- The durable turret object carries angle/speed properties and uses the
-- common object view. It does not register a game mode, so it can run next to
-- any other mod.
local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("turret:turret", {
		visible_to = "everyone",
		properties = {
			angle = {
				type = "int",
				min = 0,
				max = 4095,
				required = true,
			},
			speed = {
				type = "int",
				min = 1,
				max = 1000,
			},
		},
	})
end

function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")

	turret_type:set_model("BtrEng")
	turret_type:set_height(0)
	turret_type:set_scale(2.2)
	turret_type:set_label("Turret")

	turret_type:on_create(function(callback_ctx, object)
		callback_ctx.log("turret created", object:id())
	end)

	turret_type:on_tick(function(callback_ctx, object, dt_ms)
		local status = callback_ctx.net.status()
		if not status.connected then
			return
		end
		if not object:is_valid() or not object:can_update() then
			return
		end

		local angle = object:get("angle")
		local speed = object:get("speed")
		object:set("angle", (angle + speed * dt_ms / 1000) % 4096)
	end)

	turret_type:on_destroy(function(callback_ctx, object, reason)
		callback_ctx.log("turret removed", object:id(), reason)
	end)

	function mod.deploy(player)
		local status = ctx.net.status()
		if not status.connected then
			return nil, {
				code = "not_connected",
				message = "turret requires a multiplayer session",
			}
		end

		player = player or ctx.world.local_player()
		if player == nil then
			return nil, {
				code = "no_player",
				message = "local player is not in a world",
			}
		end

		local turret_creation, creation_error = ctx.net.objects.create(turret_type, {
			world_id = player:world_id(),
			x = player:x(),
			y = player:y(),
			radius = 64,
			properties = {
				angle = 0,
				speed = 100,
			},
			view = {
				model = "BtrEng",
				height = 0,
				scale = 2.2,
				label = "Turret",
			},
		})

		if turret_creation == nil then
			return nil, creation_error
		end

		turret_creation:on_created(function(object)
			ctx.log("turret deployed", object:id())
		end)

		turret_creation:on_rejected(function(error)
			ctx.log("turret rejected", error.code, error.message)
		end)

		return turret_creation
	end
end

return mod
