-- Inventory item info panel rows. ActInt still draws the info panel and keeps
-- the selected item state; this module owns the row order and the price text.
vangers.ui = vangers.ui or {}

local catalog = vangers.api.require("ui/text")
local text = vangers.content.text

local inventory_info = {}

local function label(key)
	return text.require(catalog, key)
end

local function integer_text(value, name)
	if math.type(value) ~= "integer" then
		error(name .. " must be an integer", 3)
	end
	return tostring(value)
end

-- Returns { { text = ..., highlight = ... }, ... }. `comments` are the item's
-- original description lines. The load row is shown when the item template is
-- present, and the sell price only in the escave/iscreen inventory.
function inventory_info.lines(
	name,
	comments,
	has_load,
	load,
	has_price,
	price_defined,
	price
)
	local rows = {}
	local function add(value, highlight)
		rows[#rows + 1] = { text = value, highlight = highlight == true }
	end

	add(name, true)
	for _, comment in ipairs(comments) do
		add(comment, false)
	end
	if has_load then
		add(load, false)
	end
	if has_price then
		if price_defined then
			add(label("shop.price") .. integer_text(price, "price") .. " $", false)
		else
			add(label("shop.undefined_price"), false)
		end
	end
	return rows
end

-- Flat text/highlight pairs for ScriptEngine::CallDecision. The comments come
-- after the fixed arguments and their count is checked against `comment_count`.
function inventory_info.decision(
	name,
	comment_count,
	has_load,
	load,
	has_price,
	price_defined,
	price,
	...
)
	if math.type(comment_count) ~= "integer" or comment_count < 0 then
		error("comment_count must be a non-negative integer", 3)
	end
	local comments = { ... }
	if #comments ~= comment_count then
		error("inventory info comment count mismatch", 3)
	end
	local flat = {}
	for _, row in ipairs(inventory_info.lines(
		name,
		comments,
		has_load,
		load,
		has_price,
		price_defined,
		price
	)) do
		flat[#flat + 1] = row.text
		flat[#flat + 1] = row.highlight
	end
	return table.unpack(flat, 1, #flat)
end

vangers.ui.inventory_info = inventory_info
return inventory_info
