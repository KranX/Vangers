-- Call-order adapters for legacy RND() sequences. These helpers are not full
-- AI/loot rules yet; they only keep the draw order identical while the domain
-- is migrated to Lua. Pass a legacy stream from vangers.rng.legacy.
vangers.rules = vangers.rules or {}
vangers.rules.legacy = vangers.rules.legacy or {}

local legacy = vangers.rules.legacy

local function require_count(count)
	if type(count) ~= "number" or count <= 0 then
		error("legacy rule count must be positive", 3)
	end
	return math.floor(count)
end

-- Legacy: RND(MAX_MECHOS_CONSTRACTOR) selects the first constructor mech.
function legacy.start_mech_offset(rnd, constructor_count)
	return rnd:int(require_count(constructor_count))
end

-- Legacy passenger wait reset:
--   wait > 1 and RND(5) == 0 -> reset
--   else wait > 2 and RND(3) == 0 -> reset
--   else wait > 3 -> reset
-- The first reset short-circuits the second draw, exactly like the C++ code.
function legacy.passenger_reset(rnd, wait)
	if wait > 1 and rnd:int(5) == 0 then
		return true
	end
	if wait > 2 and rnd:int(3) == 0 then
		return true
	end
	return wait > 3
end

-- Legacy fly-farmer corn: RND(5) + 1.
function legacy.fly_farmer_param(rnd)
	return rnd:int(5) + 1
end

-- Legacy crypt item selection: RND(icount) picks an offset in the item range.
function legacy.crypt_item_index(rnd, count)
	return rnd:int(require_count(count))
end
