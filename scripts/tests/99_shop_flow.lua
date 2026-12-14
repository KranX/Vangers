-- Shop and quest UI flow validation.

vangers.api.require("ui/flow")

local flow = vangers.ui.flow

test("shop flow buys against stock and credits", function()
	local plan = assert(flow.shop("buy", { item = "RUBBOX", count = 2 }, {
		stock = 5, price = 100, credits = 500,
	}))
	expect_equal(plan.action, "buy")
	expect_equal(plan.total, 200)
	expect_equal(plan.credits_after, 300)
	expect_equal(plan.stock_after, 3)

	local next_plan, error_message = flow.shop("buy", { item = "RUBBOX", count = 6 }, {
		stock = 5, price = 100, credits = 500,
	})
	expect_nil(next_plan)
	expect_true(type(error_message) == "string")
	next_plan, error_message = flow.shop("buy", { item = "RUBBOX", count = 2 }, {
		stock = 5, price = 300, credits = 500,
	})
	expect_nil(next_plan)
	expect_true(type(error_message) == "string")
end)

test("shop flow sells with the sell price", function()
	local plan = assert(flow.shop("sell", { item = "RUBBOX", count = 2 }, {
		sell_price = 40, credits = 10,
	}))
	expect_equal(plan.total, 80)
	expect_equal(plan.credits_after, 90)
end)

test("shop flow validates screen actions", function()
	local plan, error_message = flow.shop("buy", { item = "", count = 1 }, {})
	expect_nil(plan)
	expect_true(type(error_message) == "string")
	plan, error_message = flow.shop("missing", {}, {})
	expect_nil(plan)
	expect_true(type(error_message) == "string")
end)

test("quest flow accepts and completes", function()
	local plan = assert(flow.quest("accept", { id = "tabutask" }, {}))
	expect_equal(plan.action, "accept")
	local next_plan, error_message = flow.quest("accept", { id = "tabutask" }, {
		accepted = true,
	})
	expect_nil(next_plan)
	expect_true(type(error_message) == "string")
	next_plan, error_message = flow.quest("complete", { id = "tabutask" }, {
		accepted = true, ready = false,
	})
	expect_nil(next_plan)
	expect_true(type(error_message) == "string")
	plan = assert(flow.quest("complete", { id = "tabutask" }, {
		accepted = true, ready = true, reward = 100,
	}))
	expect_equal(plan.reward, 100)
end)
