local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("alpha:marker", {
		visible_to = "everyone",
		properties = {
			value = { type = "int", min = 0, max = 10 },
		},
	})
end

function mod.vangers_hidden()
	return vangers == nil
end

return mod
