-- Economy rules shared by headless/shop code and shadow tests.
vangers.rules = vangers.rules or {}
vangers.rules.economy = vangers.rules.economy or {}
local economy = vangers.rules.economy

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

-- Legacy mech export cap: sell never exceeds buy, and a dead world zeroes both.
function vangers.rules.economy.clamp_mech_trade_price(buy, sell, dead_world)
	assert(math.type(buy) == "integer", "buy must be an integer")
	assert(math.type(sell) == "integer", "sell must be an integer")
	assert(type(dead_world) == "boolean", "dead_world must be a boolean")
	if sell > buy then
		sell = buy
	end
	if dead_world then
		buy = 0
		sell = 0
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

-- Tabutask BAD/GOOD status adjusts luck by the task's luck value, clamped to
-- [0, 100].
function vangers.rules.economy.tabutask_luck(luck, tabu_luck, bad)
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(tabu_luck) == "integer", "tabu_luck must be an integer")
	assert(type(bad) == "boolean", "bad must be a boolean")
	if bad then
		luck = luck - tabu_luck
		if luck < 0 then
			luck = 0
		end
	else
		luck = luck + tabu_luck
		if luck > 100 then
			luck = 100
		end
	end
	return luck
end

vangers.rules.economy.ranger_max = 15
vangers.rules.economy.shape = {
	bunch_slave = 2,
	ranger = 4,
	thief = 5,
	caravan = 7,
}

-- Adds rating points. Raffa mechs reset rating and become bunch slaves;
-- thieves and caravans keep their shape; otherwise rating at or above the
-- ranger threshold promotes the vanger and keeps the remainder.
function vangers.rules.economy.advance_rating(rating, delta, is_raffa, shape)
	assert(math.type(rating) == "integer", "rating must be an integer")
	assert(math.type(delta) == "integer", "delta must be an integer")
	assert(type(is_raffa) == "boolean", "is_raffa must be a boolean")
	assert(math.type(shape) == "integer", "shape must be an integer")

	rating = rating + delta
	if is_raffa then
		return 0, vangers.rules.economy.shape.bunch_slave
	end
	if shape == vangers.rules.economy.shape.thief or shape == vangers.rules.economy.shape.caravan then
		return rating, shape
	end
	if rating >= vangers.rules.economy.ranger_max then
		return rating - vangers.rules.economy.ranger_max,
			vangers.rules.economy.shape.ranger
	end
	return rating, shape
end

economy.home_list_update = {
	never = "never",
	always = "always",
	roll_two = "roll_two",
}

-- uvsShop::sellMechos status-mask branch. `candidates` hold
-- {constructor=bool, price=int, matches=bool}; returns the chosen index or -1.
function economy.select_status_mech_for_sale(candidates)
	assert(type(candidates) == "table", "candidates must be a table")
	local first = -1
	for i = 1, #candidates do
		local candidate = candidates[i]
		assert(type(candidate.constructor) == "boolean", "constructor must be a boolean")
		assert(math.type(candidate.price) == "integer", "price must be an integer")
		assert(type(candidate.matches) == "boolean", "matches must be a boolean")
		if not candidate.constructor and candidate.matches then
			first = i
			break
		end
	end
	if first < 0 then
		return -1
	end
	local best = first
	for i = first, #candidates do
		local candidate = candidates[i]
		if not candidate.constructor and
			candidate.price > candidates[best].price then
			best = i
		end
	end
	return best - 1
end

-- uvsEscave::may_go_away departure plan.
function economy.plan_escave_departure(locked, world_locked, bunch_slave, ranger, bunch_color)
	assert(type(locked) == "boolean", "locked must be a boolean")
	assert(type(world_locked) == "boolean", "world_locked must be a boolean")
	assert(type(bunch_slave) == "boolean", "bunch_slave must be a boolean")
	assert(type(ranger) == "boolean", "ranger must be a boolean")
	assert(math.type(bunch_color) == "integer", "bunch_color must be an integer")
	local plan = {
		can_leave = not locked and not world_locked,
		sell_mech = false,
		color = -1,
	}
	if plan.can_leave then
		plan.sell_mech = bunch_slave
		if ranger then
			plan.color = 3
		else
			plan.color = bunch_color
		end
	end
	return plan
end

-- uvsVanger::homeArrival shape actions.
function economy.plan_home_arrival(shape)
	assert(math.type(shape) == "integer", "shape must be an integer")
	local plan = {
		finish_cult_game = false,
		rating_bonus = false,
		list_update = economy.home_list_update.never,
		free_items = false,
		sell_move_roll = false,
		sell_treasure_roll = false,
		arrest = false,
		ranger_outcome = false,
	}
	if shape == 9 then -- tabutask
		plan.finish_cult_game = true
		plan.list_update = economy.home_list_update.always
		plan.free_items = true
	elseif shape == 2 then -- bunch slave
		plan.finish_cult_game = true
		plan.rating_bonus = true
		plan.list_update = economy.home_list_update.roll_two
		plan.free_items = true
	elseif shape == 7 then -- caravan
		plan.finish_cult_game = true
		plan.rating_bonus = true
		plan.sell_move_roll = true
	elseif shape == 4 then -- ranger
		plan.finish_cult_game = true
		plan.rating_bonus = true
		plan.list_update = economy.home_list_update.always
		plan.free_items = true
		plan.ranger_outcome = true
	elseif shape == 5 then -- thief
		plan.arrest = true
		plan.finish_cult_game = true
		plan.rating_bonus = true
		plan.sell_treasure_roll = true
	end
	return plan
