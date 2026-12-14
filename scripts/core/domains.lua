-- Domain registry and migration coverage metric.

vangers.domains = vangers.domains or {}
local domains = vangers.domains

function domains.new()
	return { entries = {} }
end

function domains.register(registry, name, module, weight)
	if type(registry) ~= "table" or type(registry.entries) ~= "table" then
		return nil, "domain registry is invalid"
	end
	if type(name) ~= "string" or #name == 0 then
		return nil, "domain name must be a non-empty string"
	end
	if type(module) ~= "string" or #module == 0 then
		return nil, "domain module must be a non-empty string"
	end
	weight = weight or 1
	if math.type(weight) ~= "integer" or weight < 1 then
		return nil, "domain weight must be a positive integer"
	end
	for i = 1, #registry.entries do
		if registry.entries[i].name == name then
			return nil, "duplicate domain: " .. name
		end
	end
	registry.entries[#registry.entries + 1] = {
		name = name,
		module = module,
		weight = weight,
	}
	return true
end

function domains.coverage(registry)
	if type(registry) ~= "table" or type(registry.entries) ~= "table" then
		return nil, "domain registry is invalid"
	end
	local total = 0
	local covered = 0
	local missing = {}
	for i = 1, #registry.entries do
		local entry = registry.entries[i]
		total = total + entry.weight
		local ok = pcall(vangers.api.require, entry.module)
		if ok then
			covered = covered + entry.weight
		else
			missing[#missing + 1] = entry.name
		end
	end
	local percent = total == 0 and 0 or (covered * 100) // total
	return {
		total = total,
		covered = covered,
		percent = percent,
		missing = missing,
	}
end

domains.default = domains.new()
for _, entry in ipairs({
	{ "armor", "rules/armor" },
	{ "bullets", "rules/bullets" },
	{ "clock", "rules/clock" },
	{ "devices", "rules/devices" },
	{ "economy", "rules/economy" },
	{ "effects", "rules/effects" },
	{ "energy", "rules/energy" },
	{ "items", "rules/items" },
	{ "legacy", "rules/legacy" },
	{ "mechs", "rules/mechs" },
	{ "trade", "rules/trade" },
	{ "weapons", "rules/weapons" },
	{ "bunch", "universe/bunch" },
	{ "dolly", "universe/dolly" },
	{ "fly_farmer", "universe/fly_farmer" },
	{ "quests", "universe/quests" },
	{ "shop", "universe/shop" },
	{ "vanger", "universe/vanger" },
	{ "world", "universe/world" },
	{ "world_items", "universe/world_items" },
	{ "dialog_condition", "dialogs/condition" },
	{ "dialog_diagen", "dialogs/diagen" },
	{ "ai_profile", "ai/profile" },
	{ "ai_universe", "ai/universe" },
}) do
	assert(domains.register(domains.default, entry[1], entry[2]))
end
