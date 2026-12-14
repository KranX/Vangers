-- Shop/quest UI flow: validates screen actions against stock, prices and
-- credits, then returns a plan for the host. Transactions stay in C++.
vangers.ui = vangers.ui or {}
local flow = vangers.ui.flow or {}
vangers.ui.flow = flow

vangers.api.require("ui/screens/shop")
vangers.api.require("ui/screens/quests")

local screen = vangers.ui.screen
local shop_screen = vangers.api.require("ui/screens/shop")
local quest_screen = vangers.api.require("ui/screens/quests")

local function price_for(context, item)
	if type(context.prices) == "table" then
		return context.prices[item] or 0
	end
	return context.price or 0
end

function flow.shop(action, payload, context)
	context = context or {}
	local result, error_message = screen.apply(shop_screen, action, payload)
	if result == nil then
		return nil, error_message
	end
	if action == "buy" then
		local stock = context.stock or 0
		local price = price_for(context, result.fields.item)
		local total = price * result.fields.count
		local credits = context.credits or 0
		if result.fields.count > stock then
			return nil, "not enough stock"
		end
		if total > credits then
			return nil, "not enough credits"
		end
		return {
			action = "buy",
			item = result.fields.item,
			count = result.fields.count,
			total = total,
			credits_after = credits - total,
			stock_after = stock - result.fields.count,
		}
	elseif action == "sell" then
		local price = context.sell_price or price_for(context, result.fields.item)
		local total = price * result.fields.count
		return {
			action = "sell",
			item = result.fields.item,
			count = result.fields.count,
			total = total,
			credits_after = (context.credits or 0) + total,
		}
	end
	return { action = action, fields = result.fields }
end

function flow.quest(action, payload, context)
	context = context or {}
	local result, error_message = screen.apply(quest_screen, action, payload)
	if result == nil then
		return nil, error_message
	end
	if action == "accept" then
		if context.accepted == true then
			return nil, "quest is already accepted"
		end
		return { action = "accept", id = result.fields.id }
	elseif action == "complete" then
		if context.accepted ~= true then
			return nil, "quest is not accepted"
		end
		if context.ready ~= true then
			return nil, "quest is not ready"
		end
		return {
			action = "complete",
			id = result.fields.id,
			reward = context.reward or 0,
		}
	end
	return { action = action, fields = result.fields }
end
