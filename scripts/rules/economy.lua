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

-- Winner luck: add the number of beaten racers and cap at 100.
function vangers.rules.economy.luck_win(luck, total, first)
	if total > 0 and total - first > 0 then
		luck = luck + total - first
		if luck > 100 then
			luck = 100
		end
	end
	return luck
end

-- Luck penalties never go below zero.
function vangers.rules.economy.luck_loss(luck, amount)
	luck = luck - amount
	if luck < 0 then
		luck = 0
	end
	return luck
end

-- Every 20 delivered goods raise the bonus level by one per delivery event.
function vangers.rules.economy.goods_bonus(total, bonus)
	if total >= bonus * 20 then
		return bonus + 1
	end
	return bonus
end

function vangers.rules.economy.goods_bonus_ready(total, bonus)
	return total >= bonus * 20
end

-- Legacy harvest placement. `scores` is a 1-based Lua array, but
-- `player_index` is the zero-based slot used by the C++ list.
function vangers.rules.economy.harvest_place(scores, player_index, player_score)
	local total = #scores
	if total <= 0 then
		return 1
	end
	if player_index < 0 then
		player_index = 0
	end
	if player_index >= total then
		player_index = total - 1
	end

	local count = 1
	for i = 0, player_index - 1 do
		if scores[i + 1] >= player_score then
			count = count + 1
		end
	end
	for i = player_index, total - 1 do
		if scores[i + 1] > player_score then
			count = count + 1
		end
	end
	return count
end
