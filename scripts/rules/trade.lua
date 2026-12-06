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

-- Live shadow helpers: the same affordability check over the prepared shop
-- snapshot returned by vangers.game.shop(). They are intentionally small so
-- the live differential test can compare them with C++ prepared-list values.
function vangers.rules.trade.live_item_total(shop, count)
	if not shop or not shop.items or not shop.items[1] then
		return nil
	end
	return shop.items[1].price * count
end

function vangers.rules.trade.live_can_buy(balance, shop, count)
	local total = vangers.rules.trade.live_item_total(shop, count)
	if not total then
		return false, 0
	end
	return balance >= total, total
end

function vangers.rules.trade.live_mech_net(shop)
	if not shop or not shop.mechs or not shop.mechs[1] or not shop.owned_mechs then
		return nil
	end
	local owned = shop.owned_mechs[1]
	if not owned then
		return nil
	end
	return shop.mechs[1].price - owned.sell_price
end

-- Legacy price-word layout: the original shop calls RND(3) then RND(2) and
-- stores (high << 16) + low. Lua ports consume the same order through
-- vangers.rng.legacy so replay/differential tests keep the sequence.
function vangers.rules.trade.price_word(high, low)
	return high * 65536 + low
end

-- Legacy stock roll: 4 + RND(5) + 4. The caller passes the RND(5) result.
function vangers.rules.trade.stock_quantity(random_offset)
	return 4 + random_offset + 4
end
