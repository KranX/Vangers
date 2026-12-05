-- Trade rules used by the data/shadow tests and the headless shop scenario.
vangers.rules = vangers.rules or {}
vangers.rules.trade = vangers.rules.trade or {}

function vangers.rules.trade.buy_price(town, item_name)
	local price = vangers.data.price(town, item_name)
	if not price then
		return nil
	end
	return price.buy
end

function vangers.rules.trade.sell_price(town, item_name)
	local price = vangers.data.price(town, item_name)
	if not price then
		return nil
	end
	return price.sell
end

function vangers.rules.trade.total(town, item_name, count)
	local price = vangers.data.price(town, item_name)
	if not price then
		return nil
	end
	return price.buy * count
end

function vangers.rules.trade.can_buy(balance, town, item_name, count)
	local total = vangers.rules.trade.total(town, item_name, count)
	if not total then
		return false, 0
	end
	return balance >= total, total
end
