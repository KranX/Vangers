#include "core/vanger_rules.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

const char *ActionName(vangers::core::VangerEventAction action) {
	using vangers::core::VangerEventAction;
	switch (action) {
	case VangerEventAction::None:
		return "none";
	case VangerEventAction::ThiefEscave:
		return "thief_escave";
	case VangerEventAction::ThiefShop:
		return "thief_shop";
	case VangerEventAction::GoFromEscave:
		return "go_from_escave";
	case VangerEventAction::GoFromSpot:
		return "go_from_spot";
	case VangerEventAction::GoCirt:
		return "go_cirt";
	case VangerEventAction::GoNewEscave:
		return "go_new_escave";
	case VangerEventAction::SpotArrival:
		return "spot_arrival";
	case VangerEventAction::EscaveArrival:
		return "escave_arrival";
	case VangerEventAction::AimArrival:
		return "aim_arrival";
	case VangerEventAction::Destroy:
		return "destroy";
	}
	return "?";
}

const char *StatusName(vangers::core::VangerEventStatus status) {
	using vangers::core::VangerEventStatus;
	switch (status) {
	case VangerEventStatus::Unchanged:
		return "unchanged";
	case VangerEventStatus::GoNewEscave:
		return "go_new_escave";
	case VangerEventStatus::SpotSleeping:
		return "spot_sleeping";
	case VangerEventStatus::Shopping:
		return "shopping";
	case VangerEventStatus::EscaveSleeping:
		return "escave_sleeping";
	case VangerEventStatus::PassageGap:
		return "passage_gap";
	case VangerEventStatus::GoNewWorld:
		return "go_new_world";
	}
	return "?";
}

const char *TimerName(vangers::core::VangerEventTimer timer) {
	using vangers::core::VangerEventTimer;
	switch (timer) {
	case VangerEventTimer::Unchanged:
		return "unchanged";
	case VangerEventTimer::Loc:
		return "loc";
	case VangerEventTimer::One:
		return "one";
	case VangerEventTimer::PassageGap:
		return "passage_gap";
	}
	return "?";
}

const char *EscaveActionName(vangers::core::BunchSlaveEscaveAction action) {
	using vangers::core::BunchSlaveEscaveAction;
	switch (action) {
	case BunchSlaveEscaveAction::None:
		return "none";
	case BunchSlaveEscaveAction::GoToGamer:
		return "go_to_gamer";
	case BunchSlaveEscaveAction::Wait:
		return "wait";
	case BunchSlaveEscaveAction::AddToGame:
		return "add_to_game";
	case BunchSlaveEscaveAction::GoFromEscave:
		return "go_from_escave";
	case BunchSlaveEscaveAction::GoCirt:
		return "go_cirt";
	}
	return "?";
}

const char *SpotActionName(vangers::core::BunchSlaveSpotAction action) {
	using vangers::core::BunchSlaveSpotAction;
	switch (action) {
	case BunchSlaveSpotAction::None:
		return "none";
	case BunchSlaveSpotAction::Wait:
		return "wait";
	case BunchSlaveSpotAction::AddToGame:
		return "add_to_game";
	case BunchSlaveSpotAction::GoFromSpot:
		return "go_from_spot";
	}
	return "?";
}

const char *CaravanEscaveName(vangers::core::CaravanEscaveAction action) {
	using vangers::core::CaravanEscaveAction;
	switch (action) {
	case CaravanEscaveAction::None:
		return "none";
	case CaravanEscaveAction::Wait:
		return "wait";
	case CaravanEscaveAction::AddToGame:
		return "add_to_game";
	case CaravanEscaveAction::Thief:
		return "thief";
	case CaravanEscaveAction::ThiefShop:
		return "thief_shop";
	case CaravanEscaveAction::GoFromEscave:
		return "go_from_escave";
	case CaravanEscaveAction::GoNewEscave:
		return "go_new_escave";
	}
	return "?";
}

const char *CaravanSpotName(vangers::core::CaravanSpotAction action) {
	using vangers::core::CaravanSpotAction;
	switch (action) {
	case CaravanSpotAction::None:
		return "none";
	case CaravanSpotAction::Wait:
		return "wait";
	case CaravanSpotAction::AddToGame:
		return "add_to_game";
	case CaravanSpotAction::ThiefFromSpot:
		return "thief_from_spot";
	case CaravanSpotAction::GoFromSpot:
		return "go_from_spot";
	}
	return "?";
}

const char *TabutaskSleepName(vangers::core::TabutaskSleepAction action) {
	using vangers::core::TabutaskSleepAction;
	switch (action) {
	case TabutaskSleepAction::None:
		return "none";
	case TabutaskSleepAction::GoFromSpot:
		return "go_from_spot";
	case TabutaskSleepAction::GoFromEscave:
		return "go_from_escave";
	case TabutaskSleepAction::GoNewEscave:
		return "go_new_escave";
	}
	return "?";
}

const char *SpotArrivalName(vangers::core::SpotArrivalAction action) {
	using vangers::core::SpotArrivalAction;
	switch (action) {
	case SpotArrivalAction::None:
		return "none";
	case SpotArrivalAction::FreeItems:
		return "free_items";
	case SpotArrivalAction::BringGoods:
		return "bring_goods";
	case SpotArrivalAction::Gamer:
		return "gamer";
	}
	return "?";
}

const char *KillerApproachName(vangers::core::KillerApproach approach) {
	using vangers::core::KillerApproach;
	switch (approach) {
	case KillerApproach::SameWorld:
		return "same_world";
	case KillerApproach::Route:
		return "route";
	case KillerApproach::Wait:
		return "wait";
	}
	return "?";
}

