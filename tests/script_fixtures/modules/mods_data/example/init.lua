local ok, err = vangers.content.data.define_item({
	name = "MOD_CORN",
	type = 120,
	size = 1,
	count = 1,
	steeler_full = 4,
	steeler_empty = 2,
	param1 = 7,
	param2 = 9,
})
assert(ok, err)
vangers.mod_probe = vangers.mod_probe or {}
vangers.mod_probe.mod_data = true
return { name = "example" }
