local mod = ...

function mod:init(mod_schema)
	mod_schema:add_object_type("deniedpack:beacon", {
		visible_to = "everyone",
	})
end

return mod