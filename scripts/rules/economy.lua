-- Economy rules shared by headless/shop code and shadow tests.
vangers.rules = vangers.rules or {}
vangers.rules.economy = vangers.rules.economy or {}

local function trunc(number)
	if number >= 0 then
		return math.floor(number)
	end
	return math.ceil(number)
end

-- Legacy mech trade bracket and dominance adjustment. Mirrors
-- core::AdjustMechTradePrice, including integer dt and truncation toward zero.
function vangers.rules.economy.mech_trade_price(
	base_buy,
	base_sell,
	cirt_q,
	cirt_max,
	dominance,
	apply_cycle,
	integer_dt
)
	local buy = base_buy
	local sell = base_sell

	if apply_cycle and cirt_max > 0 then
		buy = trunc((buy * 1.5 * cirt_q + buy * (cirt_max - cirt_q)) / cirt_max)
		sell = trunc((sell * cirt_q + sell * 0.5 * (cirt_max - cirt_q)) / cirt_max)
	end

	local t = dominance / 100.0
	if t > 1.0 then
		t = 1.0
	end
	if t < -1.0 then
		t = -1.0
	end

	if t > 0.0 then
		local dt
		if integer_dt then
			dt = trunc((buy - sell) / 2)
		else
			dt = (buy - sell) / 2.0
		end
		buy = trunc(buy - t * dt)
		sell = trunc(sell + t * dt)
	else
		buy = trunc(buy * (1.0 - t))
		sell = trunc(sell * (1.0 + t))
	end

	return { buy = buy, sell = sell }
end
