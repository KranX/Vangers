-- Bunch/cycle rules extracted from uvsBunch::Quant and nextCycle.
vangers.universe = vangers.universe or {}
vangers.universe.bunch = vangers.universe.bunch or {}

-- One bunch tick. `unavailable` and `games` are 1-based arrays; stage numbers
-- stay zero-based like the C++ tables. Stage selection and world callbacks
-- remain in the caller.
function vangers.universe.bunch.tick(
	unable,
	resource,
	cirt_q,
	cirt_max,
	dolly_unavailable,
	has_game,
	network,
	current_stage,
	cycle_count,
	unavailable,
	games
)
	local result = {
		resource = resource,
		reroll = false,
		cirt_q = cirt_q,
		cycle_complete = false,
		update_resource = false,
		end_game = false,
		next_stage = -1,
		current_stage = current_stage,
		became_unable = false,
		change_goods = false,
		begin_game = false,
	}
	if unable then
		return result
	end

	result.resource = resource - 1
	result.reroll = result.resource < 0

	local cv = cirt_q
	if dolly_unavailable then
		cv = cirt_max + 1
	end
	if cv >= cirt_max then
		result.cycle_complete = true
		result.update_resource = true
		result.end_game = has_game and not network
		cv = cv - cirt_max

		local next = vangers.universe.bunch.next_stage(
			current_stage,
			cycle_count,
			unavailable
		)
		if next == nil then
			result.became_unable = true
			result.current_stage = 0
		else
			result.next_stage = next
			result.current_stage = next
			result.change_goods = true
			result.begin_game = games ~= nil
				and games[next + 1] == true
				and not network
		end
	end
	result.cirt_q = cv
	return result
end

-- Returns the next available zero-based stage after `current_stage`, or nil
-- when every stage is unavailable. `unavailable` is a 1-based Lua array.
function vangers.universe.bunch.next_stage(current_stage, cycle_count, unavailable)
	if cycle_count <= 0 then
		return nil
	end

	current_stage = current_stage % cycle_count
	if current_stage < 0 then
		current_stage = current_stage + cycle_count
	end

	local stage = current_stage + 1
	if stage == cycle_count then
		stage = 0
	end

	local steps = 0
	while unavailable[stage + 1] do
		stage = stage + 1
		if stage == cycle_count then
			stage = 0
		end
		steps = steps + 1
		if steps > cycle_count then
			return nil
		end
	end
	return stage
end

-- Previous available zero-based stage before `cycle`, wrapping once and
-- returning nil after one extra probe.
function vangers.universe.bunch.previous_stage(cycle, cycle_count, unavailable)
	if cycle_count <= 0 then
		return nil
	end

	local stage = (cycle - 1) % cycle_count
	if stage < 0 then
		stage = stage + cycle_count
	end

	local steps = 0
	while unavailable[stage + 1] do
		stage = stage - 1
		if stage < 0 then
			stage = cycle_count - 1
		end
		steps = steps + 1
		if steps > cycle_count then
			return nil
		end
	end
	return stage
end

-- Non-current stages halve their cirt queue when the tick counter is a
-- multiple of the stage time. Non-positive times are never due.
function vangers.universe.bunch.cirt_decay(cirt_q, current_stage, stage, counter, cycle_time)
	assert(math.type(cirt_q) == "integer", "cirt_q must be an integer")
	assert(type(current_stage) == "boolean", "current_stage must be a boolean")
	assert(math.type(counter) == "integer", "counter must be an integer")
	assert(math.type(cycle_time) == "integer", "cycle_time must be an integer")
	if not current_stage and cycle_time > 0 and counter % cycle_time == 0 then
		return cirt_q >> 1
	end
	return cirt_q
end