end

-- Mechosoma statistics: gained goods add to sneak, lost goods to lost.
function economy.apply_sneak_loss(sneak, lost, current, previous)
	assert(math.type(sneak) == "integer", "sneak must be an integer")
	assert(math.type(lost) == "integer", "lost must be an integer")
	assert(math.type(current) == "integer", "current must be an integer")
	assert(math.type(previous) == "integer", "previous must be an integer")
	if current > previous then
		sneak = sneak + (current - previous)
	else
		lost = lost - (current - previous)
	end
	return { sneak = sneak, lost = lost }
end

-- Home arrival rating bonus by shape and cargo state.
function vangers.rules.economy.home_arrival_bonus(shape, has_goods)
	assert(math.type(shape) == "integer", "shape must be an integer")
	assert(type(has_goods) == "boolean", "has_goods must be a boolean")
	if shape == vangers.rules.economy.shape.bunch_slave then
		return has_goods and 10 or 2
	end
	if
		shape == vangers.rules.economy.shape.caravan
		or shape == vangers.rules.economy.shape.ranger
		or shape == vangers.rules.economy.shape.thief
	then
		return has_goods and 5 or 0
	end
	return 0
end

function vangers.rules.economy.home_arrival_updates_list(shape, roll_true)
	assert(math.type(shape) == "integer", "shape must be an integer")
	assert(type(roll_true) == "boolean", "roll_true must be a boolean")
	if shape == vangers.rules.economy.shape.bunch_slave then
		return roll_true
	end
	return shape == vangers.rules.economy.shape.ranger
end

function vangers.rules.economy.home_arrival_sells(shape, roll_true)
	assert(math.type(shape) == "integer", "shape must be an integer")
	assert(type(roll_true) == "boolean", "roll_true must be a boolean")
	return (shape == vangers.rules.economy.shape.caravan
		or shape == vangers.rules.economy.shape.thief) and roll_true
end

vangers.rules.economy.ranger_home = {
	none = 0,
	bunch_slave = 1,
	fatality = 2,
}

-- The caller rolls the second value only when the first roll is non-zero.
function vangers.rules.economy.ranger_home_outcome(first_zero, second_zero)
	assert(type(first_zero) == "boolean", "first_zero must be a boolean")
	assert(type(second_zero) == "boolean", "second_zero must be a boolean")
	if first_zero then
		return vangers.rules.economy.ranger_home.bunch_slave
	end
	if second_zero then
		return vangers.rules.economy.ranger_home.fatality
	end
	return vangers.rules.economy.ranger_home.none
end

-- First visit to a town adds 2 dominance, capped at 100.
function vangers.rules.economy.visit_dominance(dominance)
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	dominance = dominance + 2
	if dominance > 100 then
		dominance = 100
	end
	return dominance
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

-- Treasure marker values from the item param1 field.
vangers.rules.economy.treasure = {
	none = 0,
	in_shop = 2,
	in_gamer = 3,
}

-- Legacy luck roll: `luck + add_luck > roll`.
function vangers.rules.economy.luck_roll(luck, add_luck, roll)
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(add_luck) == "integer", "added luck must be an integer")
	assert(math.type(roll) == "integer", "roll must be an integer")
	return luck + add_luck > roll
end

-- The Ogorod rubbox offer requires a low rubbox count, spot shops only, and
-- optionally an advanced diagen status for the second box.
function vangers.rules.economy.rubbox_eligible(rubbox_count, diagen_status, is_ogorod)
	assert(math.type(rubbox_count) == "integer", "rubbox count must be an integer")
	assert(math.type(diagen_status) == "integer", "diagen status must be an integer")
	assert(type(is_ogorod) == "boolean", "is_ogorod must be a boolean")
	if not is_ogorod then
		return false
	end
	return rubbox_count < 1 or (rubbox_count < 2 and diagen_status >= 1)
end

function vangers.rules.economy.treasure_stolen(item_state)
	assert(math.type(item_state) == "integer", "item state must be an integer")
	return item_state == vangers.rules.economy.treasure.in_shop
end

function vangers.rules.economy.treasure_delivery_rewarded(item_state)
	assert(math.type(item_state) == "integer", "item state must be an integer")
	return item_state ~= vangers.rules.economy.treasure.in_gamer
end

