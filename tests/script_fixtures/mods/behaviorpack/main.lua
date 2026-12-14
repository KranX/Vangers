local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("behaviorpack:beacon", {
		visible_to = "everyone",
		properties = {
			state = { type = "int", min = 0, max = 2 },
			label = { type = "text", max_text = 32 },
		},
	})
end

function mod:start(ctx)
	local beacon = mod:register_object_type("behaviorpack:beacon")
	beacon:set_model("Bug")
end

return mod