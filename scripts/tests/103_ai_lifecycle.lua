-- AI reactions, guard behavior, item lifecycle and live command builder tests.

vangers.require("ai/reaction")
vangers.require("ai/guard")
vangers.require("rules/lifecycle")
vangers.require("player/commands")
vangers.require("legacy/actint")

local reaction = vangers.ai.reaction
local guard = vangers.ai.guard
local lifecycle = vangers.rules.lifecycle
local commands = vangers.player.commands
local actint = vangers.legacy.actint

test("ai reaction prioritizes flee, attack, pursuit and trade", function()
	local plan = reaction.plan({
		damage = 10,
		attacker_id = 7,
		health = 20,
		armed = true,
		ammo = 3,
		escape_route = true,
	})
	expect_equal(plan.kind, reaction.kind.flee)
	expect_equal(plan.target, 7)

	plan = reaction.plan({
		damage = 10,
		attacker_id = 7,
		health = 80,
		armed = true,
		ammo = 3,
	})
	expect_equal(plan.kind, reaction.kind.attack)

	plan = reaction.plan({
		attacker_id = 7,
		health = 80,
		armed = true,
		ammo = 3,
	})
	expect_equal(plan.kind, reaction.kind.pursue)

	plan = reaction.plan({
		trade_offer = true,
		health = 100,
	})
	expect_equal(plan.kind, reaction.kind.trade)
	expect_true(reaction.can_trade(false, true, false))
	expect_false(reaction.can_trade(true, true, false))
	expect_false(reaction.can_trade(false, true, true))

	plan = reaction.plan({
		damage = 5,
		attacker_id = 9,
		is_guard = true,
		allies_nearby = true,
	})
	expect_equal(plan.kind, reaction.kind.call_guards)

	plan = reaction.plan({})
	expect_equal(plan.kind, reaction.kind.ignore)
end)

test("guard plan engages, alerts and returns home", function()
	local plan = guard.plan({
		home_distance = 100,
		intruder_distance = 40,
		health = 80,
		leash_distance = 1024,
	})
	expect_equal(plan.state, guard.state.engage)
	expect_equal(plan.alert, 2)

	plan = guard.plan({
		home_distance = 100,
		intruder_distance = 200,
		health = 80,
	})
	expect_equal(plan.state, guard.state.alert)

	plan = guard.plan({
		home_distance = 2000,
		intruder_distance = 10,
		health = 80,
		leash_distance = 1024,
	})
	expect_equal(plan.state, guard.state.return_home)

	local alert = { level = 0 }
	local guards = {
		{ distance = 100, alert_level = 0 },
		{ distance = 500, alert_level = 0 },
	}
	guard.propagate_alert(alert, 42, 256, guards)
	expect_equal(alert.level, 2)
	expect_equal(alert.attacker_id, 42)
	expect_equal(guards[1].alert_level, 2)
	expect_equal(guards[2].alert_level, 0)
end)

test("lifecycle box fit mirrors the legacy spill rule", function()
	local box = { 10, 0, 0, 0 }
	local used = { 0, 0, 0, 0 }
	expect_true(lifecycle.fits_box(box, used, 0, 10))
	expect_false(lifecycle.fits_box(box, used, 0, 11))
	box = { 0, 0, 0, 0 }
	expect_false(lifecycle.fits_box(box, used, 1, 1))
	box = { 0, 5, 5, 0 }
	expect_true(lifecycle.fits_box(box, used, 1, 5))
	expect_false(lifecycle.fits_box(box, used, 3, 11))
end)

test("lifecycle pickup, drop and use plans validate atomically", function()
	local pickup = lifecycle.plan_pickup(
		{ 10, 0, 0, 0 },
		{ 2, 0, 0, 0 },
		0,
		3,
		{ count = 1, max = 10, slot = 0 }
	)
	expect_true(pickup.allowed)
	expect_equal(pickup.stack, 3)
	expect_equal(pickup.slot, 0)

	pickup = lifecycle.plan_pickup({ 2, 0, 0, 0 }, { 2, 0, 0, 0 }, 0, 1)
	expect_false(pickup.allowed)

	local drop = lifecycle.plan_drop(3, 2)
	expect_true(drop.allowed)
	expect_equal(drop.remaining, 1)
	drop = lifecycle.plan_drop(1, 2)
	expect_false(drop.allowed)
	expect_equal(drop.remaining, 1)

	local use = lifecycle.plan_use("fire", 0, 1, 20, 10)
	expect_true(use.allowed)
	expect_equal(use.effect, lifecycle.use_effect.fire)
	use = lifecycle.plan_use("fire", 2, 1, 20, 10)
	expect_false(use.allowed)
	expect_equal(use.reason, "cooldown")
	use = lifecycle.plan_use("heal", 0, 1, 5, 10)
	expect_false(use.allowed)
	expect_equal(use.reason, "energy")
	use = lifecycle.plan_use("reload", 0, 0, 20, 0)
	expect_false(use.allowed)
	expect_equal(use.reason, "empty")
end)

test("live command builder validates movement and reports unsupported hosts", function()
	local calls = {}
	local host = {
		move = function(actor_id, x, y)
			calls[#calls + 1] = { "move", actor_id, x, y }
			return true
		end,
		enter_town = function(actor_id, town)
			calls[#calls + 1] = { "enter_town", actor_id, town }
			return true
		end,
		travel = function(actor_id, world)
			calls[#calls + 1] = { "travel", actor_id, world }
			return true
		end,
	}
	local ok, err = commands.move(1, 100, 200, host)
	expect_true(ok, err)
	expect_equal(calls[1][1], "move")
	ok, err = commands.enter_town(1, "Podish", host)
	expect_true(ok, err)
	ok, err = commands.travel(1, "Glorx", host)
	expect_true(ok, err)
	expect_equal(#calls, 3)

	local supported, unsupported = commands.attach_device(1, "RUBBOX", 0, host)
	expect_nil(supported)
	expect_true(unsupported:find("not implemented") ~= nil, unsupported)

	expect_error(function()
		commands.move(-1, 0, 0, host)
	end, "actor range")
	expect_error(function()
		commands.move(1, 1000001, 0, host)
	end, "coordinate range")
	expect_error(function()
		commands.enter_town(1, "", host)
	end, "empty town")
	expect_error(function()
		commands.fire(1, 16, host)
	end, "slot range")
end)

test("legacy actint bridge converts defines and named events", function()
	local data = actint.from_defines({
		OPEN = 1,
		CLOSE = 2,
		OPEN_ALT = 1,
	})
	expect_equal(actint.lookup(data, "OPEN"), 1)
	expect_equal(actint.lookup(data, "CLOSE"), 2)
	expect_equal(#data.by_code[1], 2)

	local seen = nil
	local handled = actint.dispatch({
		open = function(payload)
			seen = payload
		end,
	}, "OPEN", "screen")
	expect_true(handled)
	expect_equal(seen, "screen")
	expect_false(actint.dispatch({}, "close"))
	expect_error(function()
		actint.dispatch({}, 1)
	end, "numeric event")

	local actions = actint.screen_actions({
		{ name = "start", action = "new_game", code = 1 },
		{ name = "exit", action = "quit" },
	})
	expect_equal(actions.start.action, "new_game")
	expect_equal(actions.exit.action, "quit")
	expect_error(function()
		actint.screen_actions({ { name = "bad", code = "1" } })
	end, "bad code")
end)
