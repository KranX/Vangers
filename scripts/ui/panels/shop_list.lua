-- Shop list menu content. ActInt still draws and animates the fncMenu; this
-- module owns which bought mechs/items/weapons appear in it and in what order.
vangers.ui = vangers.ui or {}

local shop_list = {}

shop_list.ITEM_CLASS = 0
shop_list.WEAPON_CLASS = 1

local function included(mode, entry)
	if not entry.has_data or not entry.has_name then
		return false
	end
	if mode == "mech" then
		return true
	end
	if mode == "item" then
		return entry.class_id == shop_list.ITEM_CLASS
	end
	if mode == "weapon" then
		return entry.class_id == shop_list.WEAPON_CLASS
	end
	error("unknown shop list mode: " .. tostring(mode), 3)
end

-- Returns { { name = ..., code = ... }, ... }. The original shop only lists
-- entries that have live data and a name; items and weapons are additionally
-- split by their inventory class.
function shop_list.rows(mode, entries)
	local rows = {}
	for _, entry in ipairs(entries) do
		if included(mode, entry) then
			rows[#rows + 1] = { name = entry.name, code = entry.code }
		end
	end
	return rows
end

-- Flat name/code pairs for ScriptEngine::CallDecision. The entries arrive as
-- has_data, has_name, class_id, name, code, repeated `count` times.
function shop_list.decision(mode, count, ...)
	if math.type(count) ~= "integer" or count < 0 then
		error("count must be a non-negative integer", 3)
	end
	local flat_args = { ... }
	if #flat_args ~= count * 5 then
		error("shop list entry argument count mismatch", 3)
	end
	local entries = {}
	for index = 1, count do
		local base = (index - 1) * 5
		entries[index] = {
			has_data = flat_args[base + 1],
			has_name = flat_args[base + 2],
			class_id = flat_args[base + 3],
			name = flat_args[base + 4],
			code = flat_args[base + 5],
		}
	end
	local flat = {}
	for _, row in ipairs(shop_list.rows(mode, entries)) do
		flat[#flat + 1] = row.name
		flat[#flat + 1] = row.code
	end
	return table.unpack(flat, 1, #flat)
end

vangers.ui.shop_list = shop_list
return shop_list
