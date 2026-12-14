-- Live text source for legacy dialog/UI data files. Catalogs are registered by
-- content packs and keyed by the legacy relative path; the C++ file loader
-- falls back to the original file when this module has no entry.
vangers.live = vangers.live or {}
local bridge = vangers.live.text or {}
vangers.live.text = bridge

bridge.catalogs = bridge.catalogs or {}

function bridge.add(catalog)
	if type(catalog) ~= "table" then
		error("text bridge catalog must be a table", 2)
	end
	bridge.catalogs[#bridge.catalogs + 1] = catalog
	return catalog
end

function bridge.load(path)
	assert(type(path) == "string" and path ~= "", "text bridge path must be a string")
	for i = #bridge.catalogs, 1, -1 do
		local value = vangers.content.text.get(bridge.catalogs[i], path)
		if value ~= nil then
			return value
		end
	end
	return nil
end

return bridge
