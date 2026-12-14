-- Dialog condition and diagen rule domains.

vangers.api.require("dialogs/condition")
vangers.api.require("dialogs/diagen")

local condition = vangers.dialogs.condition
local diagen = vangers.dialogs.diagen

test("dialogs.condition comparisons", function()
	expect_true(condition.compare("==", 2, 2))
	expect_false(condition.compare("==", 2, 3))
	expect_true(condition.compare(">=", 3, 3))
	expect_true(condition.compare(">", 3, 2))
	expect_true(condition.compare("<=", 2, 2))
	expect_true(condition.compare("<", 2, 3))
	expect_error(function()
		condition.compare("!=", 2, 2)
	end, "unknown operator")
end)

test("dialogs.condition luck checks", function()
	expect_true(condition.success(4, 5))
	expect_false(condition.success(5, 5))
	expect_false(condition.fiasco(4, 5))
	expect_true(condition.fiasco(5, 5))
end)

test("dialogs.diagen answer and session flags", function()
	expect_equal(diagen.answer_index(true, { 0, 3, 5 }, 0, 3), 1)
	expect_equal(diagen.answer_index(true, { 0, 3, 5 }, 0, 4), 0)
	expect_equal(diagen.answer_index(false, { 0, 3, 5 }, 0, 5), 1)
	expect_equal(diagen.level_for_bios(2), 2)
	expect_equal(diagen.level_for_bios(9), -1)
	local start = diagen.session_start(1, true, false)
	expect_equal(start.level, 1)
	expect_true(start.solid_query)
	expect_true(start.escave_empty)
	expect_true(diagen.cycle_exists(true, false))
	expect_false(diagen.cycle_exists(true, true))
end)

test("dialogs.diagen phrase expansion", function()
	local plan = diagen.expand_phrase("Hello $(Name)!", { Name = "Al" })
	expect_equal(plan.text, "Hello Al!")
	expect_true(plan.replaced)
	expect_false(plan.malformed)
	plan = diagen.expand_phrase("Hello $(Name)!", { Name = "Pilot" })
	expect_true(plan.too_long)
	plan = diagen.expand_phrase("Hello $(Missing)!", {})
	expect_true(plan.replaced)
	expect_equal(plan.text, "Hello Missing!")
	plan = diagen.expand_phrase("Broken $(Name", { Name = "Al" })
	expect_true(plan.malformed)
end)

test("dialogs.diagen status and command effects", function()
	expect_equal(diagen.promote_status(1), 2)
	expect_equal(diagen.degrade_status(1).status, 0)
	expect_equal(diagen.degrade_status(1).luck_delta, -15)
	local plan = diagen.degrade_status(0)
	expect_equal(plan.status, 0)
	expect_equal(plan.luck_delta, 0)
	expect_equal(diagen.weezyk_status(true), 2)
	expect_equal(diagen.weezyk_status(false), 1)
	expect_equal(diagen.scale_race_wait(300), 250)

	local result = diagen.apply_command("bPromotion", { bStatus = 1 })
	expect_equal(result.state.bStatus, 2)
	expect_equal(#result.actions, 0)
	result = diagen.apply_command("key2glorx_gift", {})
	expect_equal(result.actions[1], "world_link:0:1")
	local value, err = diagen.apply_command("missing", {})
	expect_nil(value)
	expect_true(type(err) == "string")
end)

test("dialogs.diagen ACCESS composition", function()
	local tokens = {
		{ kind = "value", value = true },
		{ kind = "and" },
		{ kind = "value", value = false },
	}
	expect_equal(diagen.evaluate_access(tokens), 0)
	tokens = {
		{ kind = "value", value = false },
		{ kind = "or" },
		{ kind = "value", value = true },
	}
	expect_equal(diagen.evaluate_access(tokens), 1)
end)

test("dialogs.diagen phrase turn generation", function()
	local state = {
		event_out = false,
		molecules = {
			{ phrase = "First", mood = 2, has_variants = true },
			{ mood = 4 },
		},
		next_index = 1,
		end_phrase = "Bye",
	}
	local plan = diagen.plan_turn(state)
	expect_true(plan.has_phrase)
	expect_equal(plan.phrase, "First")
	expect_equal(plan.mood, 2)
	expect_true(plan.has_variants)
	expect_false(plan.end_session)
	expect_equal(plan.next_index, 2)

	state.next_index = 2
	plan = diagen.plan_turn(state)
	expect_true(plan.has_phrase)
	expect_equal(plan.phrase, "Bye")
	expect_equal(plan.mood, 4)
	expect_true(plan.end_session)
	expect_equal(plan.next_index, 3)

	state.next_index = 3
	plan = diagen.plan_turn(state)
	expect_equal(plan.phrase, "Bye")
	expect_true(plan.end_session)
	expect_equal(plan.next_index, 3)

	state.next_index = 1
	state.event_out = true
	plan = diagen.plan_turn(state)
	expect_false(plan.has_phrase)
	expect_true(plan.end_session)
	expect_equal(plan.next_index, 1)
end)