-- Scores one cirt container for sale. Stage dolly indices are zero-based;
-- indices 1..dolly_index_count-1 can count as bad (index 0 never does).
function vangers.universe.bunch.score_cirt(
	param1,
	param2,
	stage_dolly_indices,
	current_dolly_index,
	dolly_index_count,
	abort_on_good
)
	assert(math.type(param1) == "integer", "param1 must be an integer")
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(type(stage_dolly_indices) == "table", "stage_dolly_indices must be a table")
	assert(math.type(current_dolly_index) == "integer", "current index must be an integer")
	assert(math.type(dolly_index_count) == "integer", "dolly index count must be an integer")
	assert(type(abort_on_good) == "boolean", "abort_on_good must be a boolean")

	local score = {
		good = 0,
		bad = 0,
		cool_index = 0,
		strength = 0,
		accepted = false,
	}
	if param2 == 0 then
		return score
	end

	local best_good = 0
	local best_bad = 0
	local cool_index = 0
	local remaining = param2
	for i = 1, #stage_dolly_indices do
		local index = stage_dolly_indices[i]
		if ((1 << index) & remaining) ~= 0 then
			local nibble = (param1 >> (index * 3)) & 7
			if best_good < nibble then
				best_good = nibble
				cool_index = index
			end
			remaining = remaining ~ (1 << index)
		end
	end

	if remaining ~= 0 then
		for i = 1, dolly_index_count - 1 do
			if ((1 << i) & remaining) ~= 0 then
				local nibble = (param1 >> (i * 3)) & 7
				if best_bad < nibble then
					best_bad = nibble
				end
			end
		end
	end

	if abort_on_good and best_good >= best_bad and best_good > 0 then
		return score
	end
	if best_good >= best_bad and best_good > 0 then
		score.cool_index = cool_index
		score.strength = (param1 >> (cool_index * 3)) & 7
		if cool_index == current_dolly_index then
			score.good = 2 * score.strength
		else
			score.good = score.strength
		end
		score.accepted = true
		return score
	end

	score.bad = best_bad
	return score
end

vangers.universe.bunch.race_vanger_limit = 6

-- Whether the current stage's game can be entered at this town. town_match is
-- the caller's name comparison for the town-begin entry.
function vangers.universe.bunch.can_start_game(
	has_game,
	goods_end,
	goods_beg,
	total,
	is_race,
	town_match
)
	assert(type(has_game) == "boolean", "has_game must be a boolean")
	assert(math.type(goods_end) == "integer", "goods_end must be an integer")
	assert(math.type(goods_beg) == "integer", "goods_beg must be an integer")
	assert(math.type(total) == "integer", "total must be an integer")
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(town_match) == "boolean", "town_match must be a boolean")
	if not has_game or goods_end == 0 or goods_beg == 0 then
		return false
	end
	if total > vangers.universe.bunch.race_vanger_limit then
		return false
	end
	return is_race and town_match
end

-- uvsBunch::game_soon scans forward from current+1 up to cycle_count-1 without
-- wrapping back to the current stage, skipping unavailable dollying stages.
-- Returns nil when no later stage is available.
function vangers.universe.bunch.next_game_stage(current_stage, cycle_count, unavailable)
	assert(math.type(current_stage) == "integer", "current_stage must be an integer")
	assert(math.type(cycle_count) == "integer", "cycle_count must be an integer")
	assert(type(unavailable) == "table", "unavailable must be a table")
	if cycle_count <= 0 then
		return nil
	end
	for i = 1, cycle_count - 1 do
		local stage = (current_stage + i) % cycle_count
		if not unavailable[stage + 1] then
			return stage
		end
	end
	return nil
end

-- uvsBunch::real_hunter_now: an available dolly during a started race lets the
-- hunter in; one start-goods item is handed out when available.
function vangers.universe.bunch.real_hunter(
	dolly_unavailable,
	has_game,
	is_race,
	started,
	has_start_goods
)
	assert(type(dolly_unavailable) == "boolean", "dolly_unavailable must be a boolean")
	assert(type(has_game) == "boolean", "has_game must be a boolean")
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(started) == "boolean", "started must be a boolean")
	assert(type(has_start_goods) == "boolean", "has_start_goods must be a boolean")
	local decision = {
		active = false,
		give_start_goods = false,
	}
	if dolly_unavailable or not has_game then
		return decision
	end
	if is_race and started then
		decision.active = true
		decision.give_start_goods = has_start_goods
	end
	return decision
end

