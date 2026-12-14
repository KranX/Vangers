-- Shop PricePanel rows. ActInt still draws the InfoPanel and keeps the
-- selected-item state; this module owns the labels, row order and the stats
-- shown for the selected mech/item/weapon/device.
vangers.ui = vangers.ui or {}

local catalog = vangers.api.require("ui/text")
local text = vangers.content.text

local shop_price = {}

local function label(key)
	return text.require(catalog, key)
end

local function integer_text(value, name)
	if math.type(value) ~= "integer" then
		error(name .. " must be an integer", 3)
	end
	return tostring(value)
end

local function stat(label_key, value)
	return label(label_key) .. " " .. tostring(value)
end

-- Returns { { text = ..., highlight = ... }, ... }. `has_data` is false when
-- the selected entry has no uvsActInt pointer: the original only keeps the
-- name and the broken marker in that case.
function shop_price.lines(
	mode,
	kind,
	has_data,
	has_params,
	sell,
	world_unable,
	broken,
	name,
	price,
	sell_price,
	damage,
	load,
	shots,
	burst,
	energy_shield,
	restoring_speed,
	mechanic_armor,
	velocity,
	spiral_capacity,
	air_reserve,
	working_time,
	in_pack
)
	local rows = {}
	local function add(value, highlight)
		rows[#rows + 1] = { text = value, highlight = highlight == true }
	end

	if type(name) == "string" and name ~= "" then
		add(name, true)
	end
	if mode == "mech" and broken then
		add(label("shop.broken"))
	end
	if not has_data then
		return rows
	end
	if not world_unable and (mode ~= "mech" or not broken) then
		local value = sell and sell_price or price
		add(label("shop.price") .. integer_text(value, "price") .. " $")
	end
	if mode == "mech" then
		if has_params and not sell then
			add(stat("shop.energy_shield", energy_shield))
			add(stat("shop.restoring_speed", restoring_speed))
			add(
				label("shop.mechanic_armor") .. " " .. tostring(mechanic_armor) ..
				" " .. label("shop.velocity") .. " " .. tostring(velocity)
			)
			add(stat("shop.spiral_capacity", spiral_capacity))
			add(stat("shop.air_reserve", air_reserve))
		end
	elseif has_params and not sell then
		if kind == "weapon" then
			add(stat("shop.damage", damage))
			if not world_unable then
				add(stat("shop.load", load))
			end
			add(stat("shop.shots", shots))
			add(stat("shop.burst", burst))
		elseif kind == "device" then
			if not world_unable then
				add(
					label("shop.working_time") .. " " .. tostring(working_time) ..
					label("shop.seconds")
				)
			end
		else
			add(stat("shop.damage", damage))
			add(stat("shop.in_pack", in_pack))
		end
	end
	return rows
end

-- Flat text/highlight pairs for ScriptEngine::CallDecision.
function shop_price.decision(...)
	local rows = shop_price.lines(...)
	local flat = {}
	for _, row in ipairs(rows) do
		flat[#flat + 1] = row.text
		flat[#flat + 1] = row.highlight
	end
	return table.unpack(flat, 1, #flat)
end

vangers.ui.shop_price = shop_price
return shop_price
