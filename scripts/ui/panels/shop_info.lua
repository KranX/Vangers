-- Right-side shop InfoPanel (selected owned mech): name and sell price.
-- ActInt still draws the InfoPanel; this module owns the row order and labels.
vangers.ui = vangers.ui or {}

local catalog = vangers.api.require("ui/text")
local text = vangers.content.text

local shop_info = {}

local function label(key)
	return text.require(catalog, key)
end

-- Returns { { text = ..., highlight = ... }, ... }. `has_shop` mirrors the
-- original GMechos check; `has_data` is false when the selected mech has no
-- uvsActInt pointer (the original shows the undefined-price row).
function shop_info.lines(name, has_data, sell_price, has_shop, world_unable)
	local rows = {}
	if type(name) == "string" and name ~= "" then
		rows[#rows + 1] = { text = name, highlight = true }
	end
	if has_shop and not world_unable then
		if not has_data then
			rows[#rows + 1] = { text = label("shop.undefined_price"), highlight = false }
		else
			if math.type(sell_price) ~= "integer" then
				error("sell_price must be an integer", 3)
			end
			rows[#rows + 1] = {
				text = label("shop.price") .. tostring(sell_price) .. " $",
				highlight = false,
			}
		end
	end
	return rows
end

-- Flat text/highlight pairs for ScriptEngine::CallDecision.
function shop_info.decision(...)
	local rows = shop_info.lines(...)
	local flat = {}
	for _, row in ipairs(rows) do
		flat[#flat + 1] = row.text
		flat[#flat + 1] = row.highlight
	end
	return table.unpack(flat, 1, #flat)
end

vangers.ui.shop_info = shop_info
return shop_info