-- uvsBunch::addCirt: add the packed strength to every matching stage and
-- accumulate the total. cirt_values is updated in place.
function vangers.universe.bunch.add_cirt(param1, param2, stage_dolly_indices, cirt_values)	assert(math.type(param1) == "integer", "param1 must be an integer")
	assert(math.type(param2) == "integer", "param2 must be an integer")
	assert(type(stage_dolly_indices) == "table", "stage_dolly_indices must be a table")
	assert(type(cirt_values) == "table", "cirt_values must be a table")
	assert(#stage_dolly_indices == #cirt_values, "stage and cirt arrays must match")
	local total = 0
	for i = 1, #stage_dolly_indices do
		local index = stage_dolly_indices[i]
		if ((1 << index) & param2) ~= 0 then
			local strength = (param1 >> (index * 3)) & 7
			total = total + strength
			cirt_values[i] = cirt_values[i] + strength
		end
	end
	return total
end

-- Whether a race's town-begin entry matches the queried town. Harvests never
-- match a town for game_soon/game_now.
function vangers.universe.bunch.cult_town_matches(
	is_race,
	town_is_escave,
	escave_matches,
	spot_matches
)
	assert(type(is_race) == "boolean", "is_race must be a boolean")
	assert(type(town_is_escave) == "boolean", "town_is_escave must be a boolean")
	assert(type(escave_matches) == "boolean", "escave_matches must be a boolean")
	assert(type(spot_matches) == "boolean", "spot_matches must be a boolean")
	if not is_race then
		return false
	end
	if town_is_escave then
		return escave_matches
	end
	return spot_matches
end

-- uvsBunch::game_soon after the next-stage scan.
function vangers.universe.bunch.game_soon_matches(
	has_game,
	is_race,
	town_is_escave,
	escave_matches,
	spot_matches
)
	assert(type(has_game) == "boolean", "has_game must be a boolean")
	return has_game and vangers.universe.bunch.cult_town_matches(
		is_race,
		town_is_escave,
		escave_matches,
		spot_matches
	)
end

-- uvsBunch::Check: stage dolly indices must be bios_index * 3 + stage + 1.
-- dolly_indices is 1-based; stage numbers stay zero-based.
function vangers.universe.bunch.validate_dolly_indices(bios_index, dolly_indices)
	assert(math.type(bios_index) == "integer", "bios_index must be an integer")
	assert(type(dolly_indices) == "table", "dolly_indices must be a table")
	for stage = 0, #dolly_indices - 1 do
		if dolly_indices[stage + 1] ~= bios_index * 3 + stage + 1 then
			return false
		end
	end
	return true
end

-- uvsBunch::begin_harvest: a waiting gamer ends the previous harvest; the
-- first score starts at 3 + RND(5).
function vangers.universe.bunch.plan_harvest_start(gamer_wait, already_end)
	assert(type(gamer_wait) == "boolean", "gamer_wait must be a boolean")
	assert(type(already_end) == "boolean", "already_end must be a boolean")
	return {
		end_harvest = gamer_wait and not already_end,
		score_base = 3,
		score_range = 5,
	}
end

vangers.universe.bunch.race_start_branch = {
	none = "none",
	start_goods = "start_goods",
	gamer_goods = "gamer_goods",
}

-- uvsBunch::begin_race branch and start-good count.
function vangers.universe.bunch.plan_race_start_branch(no_goods_type, location_matches, gamer_in_shop)
	assert(type(no_goods_type) == "boolean", "no_goods_type must be a boolean")
	assert(type(location_matches) == "boolean", "location_matches must be a boolean")
	assert(type(gamer_in_shop) == "boolean", "gamer_in_shop must be a boolean")
	local branch = vangers.universe.bunch.race_start_branch
	if not location_matches or not gamer_in_shop then
		return branch.none
	end
	if no_goods_type then
		return branch.start_goods
	end
	return branch.gamer_goods
end

function vangers.universe.bunch.race_start_goods_count(no_goods_type, configured_count)
	assert(type(no_goods_type) == "boolean", "no_goods_type must be a boolean")
	assert(math.type(configured_count) == "integer", "configured_count must be an integer")
	if no_goods_type then
		return 6
	end
	return configured_count
end

function vangers.universe.bunch.race_start_lottery_wins(luck, add_luck, roll100, has_goods)
	assert(math.type(luck) == "integer", "luck must be an integer")
	assert(math.type(add_luck) == "integer", "add_luck must be an integer")
	assert(math.type(roll100) == "integer", "roll100 must be an integer")
	assert(type(has_goods) == "boolean", "has_goods must be a boolean")
	return luck + add_luck > roll100 and has_goods
end

-- uvsVanger::add_to_race.
function vangers.universe.bunch.plan_race_join(race_mech, total, goods_count, one_goods_type)
	assert(type(race_mech) == "boolean", "race_mech must be a boolean")
	assert(math.type(total) == "integer", "total must be an integer")
	assert(math.type(goods_count) == "integer", "goods_count must be an integer")
	assert(type(one_goods_type) == "boolean", "one_goods_type must be a boolean")
	local join = race_mech and total < 6
	if not join then
		return {
			join = false,
			take_goods = false,
			hunter = false,
			goods_after = goods_count,
			total_after = total,
		}
	end
	local take_goods = goods_count > 0
	return {
		join = true,
		take_goods = take_goods,
		hunter = one_goods_type,
		goods_after = take_goods and goods_count - 1 or goods_count,
		total_after = total + 1,
	}
end

-- uvsVanger::addGOODS: a vanger at the start town takes one configured good
-- while any remain.
function vangers.universe.bunch.can_take_start_goods(town_matches, goods_count)
	assert(type(town_matches) == "boolean", "town_matches must be a boolean")
	assert(math.type(goods_count) == "integer", "goods_count must be an integer")
	return town_matches and goods_count > 0
end

-- uvsVanger::gatherCirt: only dollies in the current world contribute.
function vangers.universe.bunch.apply_cirt_gather(flags, mask, cirt, index, current_world, dolly_world)
	assert(math.type(flags) == "integer", "flags must be an integer")
	assert(math.type(mask) == "integer", "mask must be an integer")
	assert(math.type(cirt) == "integer", "cirt must be an integer")
	assert(math.type(index) == "integer", "index must be an integer")
	assert(math.type(current_world) == "integer", "current_world must be an integer")
	assert(math.type(dolly_world) == "integer", "dolly_world must be an integer")
	if dolly_world == current_world then
		flags = flags | cirt
		mask = mask | (1 << index)
	end
	return { flags = flags, mask = mask }
end

-- uvsBunch::addGOODS_any: only vangers waiting at an escave or spot receive
-- cult-game goods.
function vangers.universe.bunch.can_receive_cult_goods(awaiting_escave, awaiting_spot)
	assert(type(awaiting_escave) == "boolean", "awaiting_escave must be a boolean")
	assert(type(awaiting_spot) == "boolean", "awaiting_spot must be a boolean")
	return awaiting_escave or awaiting_spot
end

-- uvsBunch::bring_harvest_GOODS.
function vangers.universe.bunch.plan_harvest_delivery(town_matches, goods_count)
	assert(type(town_matches) == "boolean", "town_matches must be a boolean")
	assert(math.type(goods_count) == "integer", "goods_count must be an integer")
	local accept = town_matches and goods_count > 0
	local reward = accept and 10 * goods_count or 0
	return { accept = accept, reward = reward }
end

-- uvsBunch::bring_race_GOODS.
function vangers.universe.bunch.plan_race_delivery(
	town_matches,
	has_goods,
	goods_end_count,
	item_after_scan
)
	assert(type(town_matches) == "boolean", "town_matches must be a boolean")
	assert(type(has_goods) == "boolean", "has_goods must be a boolean")
	assert(math.type(goods_end_count) == "integer", "goods_end_count must be an integer")
	assert(type(item_after_scan) == "boolean", "item_after_scan must be a boolean")
	local refund = town_matches and goods_end_count ~= 0 and item_after_scan
	local reward = refund and 10 * goods_end_count or 0
	return {
		counted = town_matches and has_goods,
		refund = refund,
		reward = reward,
	}
end

-- uvsVanger::sellCirt/_sellCirt_: a delivered container adds its strength to
-- the stage queue and the gamer total; reaching cirtMAX fires END_CYCLE.
function vangers.universe.bunch.apply_cirt_delivery(cirt_q, cirt_max, gamer_cirt, strength)
	assert(math.type(cirt_q) == "integer", "cirt_q must be an integer")
	assert(math.type(cirt_max) == "integer", "cirt_max must be an integer")
	assert(math.type(gamer_cirt) == "integer", "gamer_cirt must be an integer")
	assert(math.type(strength) == "integer", "strength must be an integer")
	local next_q = cirt_q + strength
	return {
		cirt_q = next_q,
		gamer_cirt = gamer_cirt + strength,
		end_cycle = next_q >= cirt_max,
	}
end

-- uvsBunch::game_exit. Returns 0 for the legacy early sentinel when the
-- current dolly is not ready or its world is beyond the first four worlds.
-- Otherwise scans stages after the current one, wrapping once: races need a
-- town match, harvests match immediately. Returns -1 when nothing matches.
-- Stage arrays are 1-based; stage numbers stay zero-based.
function vangers.universe.bunch.game_exit_stage(
	current_stage,
	cycle_count,
	current_dolly_unavailable,
	current_world_index,
	unavailable,
	has_game,
	is_race,
	town_match
)
	assert(math.type(current_stage) == "integer", "current_stage must be an integer")
	assert(math.type(cycle_count) == "integer", "cycle_count must be an integer")
	assert(
		type(current_dolly_unavailable) == "boolean",
		"current_dolly_unavailable must be a boolean"
	)
	assert(math.type(current_world_index) == "integer", "current_world_index must be an integer")
	assert(type(unavailable) == "table", "unavailable must be a table")
	assert(type(has_game) == "table", "has_game must be a table")
	assert(type(is_race) == "table", "is_race must be a table")
	assert(type(town_match) == "table", "town_match must be a table")

	if current_dolly_unavailable or current_world_index > 3 then
		return 0
	end
	for i = 1, cycle_count do
		local stage = (i + current_stage) % cycle_count
		if not unavailable[stage + 1] and has_game[stage + 1] then
			if is_race[stage + 1] then
				if town_match[stage + 1] then
					return stage
				end
			else
				return stage
			end
		end
	end
	return -1
end

-- uvsBunch::game_wait_end: a harvest on a ready dolly in the first four
-- worlds advances to the next cycle; everything else returns -1.
function vangers.universe.bunch.game_wait_end_stage(
	has_game,
	is_harvest,
	dolly_available,
	dolly_world_index,
	next_stage
)
	assert(type(has_game) == "boolean", "has_game must be a boolean")
	assert(type(is_harvest) == "boolean", "is_harvest must be a boolean")
	assert(type(dolly_available) == "boolean", "dolly_available must be a boolean")
	assert(math.type(dolly_world_index) == "integer", "dolly_world_index must be an integer")
	assert(math.type(next_stage) == "integer", "next_stage must be an integer")

	if has_game and is_harvest and dolly_available and dolly_world_index < 4 then
		return next_stage
	end
	return -1
end

-- uvsBunch::begin_race locTimer: base wait plus a dominance percentage.
function vangers.universe.bunch.race_wait_ticks(base_wait, dominance)
	assert(math.type(base_wait) == "integer", "base_wait must be an integer")
	assert(math.type(dominance) == "integer", "dominance must be an integer")
	local delta = (base_wait * dominance) / 100
	if delta >= 0 then
		delta = math.floor(delta)
	else
		delta = math.ceil(delta)
	end
	return base_wait + delta
end

vangers.universe.bunch.harvest_farmer_spawn = {
	network_skip = "network_skip",
	kron_patrol = "kron_patrol",
	world_fly_farmer = "world_fly_farmer",
}

-- uvsBunch::begin_harvest farmer spawning.
function vangers.universe.bunch.plan_harvest_farmer_spawn(network, current_world, kron_active)
	assert(type(network) == "boolean", "network must be a boolean")
	assert(type(current_world) == "boolean", "current_world must be a boolean")
	assert(type(kron_active) == "boolean", "kron_active must be a boolean")
	local spawn = vangers.universe.bunch.harvest_farmer_spawn
	if network then
		return spawn.network_skip
	end
	if current_world and kron_active then
		return spawn.kron_patrol
	end
	return spawn.world_fly_farmer
end
