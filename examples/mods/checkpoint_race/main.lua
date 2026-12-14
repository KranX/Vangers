local mod = ...

function mod:init(mod_schema)
	local checkpoint_type = mod_schema:add_object_type("checkpoint_race:checkpoint", {
		visible_to = "everyone",
		properties = {
			index = {
				type = "int",
				min = 0,
				max = 63,
				required = true,
			},
		},
	})

	local progress_type = mod_schema:add_object_type("checkpoint_race:progress", {
		visible_to = "owner",
		properties = {
			expected = {
				type = "int",
				min = -1,
				max = 63,
			},
		},
	})

	mod_schema:add_multiplayer_mode("checkpoint_race:race", {
		default_access = "owner",
		object_types = {
			checkpoint = checkpoint_type,
			progress = progress_type,
		},
		access = {
			checkpoint = {
				create = "host",
				update = "host",
				delete = "host",
			},
			progress = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
		},
		settings = {
			checkpoints_number = {
				type = "int",
				min = 1,
				max = 64,
			},
		},
	})
end

function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("checkpoint_race:race")
	mode:set_title("Checkpoint Race")
	mode:set_setting_default("checkpoints_number", 9)

	local race = mode:use_checkpoint_race()
	race:set_pass_radius(48)
	race:set_spawn_radius(400)
	race:set_spawn_ring_slots(8)
	race:set_progress_field("expected")
	race:set_checkpoint_model("Teleport")
	race:set_checkpoint_scale(2.5)
	race:set_start_message("Grab the checkpoints")

	race:on_checkpoint(function(callback_ctx, checkpoint, index)
		callback_ctx.multiplayer_mode.show_message("Checkpoint " .. index)
	end)

	race:on_finish(function(callback_ctx, reason)
		if reason == "chain_complete" then
			callback_ctx.multiplayer_mode.show_message("Chain complete")
		end
	end)
end

return mod
