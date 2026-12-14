-- AI profile and destination domains.

vangers.api.require("ai/profile")
vangers.api.require("ai/universe")

local profile = vangers.ai.profile
local universe = vangers.ai.universe

test("ai.profile gamer and slave shapes", function()
	local plan = profile.choose(profile.shape.gamer, false, 0, false, false, false)
	expect_equal(plan.action, profile.action.auto)
	expect_equal(plan.first_item, profile.item.none)
	expect_equal(plan.factors[1], profile.factor.killer)
	plan = profile.choose(profile.shape.gamer_slave, false, 0, false, false, false)
	expect_equal(plan.action, profile.action.brake)
	expect_equal(plan.factors[1], profile.factor.transport)
end)

test("ai.profile rejects an invalid shape argument", function()
	expect_error(function()
		profile.choose("gamer", false, 0, false, false, false)
	end, "shape type")
end)

test("ai.universe killer eligibility", function()
	expect_true(universe.killer_eligible(true, 0, true))
	expect_false(universe.killer_eligible(true, 2, true))
	expect_false(universe.killer_eligible(true, 0, false))
	expect_false(universe.killer_eligible(false, 0, true))
end)

test("ai.universe caravan cargo preference", function()
	expect_equal(universe.caravan_cargo(false, false, true, true), "none")
	expect_equal(universe.caravan_cargo(true, true, true, true), "none")
	expect_equal(universe.caravan_cargo(true, false, true, true), "artifact")
	expect_equal(universe.caravan_cargo(true, false, false, true), "mech_part")
	expect_equal(universe.caravan_cargo(true, false, false, false), "none")
end)

test("ai.universe destination policy is deterministic", function()
	local actor = { world = "WorldA", town = "TownA" }
	local worlds = { "WorldA", "WorldB" }
	local towns = { { name = "TownA" }, { name = "TownB" } }
	local first_roll = 10
	local rnd = {
		int = function(self, maximum)
			if maximum == 100 then
				return first_roll
			end
			return 0
		end,
	}
	local plan = universe.choose(actor, worlds, towns, rnd)
	expect_equal(plan.action, "enter_town")
	expect_equal(plan.target, "TownB")

	first_roll = 90
	rnd.int = function(self, maximum)
		if maximum == 100 then
			return first_roll
		end
		return 0
	end
	plan = universe.choose(actor, worlds, towns, rnd)
	expect_equal(plan.action, "travel")
	expect_equal(plan.target, "WorldB")

	plan = universe.choose(actor, { "WorldA" }, { { name = "TownA" } }, rnd)
	expect_equal(plan.action, "idle")
end)
