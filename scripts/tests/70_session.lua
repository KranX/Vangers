-- Session decision state machine.

vangers.api.require("session/state")

local session = vangers.session

test("session main-menu decisions", function()
	local plan = assert(session.plan("main_menu", "new_game"))
	expect_equal(plan.next, "new_game")
	plan = assert(session.plan("main_menu", "open_load"))
	expect_equal(plan.next, "load_menu")
	plan = assert(session.plan("main_menu", "quit"))
	expect_equal(plan.next, "quit")

	local next_state, error_message = session.plan("main_menu", "continue_game", {})
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
	plan = assert(session.plan("main_menu", "continue_game", { has_save = true }))
	expect_equal(plan.next, "game")
end)

test("session load and cancel decisions", function()
	local plan = assert(session.plan("load_menu", "load", { has_save = true }))
	expect_equal(plan.next, "game")
	local next_state, error_message = session.plan("load_menu", "load", {})
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
	plan = assert(session.plan("load_menu", "cancel"))
	expect_equal(plan.next, "main_menu")
end)

test("session rejects actions in the wrong state", function()
	local next_state, error_message = session.plan("main_menu", "die")
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
	next_state, error_message = session.plan("game", "new_game")
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
	next_state, error_message = session.plan("missing", "start")
	expect_nil(next_state)
	expect_true(type(error_message) == "string")
end)

test("session new game reaches escave, exit and death", function()
	local final, history = session.run("boot", {
		"boot_done",
		"new_game",
		"start",
		"enter_escave",
		"leave_escave",
		"die",
		"return_to_menu",
	})
	expect_table(final)
	expect_equal(final.name, "main_menu")
	expect_equal(#history, 7)
	expect_equal(final.last_action, "return_to_menu")
end)

test("session continue and load paths", function()
	local final = session.run("boot", {
		"boot_done",
		{ action = "continue_game", has_save = true },
		"finish",
		"return_to_menu",
	})
	expect_equal(final.name, "main_menu")

	final = session.run("main_menu", {
		"open_load",
		{ action = "load", has_save = true },
		"enter_escave",
		"return_to_menu",
	})
	expect_equal(final.name, "main_menu")

	local failed, error_message = session.run("main_menu", {
		{ action = "continue_game", has_save = false },
	})
	expect_nil(failed)
	expect_true(type(error_message) == "string")
end)

test("session apply copies state", function()
	local state = session.new("main_menu")
	local next_state = assert(session.apply(state, "new_game"))
	expect_equal(state.name, "main_menu")
	expect_equal(next_state.name, "new_game")
	expect_equal(next_state.revision, 1)
	expect_equal(state.revision, 0)
end)