function vangers.rules.economy.spot_treasure_deliverable(item_present, is_nobool, is_pipka)
	assert(type(item_present) == "boolean", "item_present must be a boolean")
	assert(type(is_nobool) == "boolean", "is_nobool must be a boolean")
	assert(type(is_pipka) == "boolean", "is_pipka must be a boolean")
	return item_present and not is_nobool and not is_pipka
end

function vangers.rules.economy.theft_dominance(dominance)
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	dominance = dominance - 15
	if dominance < 0 then
		dominance = 0
	end
	return dominance
end

function vangers.rules.economy.delivery_dominance(dominance)
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	dominance = dominance + 5
	if dominance > 100 then
		dominance = 100
	end
	return dominance
end

-- uvsEscave::arrest needs the escave item and a matching item in the vanger.
function vangers.rules.economy.arrest_succeeds(has_escave_item, has_matching_item)
	assert(type(has_escave_item) == "boolean", "has_escave_item must be a boolean")
	assert(type(has_matching_item) == "boolean", "has_matching_item must be a boolean")
	return has_escave_item and has_matching_item
end

-- Shared thief guard: caravan mech, an unmarked source item and (escave only) a
-- world other than Glorx. Spot callers pass is_glorx=false.
function vangers.rules.economy.thief_source_eligible(
	is_caravan,
	has_item,
	item_marked,
	is_glorx
)
	assert(type(is_caravan) == "boolean", "is_caravan must be a boolean")
	assert(type(has_item) == "boolean", "has_item must be a boolean")
	assert(type(item_marked) == "boolean", "item_marked must be a boolean")
	assert(type(is_glorx) == "boolean", "is_glorx must be a boolean")
	return is_caravan and has_item and not item_marked and not is_glorx
end

vangers.rules.economy.sell_treasure_outcome = {
	blocked = "blocked",
	promote = "promote",
	sell = "sell",
}

-- uvsVanger::sell_treasure_Item: locked shops do nothing; no treasure promotes
-- to ranger; otherwise one treasure is moved.
function vangers.rules.economy.plan_sell_treasure(shop_locked, has_treasure)
	assert(type(shop_locked) == "boolean", "shop_locked must be a boolean")
	assert(type(has_treasure) == "boolean", "has_treasure must be a boolean")
	local outcome = vangers.rules.economy.sell_treasure_outcome
	if shop_locked then
		return outcome.blocked
	end
	if not has_treasure then
		return outcome.promote
	end
	return outcome.sell
end

vangers.rules.economy.sell_move_source = {
	none = "none",
	mech_part = "mech_part",
	artifact = "artifact",
}

-- uvsVanger::sell_move_Item selection: prefer_mech_part is the legacy `where`
-- flag; artifacts are the fallback, then mech parts again.
function vangers.rules.economy.choose_sell_move_source(
	prefer_mech_part,
	has_mech_part,
	has_artifact
)
	assert(type(prefer_mech_part) == "boolean", "prefer_mech_part must be a boolean")
	assert(type(has_mech_part) == "boolean", "has_mech_part must be a boolean")
	assert(type(has_artifact) == "boolean", "has_artifact must be a boolean")
	local source = vangers.rules.economy.sell_move_source
	if prefer_mech_part and has_mech_part then
		return source.mech_part
	end
	if has_artifact then
		return source.artifact
	end
	if has_mech_part then
		return source.mech_part
	end
	return source.none
end

-- Rating points and prize credits for a finished cult game. Unknown kinds and
-- results below one award nothing; placement arrays are bounded like
-- core::GameResultReward.
vangers.rules.economy.game_kind = {
	eleech = 1,
	pipetka = 2,
	kernoboo = 3,
	weezyk = 4,
}

local GAME_RATING = {100, 50, 30, 10, 5, 1, 0}
local GAME_PRIZES = {
	[1] = {2000, 1000, 300, 100, 50},
	[2] = {1500, 1000, 500},
	[3] = {3000, 1000, 300},
	[4] = {5000},
}

function vangers.rules.economy.game_reward(game_kind, result)
	assert(math.type(game_kind) == "integer", "game kind must be an integer")
	assert(math.type(result) == "integer", "result must be an integer")
	local reward = { rating = 0, credits = 0 }
	if result < 1 then
		return reward
	end
	if result <= 6 then
		reward.rating = GAME_RATING[result]
	end
	local prizes = GAME_PRIZES[game_kind]
	if prizes ~= nil and result <= #prizes then
		reward.credits = prizes[result]
	end
	return reward
end

-- The caller must only roll RND(2) after the destination check, matching the
-- legacy short-circuit.
function vangers.rules.economy.passenger_sale_revenge(
	destination_is_current,
	roll_zero,
	source_is_current
)
	assert(type(destination_is_current) == "boolean", "destination must be a boolean")
	assert(type(roll_zero) == "boolean", "roll_zero must be a boolean")
	assert(type(source_is_current) == "boolean", "source must be a boolean")
	return not destination_is_current and roll_zero and not source_is_current
end