const char *EmuEventName(vangers::core::EmuOrderEvent event) {
	using vangers::core::EmuOrderEvent;
	switch (event) {
	case EmuOrderEvent::GoSpot:
		return "go_spot";
	case EmuOrderEvent::GoEscave:
		return "go_escave";
	case EmuOrderEvent::GoPassage:
		return "go_passage";
	case EmuOrderEvent::GoCorn:
		return "go_corn";
	case EmuOrderEvent::GoKill:
		return "go_kill";
	case EmuOrderEvent::GoCirt:
		return "go_cirt";
	case EmuOrderEvent::Other:
		return "other";
	}
	return "?";
}

const char *EmuArrivalName(vangers::core::EmuArrivalKind kind) {
	using vangers::core::EmuArrivalKind;
	switch (kind) {
	case EmuArrivalKind::None:
		return "none";
	case EmuArrivalKind::CirtAim:
		return "cirt_aim";
	case EmuArrivalKind::Spot:
		return "spot";
	case EmuArrivalKind::Escave:
		return "escave";
	case EmuArrivalKind::Passage:
		return "passage";
	case EmuArrivalKind::Corn:
		return "corn";
	case EmuArrivalKind::Kill:
		return "kill";
	case EmuArrivalKind::Invalid:
		return "invalid";
	}
	return "?";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("universe/vanger.lua", &error), "load vanger rules", error);
	Check(
		engine.LoadString(
			"function vanger_decide(event, gamer) "
			"local d = vangers.universe.vanger.event_decision(event, gamer); "
			"vanger_action = d.action; vanger_status = d.status; "
			"vanger_timer = d.timer; vanger_shift = d.shift_orders and 1 or 0 "
			"end "
			"function vanger_matches(action, status, timer, shift) "
			"return (vanger_action == action and vanger_status == status and "
			"vanger_timer == timer and vanger_shift == (shift and 1 or 0)) and 1 or 0 "
			"end "
			"function vanger_escave(killer, soon, soon_roll, now, out_roll) "
			"vanger_sleep_mode = vangers.universe.vanger.bunch_slave_escave("
			"killer, soon, soon_roll, now, out_roll) end "
			"function vanger_spot(soon, wait_roll, now) "
			"vanger_sleep_mode = vangers.universe.vanger.bunch_slave_spot("
			"soon, wait_roll, now) end "
			"function vanger_caravan_escave(thief, soon, now, thief_roll, shop_roll, "
			"out_roll) vanger_sleep_mode = vangers.universe.vanger.caravan_escave("
			"thief, soon, now, thief_roll, shop_roll, out_roll) end "
			"function vanger_caravan_spot(thief, soon, now, thief_roll) "
			"vanger_sleep_mode = vangers.universe.vanger.caravan_spot("
			"thief, soon, now, thief_roll) end "
			"function vanger_tabutask(at_spot, roll_zero) vanger_sleep_mode = "
			"vangers.universe.vanger.tabutask_sleep(at_spot, roll_zero) end "
			"function vanger_jump(color, unable, shape) "
			"local d = vangers.universe.vanger.jump_color(color, unable, shape) "
			"vanger_jump_reassign = d.reassign and 1 or 0 "
			"vanger_jump_color = d.color vanger_jump_shape = d.shape end "
			"function vanger_spot_arrival(shape, first_visit) "
			"local p = vangers.universe.vanger.spot_arrival(shape, first_visit) "
			"vanger_arrival_action = p.action "
			"vanger_arrival_bring = p.bring_goods and 1 or 0 "
			"vanger_arrival_free = p.free_items and 1 or 0 "
			"vanger_arrival_update = p.update_list_always and 1 or 0 "
			"vanger_arrival_roll_update = p.roll_update_list and 1 or 0 "
			"vanger_arrival_roll_move = p.roll_sell_move and 1 or 0 "
			"vanger_arrival_roll_treasure = p.roll_sell_treasure and 1 or 0 "
			"vanger_arrival_first = p.gamer_first_visit and 1 or 0 end "
			"function vanger_new_escave(shape) "
			"local p = vangers.universe.vanger.new_escave_plan(shape) "
			"vanger_escave_inventory = p.add_inventory and 1 or 0 "
			"vanger_escave_killer = p.try_killer and 1 or 0 "
			"vanger_escave_caravan = p.try_caravan_on_killer_failure and 1 or 0 end "
			"function vanger_killer_approach(same_world, target_main_world) "
			"vanger_approach = vangers.universe.vanger.killer_approach("
			"same_world, target_main_world) end "
			"function vanger_respawn(roll3, u0, u1, u2) "
			"vanger_respawn_index = vangers.universe.vanger.respawn_world("
			"roll3, {u0, u1, u2}) end "
			"function vanger_emu_step(x, y, tx, ty, speed, rolls, expected_log) "
			"vanger_roll_log = '' local index = 0 "
			"local p = vangers.universe.vanger.emu_step(x, y, tx, ty, speed, "
			"function(n) index = index + 1 "
			"vanger_roll_log = vanger_roll_log .. tostring(n) .. ',' "
			"return rolls[index] or 0 end) "
			"vanger_emu_x = p.x vanger_emu_y = p.y "
			"vanger_roll_ok = (vanger_roll_log == expected_log) and 1 or 0 end "
			"function vanger_emu_arrival(x, y, tx, ty, event, speed_max, cirt_radius) "
			"local a = vangers.universe.vanger.emu_arrival("
			"x, y, tx, ty, event, speed_max, cirt_radius) "
			"vanger_arrival_kind = a.kind vanger_arrival_x = a.x "
			"vanger_arrival_y = a.y end "
			"function vanger_kill_static(dominance, gamer_kill) "
			"local r = vangers.universe.vanger.kill_static(dominance, gamer_kill) "
			"vanger_dominance = r.dominance vanger_delta = r.delta "
			"vanger_kill_count = r.gamer_kill end "
			"function vanger_start_race(is_race, started, has_weezyk, goods_is_weezyk) "
			"local p = vangers.universe.vanger.start_race_plan("
			"is_race, started, has_weezyk, goods_is_weezyk) "
			"vanger_race_start = p.set_start and 1 or 0 "
			"vanger_race_goods = p.set_goods_one and 1 or 0 end; "
			"function vanger_jump_target(passage_locked, world_locked) "
			"vanger_jump_ok = vangers.universe.vanger.can_enter_jump_target("
			"passage_locked, world_locked) and 1 or 0 end; "
			"function vanger_world_visit(visit_before, dominance) "
			"local p = vangers.universe.vanger.plan_world_visit("
			"visit_before, dominance) "
			"vanger_visit_after = p.visit_after "
			"vanger_visit_first = p.first_visit and 1 or 0 "
			"vanger_visit_show = p.show_dominance and 1 or 0 "
			"vanger_visit_dominance = p.dominance_after end; "
			"function vanger_jump_cycle(has_escaves, stage, unable) "
			"local p = vangers.universe.vanger.plan_jump_cycle("
			"has_escaves, stage, unable) "
			"vanger_cycle = p.cycle "
			"vanger_cycle_unable = p.world_unable and 1 or 0 end; "
			"function vanger_jump_speed(is_thief) vanger_jump_speed_ok = "
			"vangers.universe.vanger.jump_rolls_speed(is_thief) and 1 or 0 end; "
			"function vanger_escave_exit(has_name, spot, escave) "
			"vanger_exit_destination = vangers.universe.vanger.plan_escave_exit("
			"has_name, spot, escave) end; "
			"function vanger_spot_exit(has_name, spot, escave) "
			"vanger_exit_destination = vangers.universe.vanger.plan_spot_exit("
			"has_name, spot, escave) end; "
			"function vanger_exit_buys(has_trade, is_thief) vanger_exit_buys_ok = "
			"vangers.universe.vanger.exit_buys_trade_item("
			"has_trade, is_thief) and 1 or 0 end; "
			"function vanger_emu(emu_shape, active, free, roll) "
			"vanger_emu_action = vangers.universe.vanger.plan_emu_quant("
			"emu_shape, active, free, roll) end; "
			"function vanger_shift(gamer, network) vanger_shift_ok = "
			"vangers.universe.vanger.can_shift_orders(gamer, network) and 1 or 0 end; "
			"function vanger_goods(same) vanger_goods_ok = "
			"vangers.universe.vanger.should_refresh_shop_goods(same) and 1 or 0 end; "
			"function vanger_hunter(escave, world) vanger_hunter_ok = "
			"vangers.universe.vanger.can_offer_real_hunter(escave, world) "
			"and 1 or 0 end; "
			"function vanger_respawn_plan(bios, speed) "
			"local p = vangers.universe.vanger.plan_respawn(bios, speed) "
			"vanger_respawn_rating = p.rating vanger_respawn_status = p.status "
			"vanger_respawn_shape = p.shape vanger_respawn_bios = p.bios_max "
			"vanger_respawn_base = p.speed_base vanger_respawn_range = p.speed_range "
			"vanger_respawn_clear = p.clear_inventory and 1 or 0 "
			"vanger_respawn_orders = p.reset_orders and 1 or 0 end; "
			"function vanger_kill(how) vanger_kill_ok = "
			"vangers.universe.vanger.destroy_counts_as_kill(how) and 1 or 0 end; "
			"function vanger_killer_prep(bunch, now, sleeping, mech) "
			"local p = vangers.universe.vanger.plan_killer_preparation("
			"bunch, now, sleeping, mech) "
			"vanger_killer_eligible = p.eligible and 1 or 0 "
			"vanger_killer_activate = p.activate and 1 or 0 end",
			"vanger wrapper",
			&error
		),
		"define vanger wrapper",
		error
	);

	for (int event_code = 1; event_code <= 19; ++event_code) {
		for (bool gamer : {false, true}) {
			const core::VangerEventDecision expected = core::DecideVangerEvent(
				static_cast<core::VangerEvent>(event_code),
				gamer
			);
			const std::string call = "vanger_decide(" + std::to_string(event_code) + ", " +
				(gamer ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger decision", &error)) {
				Check(false, "call " + call, error);
				continue;
			}

			const std::string expression = "vanger_matches('" + std::string(ActionName(expected.action)) +
				"', '" + StatusName(expected.status) + "', '" + TimerName(expected.timer) + "', " +
				(expected.shift_orders ? "true" : "false") + ")";
			double actual = 0;
			if (!Eval(engine, expression, &actual, &error)) {
				continue;
			}
			Check(
				actual == 1.0,
				"vanger event shadow " + call,
				"action=" + std::string(ActionName(expected.action)) +
					" status=" + StatusName(expected.status) +
					" timer=" + TimerName(expected.timer)
			);
		}
	}

	for (int mask = 0; mask < 32; ++mask) {
		const bool killer = (mask & 1) != 0;
		const bool soon = (mask & 2) != 0;
		const bool soon_roll = (mask & 4) != 0;
		const bool now = (mask & 8) != 0;
		const bool out_roll = (mask & 16) != 0;
		const core::BunchSlaveEscaveAction expected =
			core::DecideBunchSlaveEscave(killer, soon, soon_roll, now, out_roll);
		const std::string call = "vanger_escave(" +
			std::string(killer ? "true" : "false") + ", " +
			(soon ? "true" : "false") + ", " + (soon_roll ? "true" : "false") +
			", " + (now ? "true" : "false") + ", " +
			(out_roll ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger escave", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(
				engine,
				"(vanger_sleep_mode == '" + std::string(EscaveActionName(expected)) +
					"' and 1 or 0)",
				&actual,
				&error
			)) {
			continue;
		}
		Check(actual == 1.0, "bunch slave escave shadow " + call);
	}

	for (int mask = 0; mask < 8; ++mask) {
		const bool soon = (mask & 1) != 0;
		const bool wait_roll = (mask & 2) != 0;
		const bool now = (mask & 4) != 0;
		const core::BunchSlaveSpotAction expected =
			core::DecideBunchSlaveSpot(soon, wait_roll, now);
		const std::string call = "vanger_spot(" +
			std::string(soon ? "true" : "false") + ", " +
			(wait_roll ? "true" : "false") + ", " + (now ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger spot", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(
				engine,
				"(vanger_sleep_mode == '" + std::string(SpotActionName(expected)) +
					"' and 1 or 0)",
				&actual,
				&error
			)) {
			continue;
		}
		Check(actual == 1.0, "bunch slave spot shadow " + call);
	}

	for (int mask = 0; mask < 64; ++mask) {
		const bool thief = (mask & 1) != 0;
		const bool soon = (mask & 2) != 0;
		const bool now = (mask & 4) != 0;
		const bool thief_roll = (mask & 8) != 0;
		const bool shop_roll = (mask & 16) != 0;
		const bool out_roll = (mask & 32) != 0;
		const core::CaravanEscaveAction expected = core::DecideCaravanEscave(
			thief,
			soon,
			now,
			thief_roll,
			shop_roll,
			out_roll
		);
		const std::string call = "vanger_caravan_escave(" +
			std::string(thief ? "true" : "false") + ", " +
			(soon ? "true" : "false") + ", " + (now ? "true" : "false") + ", " +
			(thief_roll ? "true" : "false") + ", " +
			(shop_roll ? "true" : "false") + ", " +
			(out_roll ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger caravan escave", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(
				engine,
				"(vanger_sleep_mode == '" + std::string(CaravanEscaveName(expected)) +
					"' and 1 or 0)",
				&actual,
				&error
			)) {
			continue;
		}
		Check(actual == 1.0, "caravan escave shadow " + call);
	}

	for (int mask = 0; mask < 16; ++mask) {
		const bool thief = (mask & 1) != 0;
		const bool soon = (mask & 2) != 0;
		const bool now = (mask & 4) != 0;
		const bool thief_roll = (mask & 8) != 0;
		const core::CaravanSpotAction expected =
			core::DecideCaravanSpot(thief, soon, now, thief_roll);
		const std::string call = "vanger_caravan_spot(" +
			std::string(thief ? "true" : "false") + ", " +
			(soon ? "true" : "false") + ", " + (now ? "true" : "false") + ", " +
			(thief_roll ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger caravan spot", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(
				engine,
				"(vanger_sleep_mode == '" + std::string(CaravanSpotName(expected)) +
					"' and 1 or 0)",
				&actual,
				&error
			)) {
			continue;
		}
		Check(actual == 1.0, "caravan spot shadow " + call);
	}

	for (bool at_spot : {false, true}) {
		for (bool roll_zero : {false, true}) {
			const core::TabutaskSleepAction expected =
				core::DecideTabutaskSleep(at_spot, roll_zero);
			const std::string call = "vanger_tabutask(" +
				std::string(at_spot ? "true" : "false") + ", " +
				(roll_zero ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger tabutask", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(
					engine,
					"(vanger_sleep_mode == '" + std::string(TabutaskSleepName(expected)) +
						"' and 1 or 0)",
					&actual,
					&error
				)) {
				continue;
			}
			Check(actual == 1.0, "tabutask sleep shadow " + call);
		}
	}

	for (int color = -1; color <= 4; ++color) {
		for (bool unable : {false, true}) {
			for (int shape = 0; shape <= 11; ++shape) {
				const core::JumpColorDecision expected =
					core::DecideJumpColor(color, unable, shape);
				const std::string call = "vanger_jump(" + std::to_string(color) + ", " +
					(unable ? "true" : "false") + ", " + std::to_string(shape) + ")";
				if (!engine.LoadString(call, "vanger jump", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual_reassign = 0;
				double actual_color = 0;
				double actual_shape = 0;
				if (!Eval(engine, "vanger_jump_reassign", &actual_reassign, &error) ||
					!Eval(engine, "vanger_jump_color", &actual_color, &error) ||
					!Eval(engine, "vanger_jump_shape", &actual_shape, &error)) {
					continue;
				}
				Check(
					(actual_reassign != 0.0) == expected.reassign &&
						actual_color == expected.color && actual_shape == expected.shape,
					"jump color shadow " + call
				);
			}
		}
	}

	for (int shape = -1; shape <= 11; ++shape) {
		for (bool first_visit : {false, true}) {
			const core::SpotArrivalPlan expected =
				core::PlanSpotArrival(shape, first_visit);
			const std::string call = "vanger_spot_arrival(" + std::to_string(shape) +
				", " + (first_visit ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger spot arrival", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double bring = 0;
			double free_items = 0;
			double update = 0;
			double roll_update = 0;
			double roll_move = 0;
			double roll_treasure = 0;
			double first = 0;
			if (!Eval(engine, "vanger_arrival_bring", &bring, &error) ||
				!Eval(engine, "vanger_arrival_free", &free_items, &error) ||
				!Eval(engine, "vanger_arrival_update", &update, &error) ||
				!Eval(engine, "vanger_arrival_roll_update", &roll_update, &error) ||
				!Eval(engine, "vanger_arrival_roll_move", &roll_move, &error) ||
				!Eval(engine, "vanger_arrival_roll_treasure", &roll_treasure, &error) ||
				!Eval(engine, "vanger_arrival_first", &first, &error)) {
				continue;
			}
			double action = 0;
			if (!Eval(
					engine,
					"(vanger_arrival_action == '" +
						std::string(SpotArrivalName(expected.action)) + "' and 1 or 0)",
					&action,
					&error
				)) {
				continue;
			}
			Check(
				action == 1.0 &&
					(bring != 0.0) == expected.bring_goods &&
					(free_items != 0.0) == expected.free_items &&
					(update != 0.0) == expected.update_list_always &&
					(roll_update != 0.0) == expected.roll_update_list &&
					(roll_move != 0.0) == expected.roll_sell_move &&
					(roll_treasure != 0.0) == expected.roll_sell_treasure &&
					(first != 0.0) == expected.gamer_first_visit,
				"spot arrival shadow " + call
			);
		}
	}

	for (int shape = -1; shape <= 11; ++shape) {
		const core::NewEscavePlan expected = core::PlanNewEscave(shape);
		const std::string call = "vanger_new_escave(" + std::to_string(shape) + ")";
		if (!engine.LoadString(call, "vanger new escave", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double inventory = 0;
		double killer = 0;
		double caravan = 0;
		if (!Eval(engine, "vanger_escave_inventory", &inventory, &error) ||
			!Eval(engine, "vanger_escave_killer", &killer, &error) ||
			!Eval(engine, "vanger_escave_caravan", &caravan, &error)) {
			continue;
		}
		Check(
			(inventory != 0.0) == expected.add_inventory &&
				(killer != 0.0) == expected.try_killer &&
				(caravan != 0.0) == expected.try_caravan_on_killer_failure,
			"new escave shadow " + call
		);
	}

	for (bool same_world : {false, true}) {
		for (bool main_world : {false, true}) {
			const core::KillerApproach expected =
				core::DecideKillerApproach(same_world, main_world);
			const std::string call = "vanger_killer_approach(" +
				std::string(same_world ? "true" : "false") + ", " +
				(main_world ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger killer approach", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(
					engine,
					"(vanger_approach == '" +
						std::string(KillerApproachName(expected)) + "' and 1 or 0)",
					&actual,
					&error
				)) {
				continue;
			}
			Check(actual == 1.0, "killer approach shadow " + call);
		}
	}

	for (int roll3 = 0; roll3 <= 2; ++roll3) {
		for (int mask = 0; mask < 8; ++mask) {
			const bool u0 = (mask & 1) != 0;
			const bool u1 = (mask & 2) != 0;
			const bool u2 = (mask & 4) != 0;
			const int expected = core::ChooseRespawnWorld(roll3, u0, u1, u2);
			const std::string call = "vanger_respawn(" + std::to_string(roll3) + ", " +
				(u0 ? "true" : "false") + ", " + (u1 ? "true" : "false") + ", " +
				(u2 ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger respawn", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "vanger_respawn_index", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"respawn world shadow " + call,
				std::to_string(static_cast<int>(actual)) + " != " +
					std::to_string(expected)
			);
		}
	}

	const int emu_rolls[2] = {1, 3};
	for (int x = -2; x <= 2; ++x) {
		for (int y = -2; y <= 2; ++y) {
			for (int target_x = -2; target_x <= 2; ++target_x) {
				for (int target_y = -2; target_y <= 2; ++target_y) {
					for (int speed = 1; speed <= 3; ++speed) {
						std::string log;
						int roll_index = 0;
						const core::EmuPosition expected = core::AdvanceEmuStep(
							x,
							y,
							target_x,
							target_y,
							speed,
							[&log, &roll_index, &emu_rolls](int n) {
								log += std::to_string(n) + ",";
								const int value =
									roll_index < 2 ? emu_rolls[roll_index] : 0;
								++roll_index;
								return value;
							}
						);
						const std::string call = "vanger_emu_step(" + std::to_string(x) +
							", " + std::to_string(y) + ", " + std::to_string(target_x) +
							", " + std::to_string(target_y) + ", " + std::to_string(speed) +
							", {1,3}, \"" + log + "\")";
						if (!engine.LoadString(call, "vanger emu step", &error)) {
							Check(false, "call " + call, error);
							continue;
						}
						double actual_x = 0;
						double actual_y = 0;
						double roll_ok = 0;
						if (!Eval(engine, "vanger_emu_x", &actual_x, &error) ||
							!Eval(engine, "vanger_emu_y", &actual_y, &error) ||
							!Eval(engine, "vanger_roll_ok", &roll_ok, &error)) {
							continue;
						}
						Check(
							actual_x == expected.x && actual_y == expected.y &&
								roll_ok != 0.0,
							"emu step shadow " + call,
							std::to_string(static_cast<int>(actual_x)) + "," +
								std::to_string(static_cast<int>(actual_y)) + " != " +
								std::to_string(expected.x) + "," +
								std::to_string(expected.y)
						);
					}
				}
			}
		}
	}

	const core::EmuOrderEvent emu_events[] = {
		core::EmuOrderEvent::GoSpot,
		core::EmuOrderEvent::GoEscave,
		core::EmuOrderEvent::GoPassage,
		core::EmuOrderEvent::GoCorn,
		core::EmuOrderEvent::GoKill,
		core::EmuOrderEvent::GoCirt,
		core::EmuOrderEvent::Other,
	};
	for (int x = -1; x <= 1; ++x) {
		for (int y = -1; y <= 1; ++y) {
			for (int target_x = -1; target_x <= 1; ++target_x) {
				for (int target_y = -1; target_y <= 1; ++target_y) {
					for (core::EmuOrderEvent event : emu_events) {
						for (int speed_max = 1; speed_max <= 2; ++speed_max) {
							for (int cirt_radius : {4, 6}) {
								const core::EmuArrival expected = core::CheckEmuArrival(
									x,
									y,
									target_x,
									target_y,
									event,
									speed_max,
									cirt_radius
								);
								const std::string call = "vanger_emu_arrival(" +
									std::to_string(x) + ", " + std::to_string(y) + ", " +
									std::to_string(target_x) + ", " +
									std::to_string(target_y) + ", '" +
									std::string(EmuEventName(event)) + "', " +
									std::to_string(speed_max) + ", " +
									std::to_string(cirt_radius) + ")";
								if (!engine.LoadString(call, "vanger emu arrival", &error)) {
									Check(false, "call " + call, error);
									continue;
								}
								double kind = 0;
								double actual_x = 0;
								double actual_y = 0;
								if (!Eval(
										engine,
										"(vanger_arrival_kind == '" +
											std::string(EmuArrivalName(expected.kind)) +
											"' and 1 or 0)",
										&kind,
										&error
									) ||
									!Eval(engine, "vanger_arrival_x", &actual_x, &error) ||
									!Eval(engine, "vanger_arrival_y", &actual_y, &error)) {
									continue;
								}
								Check(
									kind == 1.0 && actual_x == expected.x &&
										actual_y == expected.y,
									"emu arrival shadow " + call
								);
							}
						}
					}
				}
			}
		}
	}

	for (int dominance : {0, 50, 95, 99, 100, 120}) {
		for (int gamer_kill = 0; gamer_kill <= 7; ++gamer_kill) {
			const core::KillStaticResult expected =
				core::ApplyKillStatic(dominance, gamer_kill);
			const std::string call = "vanger_kill_static(" + std::to_string(dominance) +
				", " + std::to_string(gamer_kill) + ")";
			if (!engine.LoadString(call, "vanger kill static", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual_dominance = 0;
			double actual_delta = 0;
			double actual_kill = 0;
			if (!Eval(engine, "vanger_dominance", &actual_dominance, &error) ||
				!Eval(engine, "vanger_delta", &actual_delta, &error) ||
				!Eval(engine, "vanger_kill_count", &actual_kill, &error)) {
				continue;
			}
			Check(
				actual_dominance == expected.dominance && actual_delta == expected.delta &&
					actual_kill == expected.gamer_kill,
				"kill static shadow " + call
			);
		}
	}

	for (int mask = 0; mask < 16; ++mask) {
		const bool is_race = (mask & 1) != 0;
		const bool started = (mask & 2) != 0;
		const bool has_weezyk = (mask & 4) != 0;
		const bool goods_is_weezyk = (mask & 8) != 0;
		const core::StartRacePlan expected =
			core::PlanStartRace(is_race, started, has_weezyk, goods_is_weezyk);
		const std::string call = "vanger_start_race(" +
			std::string(is_race ? "true" : "false") + ", " +
			(started ? "true" : "false") + ", " + (has_weezyk ? "true" : "false") +
			", " + (goods_is_weezyk ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger start race", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double set_start = 0;
		double set_goods = 0;
		if (!Eval(engine, "vanger_race_start", &set_start, &error) ||
			!Eval(engine, "vanger_race_goods", &set_goods, &error)) {
			continue;
		}
		Check(
			(set_start != 0.0) == expected.set_start &&
				(set_goods != 0.0) == expected.set_goods_one,
			"start race shadow " + call
		);
	}

	for (int passage = 0; passage < 2; ++passage) {
		for (int world = 0; world < 2; ++world) {
			const bool expected =
				core::CanEnterJumpTarget(passage != 0, world != 0);
			const std::string call = "vanger_jump_target(" +
				std::string(passage ? "true" : "false") + ", " +
				(std::string(world ? "true" : "false")) + ")";
			if (!engine.LoadString(call, "vanger jump target", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "vanger_jump_ok", &actual, &error)) {
				continue;
			}
			Check((actual != 0.0) == expected, "jump target shadow " + call);
		}
	}

	for (int visit_before = -2; visit_before <= 2; ++visit_before) {
		for (int dominance : {-5, 0, 90, 95, 100, 105}) {
			const core::WorldVisitPlan expected =
				core::PlanWorldVisit(visit_before, dominance);
			const std::string call = "vanger_world_visit(" +
				std::to_string(visit_before) + ", " + std::to_string(dominance) + ")";
			if (!engine.LoadString(call, "vanger world visit", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double after = 0;
			double first = 0;
			double show = 0;
			double dominance_after = 0;
			if (!Eval(engine, "vanger_visit_after", &after, &error) ||
				!Eval(engine, "vanger_visit_first", &first, &error) ||
				!Eval(engine, "vanger_visit_show", &show, &error) ||
				!Eval(engine, "vanger_visit_dominance", &dominance_after, &error)) {
				continue;
			}
			Check(
				after == expected.visit_after &&
					(first != 0.0) == expected.first_visit &&
					(show != 0.0) == expected.show_dominance &&
					dominance_after == expected.dominance_after,
				"world visit shadow " + call
			);
		}
	}

	for (int has_escaves = 0; has_escaves < 2; ++has_escaves) {
		for (int stage : {-1, 0, 2}) {
			for (int unable = 0; unable < 2; ++unable) {
				const core::JumpCyclePlan expected = core::PlanJumpCycle(
					has_escaves != 0,
					stage,
					unable != 0
				);
				const std::string call = "vanger_jump_cycle(" +
					std::string(has_escaves ? "true" : "false") + ", " +
					std::to_string(stage) + ", " +
					std::string(unable ? "true" : "false") + ")";
				if (!engine.LoadString(call, "vanger jump cycle", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double cycle = 0;
				double unable_flag = 0;
				if (!Eval(engine, "vanger_cycle", &cycle, &error) ||
					!Eval(engine, "vanger_cycle_unable", &unable_flag, &error)) {
					continue;
				}
				Check(
					cycle == expected.cycle &&
						(unable_flag != 0.0) == expected.world_unable,
					"jump cycle shadow " + call
				);
			}
		}
	}

	for (int thief = 0; thief < 2; ++thief) {
		const bool expected = core::JumpRollsSpeed(thief != 0);
		const std::string call =
			"vanger_jump_speed(" + std::string(thief ? "true" : "false") + ")";
		if (!engine.LoadString(call, "vanger jump speed", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "vanger_jump_speed_ok", &actual, &error)) {
			continue;
		}
		Check((actual != 0.0) == expected, "jump speed shadow " + call);
	}

	const auto exit_name = [](core::ExitDestination destination) {
		switch (destination) {
		case core::ExitDestination::None:
			return "none";
		case core::ExitDestination::RandomSpot:
			return "random_spot";
		case core::ExitDestination::Spot:
			return "spot";
		case core::ExitDestination::Escave:
			return "escave";
		}
		return "?";
	};
	for (int has_name = 0; has_name < 2; ++has_name) {
		for (int spot = 0; spot < 2; ++spot) {
			for (int escave = 0; escave < 2; ++escave) {
				const auto expected_escave = core::PlanEscaveExit(
					has_name != 0,
					spot != 0,
					escave != 0
				);
				const std::string args = "(" +
					std::string(has_name ? "true" : "false") + ", " +
					std::string(spot ? "true" : "false") + ", " +
					std::string(escave ? "true" : "false") + ")";
				if (!engine.LoadString(
						"vanger_escave_exit" + args,
						"vanger escave exit",
						&error
					)) {
					Check(false, "escave exit call " + args, error);
					continue;
				}
				double ok = 0;
				if (!Eval(
						engine,
						"(vanger_exit_destination == '" +
							std::string(exit_name(expected_escave)) + "' and 1 or 0)",
						&ok,
						&error
					)) {
					continue;
				}
				Check(ok == 1.0, "escave exit shadow " + args);

				const auto expected_spot =
					core::PlanSpotExit(has_name != 0, spot != 0, escave != 0);
				if (!engine.LoadString(
						"vanger_spot_exit" + args,
						"vanger spot exit",
						&error
					)) {
					Check(false, "spot exit call " + args, error);
					continue;
				}
				if (!Eval(
						engine,
						"(vanger_exit_destination == '" +
							std::string(exit_name(expected_spot)) + "' and 1 or 0)",
						&ok,
						&error
					)) {
					continue;
				}
				Check(ok == 1.0, "spot exit shadow " + args);
			}
		}
	}

	for (int has_trade = 0; has_trade < 2; ++has_trade) {
		for (int thief = 0; thief < 2; ++thief) {
			const bool expected =
				core::ExitBuysTradeItem(has_trade != 0, thief != 0);
			const std::string call = "vanger_exit_buys(" +
				std::string(has_trade ? "true" : "false") + ", " +
				std::string(thief ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger exit buys", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "vanger_exit_buys_ok", &actual, &error)) {
				continue;
			}
			Check((actual != 0.0) == expected, "exit buys shadow " + call);
		}
	}

	for (int emu_shape = 0; emu_shape < 2; ++emu_shape) {
		for (int active = 0; active < 2; ++active) {
			for (int free = 0; free < 2; ++free) {
				for (int roll = 0; roll < 2; ++roll) {
					const core::EmuQuantAction expected = core::PlanEmuQuant(
						emu_shape != 0,
						active != 0,
						free != 0,
						roll != 0
					);
					const std::string call = "vanger_emu(" +
						std::string(emu_shape ? "true" : "false") + ", " +
						std::string(active ? "true" : "false") + ", " +
						std::string(free ? "true" : "false") + ", " +
						std::string(roll ? "true" : "false") + ")";
					if (!engine.LoadString(call, "vanger emu", &error)) {
						Check(false, "call " + call, error);
						continue;
					}
					double ok = 0;
					if (!Eval(
							engine,
							"(vanger_emu_action == '" +
								std::string(
									expected == core::EmuQuantAction::Step
										? "step"
										: "none"
								) +
								"' and 1 or 0)",
							&ok,
							&error
						)) {
						continue;
					}
					Check(ok == 1.0, "emu quant shadow " + call);
				}
			}
		}
	}

	for (int gamer = 0; gamer < 2; ++gamer) {
		for (int network = 0; network < 2; ++network) {
			const bool expected = core::CanShiftVangerOrders(gamer != 0, network != 0);
			const std::string call = "vanger_shift(" +
				std::string(gamer ? "true" : "false") + ", " +
				std::string(network ? "true" : "false") + ")";
			if (engine.LoadString(call, "vanger shift", &error)) {
				double actual = 0;
				if (Eval(engine, "vanger_shift_ok", &actual, &error)) {
					Check((actual != 0.0) == expected, "shift orders shadow " + call);
				}
			}
		}
	}

	for (int same = 0; same < 2; ++same) {
		const bool expected = core::ShouldRefreshShopGoods(same != 0);
		const std::string call =
			"vanger_goods(" + std::string(same ? "true" : "false") + ")";
		if (engine.LoadString(call, "vanger goods", &error)) {
			double actual = 0;
			if (Eval(engine, "vanger_goods_ok", &actual, &error)) {
				Check((actual != 0.0) == expected, "shop goods refresh shadow " + call);
			}
		}
	}

	for (int escave = 0; escave < 2; ++escave) {
		for (int world = 0; world < 2; ++world) {
			const bool expected = core::CanOfferRealHunter(escave != 0, world != 0);
			const std::string call = "vanger_hunter(" +
				std::string(escave ? "true" : "false") + ", " +
				std::string(world ? "true" : "false") + ")";
			if (engine.LoadString(call, "vanger hunter", &error)) {
				double actual = 0;
				if (Eval(engine, "vanger_hunter_ok", &actual, &error)) {
					Check((actual != 0.0) == expected, "real hunter shadow " + call);
				}
			}
		}
	}

	for (int bios : {1, 5}) {
		for (int speed : {1, 20}) {
			const core::VangerRespawnPlan expected =
				core::PlanVangerRespawn(bios, speed);
			const std::string call = "vanger_respawn_plan(" + std::to_string(bios) +
				", " + std::to_string(speed) + ")";
			if (!engine.LoadString(call, "vanger respawn", &error)) {
				continue;
			}
			double rating = 0;
			double status = 0;
			double shape = 0;
			double bios_max = 0;
			double speed_base = 0;
			double speed_range = 0;
			double clear = 0;
			double orders = 0;
			if (!Eval(engine, "vanger_respawn_rating", &rating, &error) ||
				!Eval(engine, "vanger_respawn_status", &status, &error) ||
				!Eval(engine, "vanger_respawn_shape", &shape, &error) ||
				!Eval(engine, "vanger_respawn_bios", &bios_max, &error) ||
				!Eval(engine, "vanger_respawn_base", &speed_base, &error) ||
				!Eval(engine, "vanger_respawn_range", &speed_range, &error) ||
				!Eval(engine, "vanger_respawn_clear", &clear, &error) ||
				!Eval(engine, "vanger_respawn_orders", &orders, &error)) {
				continue;
			}
			Check(
				rating == expected.rating && status == expected.status &&
					shape == expected.shape && bios_max == expected.bios_max &&
					speed_base == expected.speed_base &&
					speed_range == expected.speed_range &&
					(clear != 0.0) == expected.clear_inventory &&
					(orders != 0.0) == expected.reset_orders,
				"respawn plan shadow " + call
			);
		}
	}

	for (int how : {-1, 0, 1, 5}) {
		const bool expected = core::DestroyCountsAsKill(how);
		const std::string call = "vanger_kill(" + std::to_string(how) + ")";
		if (!engine.LoadString(call, "vanger kill", &error)) {
			continue;
		}
		double actual = 0;
		if (Eval(engine, "vanger_kill_ok", &actual, &error)) {
			Check((actual != 0.0) == expected, "destroy kill shadow " + call);
		}
	}

	for (int bunch = 0; bunch < 2; ++bunch) {
		for (int now : {0, 1, 2}) {
			for (int sleeping = 0; sleeping < 2; ++sleeping) {
				for (int mech = 0; mech < 2; ++mech) {
					const core::KillerPreparationPlan expected =
						core::PlanKillerPreparation(
							bunch != 0,
							now,
							sleeping != 0,
							mech != 0
						);
					const std::string call = "vanger_killer_prep(" +
						std::string(bunch ? "true" : "false") + ", " +
						std::to_string(now) + ", " +
						std::string(sleeping ? "true" : "false") + ", " +
						std::string(mech ? "true" : "false") + ")";
					if (!engine.LoadString(call, "vanger killer prep", &error)) {
						continue;
					}
					double eligible = 0;
					double activate = 0;
					if (!Eval(engine, "vanger_killer_eligible", &eligible, &error) ||
						!Eval(engine, "vanger_killer_activate", &activate, &error)) {
						continue;
					}
					Check(
						(eligible != 0.0) == expected.eligible &&
							(activate != 0.0) == expected.activate,
						"killer preparation shadow " + call
					);
				}
			}
		}
	}

	Check(
		engine.LoadString(
			"function vanger_farmer_seed(seed, no_farmers, world_seed, max_seed, "
			"previous, progress) local p = "
			"vangers.universe.vanger.plan_farmer_seed("
			"seed, no_farmers, world_seed, max_seed, previous, progress) "
			"vanger_seed = p.seed vanger_stop = p.stop_harvest and 1 or 0 end; "
			"function vanger_spot_departure(has_mech, locked, world) local p = "
			"vangers.universe.vanger.plan_spot_departure("
			"has_mech, locked, world) vanger_missing = p.missing_mech and 1 or 0 "
			"vanger_leave = p.can_leave and 1 or 0 end; "
			"function vanger_terrain(world, seven) vanger_stop = "
			"vangers.universe.vanger.should_scan_terrain_barrels("
			"world, seven) and 1 or 0 end",
			"vanger farmer seed wrapper",
			&error
		),
		"define farmer seed wrapper",
		error
	);

	for (int seed_sum : {0, 3, 5}) {
		for (int no_farmers = 0; no_farmers < 2; ++no_farmers) {
			for (int world_seed : {0, 4, 5}) {
				for (int previous : {0, 4, 5}) {
					for (int progress = 0; progress < 2; ++progress) {
						const core::FarmerSeedPlan expected = core::PlanFarmerSeed(
							seed_sum,
							no_farmers != 0,
							world_seed,
							5,
							previous,
							progress != 0
						);
						const std::string call = "vanger_farmer_seed(" +
							std::to_string(seed_sum) + ", " +
							std::string(no_farmers ? "true" : "false") + ", " +
							std::to_string(world_seed) + ", 5, " +
							std::to_string(previous) + ", " +
							std::string(progress ? "true" : "false") + ")";
						if (!engine.LoadString(call, "vanger farmer seed", &error)) {
							continue;
						}
						double actual_seed = 0;
						double stop = 0;
						if (!Eval(engine, "vanger_seed", &actual_seed, &error) ||
							!Eval(engine, "vanger_stop", &stop, &error)) {
							continue;
						}
						Check(
							actual_seed == expected.seed &&
								(stop != 0.0) == expected.stop_harvest,
							"farmer seed shadow " + call
						);
					}
				}
			}
		}
	}

	for (int has_mech = 0; has_mech < 2; ++has_mech) {
		for (int locked = 0; locked < 2; ++locked) {
			for (int world = 0; world < 2; ++world) {
				const core::SpotDeparturePlan expected =
					core::PlanSpotDeparture(
						has_mech != 0,
						locked != 0,
						world != 0
					);
				const std::string call = "vanger_spot_departure(" +
					std::string(has_mech ? "true" : "false") + ", " +
					std::string(locked ? "true" : "false") + ", " +
					std::string(world ? "true" : "false") + ")";
				if (!engine.LoadString(call, "vanger spot departure", &error)) {
					continue;
				}
				double missing = 0;
				double leave = 0;
				if (!Eval(engine, "vanger_missing", &missing, &error) ||
					!Eval(engine, "vanger_leave", &leave, &error)) {
					continue;
				}
				Check(
					(missing != 0.0) == expected.missing_mech &&
						(leave != 0.0) == expected.can_leave,
					"spot departure shadow " + call
				);
			}
		}
	}

	for (int world : {0, 1, 2, 3}) {
		for (int seven = 0; seven < 2; ++seven) {
			const bool expected = core::ShouldScanTerrainBarrels(world, seven != 0);
			const std::string call = "vanger_terrain(" + std::to_string(world) +
				", " + std::string(seven ? "true" : "false") + ")";
			if (!engine.LoadString(call, "vanger terrain", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "vanger_stop", &actual, &error)) {
				Check((actual != 0.0) == expected, "terrain scan shadow " + call);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
