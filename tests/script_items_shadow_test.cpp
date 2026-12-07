#include "core/combat_rules.h"
#include "core/item_rules.h"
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

const char *TerminatorAmmoName(vangers::core::TerminatorAmmoOutcome outcome) {
	using vangers::core::TerminatorAmmoOutcome;
	switch (outcome) {
	case TerminatorAmmoOutcome::None:
		return "none";
	case TerminatorAmmoOutcome::ReplaceSpare:
		return "replace_spare";
	case TerminatorAmmoOutcome::Close:
		return "close";
	}
	return "?";
}

std::string BoolTable(const std::vector<bool> &values) {
	std::string text = "{";
	for (std::size_t i = 0; i < values.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		text += values[i] ? "true" : "false";
	}
	text += "}";
	return text;
}

std::string CandidateTable(const std::vector<vangers::core::TargetCandidate> &candidates) {
	std::string text = "{";
	for (std::size_t i = 0; i < candidates.size(); ++i) {
		if (i != 0) {
			text += ",";
		}
		text += "{x=" + std::to_string(candidates[i].x) +
			",y=" + std::to_string(candidates[i].y) +
			",visible=" + (candidates[i].visible ? "true" : "false") +
			",is_owner=" + (candidates[i].is_owner ? "true" : "false") + "}";
	}
	text += "}";
	return text;
}

const char *GunDeviceTimerName(vangers::core::GunDeviceTimerAction action) {
	using vangers::core::GunDeviceTimerAction;
	switch (action) {
	case GunDeviceTimerAction::None:
		return "none";
	case GunDeviceTimerAction::Discharge:
		return "discharge";
	case GunDeviceTimerAction::Charge:
		return "charge";
	}
	return "?";
}

const char *BeebbanozaName(vangers::core::BeebbanozaShot shot) {
	using vangers::core::BeebbanozaShot;
	switch (shot) {
	case BeebbanozaShot::None:
		return "none";
	case BeebbanozaShot::Fire:
		return "fire";
	case BeebbanozaShot::SpendFiveAndFire:
		return "spend_five_and_fire";
	}
	return "?";
}

const char *GunAmmoName(vangers::core::GunAmmoAction action) {
	using vangers::core::GunAmmoAction;
	switch (action) {
	case GunAmmoAction::None:
		return "none";
	case GunAmmoAction::Fire:
		return "fire";
	case GunAmmoAction::ReloadPrimary:
		return "reload_primary";
	case GunAmmoAction::ReloadSecondary:
		return "reload_secondary";
	}
	return "?";
}

bool Call(vangers::script::ScriptEngine &engine, const std::string &call, std::string *error) {
	return engine.LoadString(call, "items shadow", error);
}

std::string LuaCandidates(const std::vector<vangers::core::WeaponCandidate> &candidates) {
	std::string text = "{";
	for (std::size_t i = 0; i < candidates.size(); ++i) {
		if (i > 0) {
			text += ",";
		}
		text += "{size_id=" + std::to_string(candidates[i].size_id) +
			",power=" + std::to_string(candidates[i].power) + "}";
	}
	text += "}";
	return text;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/items.lua", &error), "load item rules", error);
	Check(host.Load("rules/weapons.lua", &error), "load weapon rules", error);
	Check(
		engine.LoadString(
			"function items_tick(t) local time, expired = "
			"vangers.rules.items.tick_timer(t); items_time = time; "
			"items_expired = expired and 1 or 0 end; "
			"function items_halve(original) items_value = "
			"vangers.rules.items.halve_scale(original) end; "
			"function items_weapon(slot_size, candidates) items_weapon_index = "
			"vangers.rules.items.select_weapon(slot_size, candidates) or 0 end; "
			"function items_weapon_rate(power, wait_time) items_value = "
			"vangers.rules.items.weapon_rate(power, wait_time) end; "
			"function items_all_empty(empty_slots, occupied_slots) items_value = "
			"vangers.rules.items.all_guns_empty(empty_slots, occupied_slots) and 1 or 0 end; "
			"function items_can_fire(ready, beebonation, external_draw) items_value = "
			"vangers.rules.items.can_start_gun_fire(ready, beebonation, external_draw) "
			"and 1 or 0 end; "
			"function items_ammo(ammo, primary_available, secondary_available) "
			"items_action = vangers.rules.items.decide_gun_ammo("
			"ammo, primary_available, secondary_available) end; "
			"function items_terminator_fire(ground) items_value = "
			"vangers.rules.items.can_terminator_fire(ground) and 1 or 0 end; "
			"function items_terminator_ammo(ammo, spare) items_action = "
			"vangers.rules.items.plan_terminator_ammo_out(ammo, spare) end; "
			"function items_beebbanoza(active, bugs) items_action = "
			"vangers.rules.items.plan_beebbanoza_shot(active, bugs) end; "
			"function items_device_timer(expired, charged, empty) items_action = "
			"vangers.rules.items.plan_gun_device_timer(expired, charged, empty) end; "
			"function items_gun_target(active, locator, ai) items_action = "
			"vangers.rules.items.select_gun_target_source(active, locator, ai) end; "
			"function items_gun_tape(control, size) items_value = "
			"vangers.rules.items.plan_gun_tape_count(control, size) end; "
			"function items_gun_tick(fire, wait, time, wait_time) local p = "
			"vangers.rules.items.plan_gun_slot_tick(fire, wait, time, wait_time) "
			"items_fire = p.fire and 1 or 0 items_time = p.time "
			"items_ready = p.ready and 1 or 0 end; "
			"function items_device_out(active, amp, deg) local p = "
			"vangers.rules.items.plan_gun_device_out(active, amp, deg) "
			"items_scale = p.restore_scale and 1 or 0 "
			"items_deform = p.create_deform and 1 or 0 end; "
			"function items_active_motion(j, m, su, sd, bd, p, a, after, at, dust, mole, z) "
			"local r = vangers.rules.items.plan_function_active_motion("
			"j, m, su, sd, bd, p, a, after, at, dust, mole, z) "
			"items_bits = (r.jesteroid_impulse and 1 or 0) + "
			"(r.jesteroid_upward and 2 or 0) + (r.molerizator_hold and 4 or 0) + "
			"(r.molerizator_place and 8 or 0) + (r.molerizator_start and 16 or 0) + "
			"(r.scale_up and 32 or 0) + (r.scale_down and 64 or 0) + "
			"(r.beebos_target and 128 or 0) + (r.prepassage_start and 256 or 0) end; "
			"function items_active_mech(fall, nation, unvis, garden, pall, a, gamer, quake, delay, before, start, step) "
			"local r = vangers.rules.items.plan_function_active_mechanics("
			"fall, nation, unvis, garden, pall, a, gamer, quake, delay, before, start, step) "
			"items_bits = (r.item_fall_quake and 1 or 0) + "
			"(r.beeb_nation_quake and 2 or 0) + (r.beeb_nation_convert and 4 or 0) + "
			"(r.unvisible_quake and 8 or 0) + (r.unvisible_cloak and 16 or 0) + "
			"(r.fire_garden_quake and 32 or 0) + (r.fire_garden_spawn and 64 or 0) + "
			"(r.palladium_start and 128 or 0) end; "
			"function items_beeb_color(color) items_value = "
			"vangers.rules.items.beeb_body_color_from_mechos(color) or -1 end; "
			"function items_energy(e, max, regen, drop, dt, delay, devices, active) "
			"local r = vangers.rules.items.plan_energy_regen("
			"e, max, regen, drop, dt, delay, devices, active) "
			"items_time = r.energy items_drop = r.drop_time "
			"items_discharge = r.discharge and 1 or 0 "
			"items_last = r.use_last_device and 1 or 0 end; "
			"function items_gluek(armor, max) items_value = "
			"vangers.rules.items.should_use_gluek(armor, max) and 1 or 0 end; "
			"function items_attack_range(life, frame, speed) items_value = "
			"vangers.rules.items.weapon_attack_range(life, frame, speed) end; "
			"function items_shell(energy, max_e, armor, max_a) items_value = "
			"vangers.rules.items.pack_shell_status(energy, max_e, armor, max_a) end; "
			"function items_mole_sensor(mole, last, enable, ticks, radius) local p = "
			"vangers.rules.items.plan_mole_sensor("
			"mole, last, enable, ticks, radius) items_flag = p.set_point2 and 1 or 0 "
			"items_time = p.point2_radius items_drop = p.sensor_enable "
			"items_discharge = p.set_sensor_enable and 1 or 0 end; "
			"function items_mole_trail(valid, step, ticks, moved, moved_trail) local p = "
			"vangers.rules.items.plan_mole_trail("
			"valid, step, ticks, moved, moved_trail) "
			"items_bits = (p.immediate and 1 or 0) + (p.early_return and 2 or 0) + "
			"(p.make_mole and 4 or 0) + (p.set_prev_prev and 8 or 0) + "
			"(p.set_prev_current and 16 or 0) + (p.valid and 32 or 0) "
			"items_time = p.step end; "
			"function items_function_expiry(a, b, c, d, e, f, g, h, i) local p = "
			"vangers.rules.items.plan_function_expiry(a, b, c, d, e, f, g, h, i) "
			"items_bits = (p.stop_barrier and 1 or 0) + "
			"(p.clear_molerizator and 2 or 0) + "
			"(p.restore_scale and 4 or 0) + "
			"(p.normal_draw and 8 or 0) + "
			"(p.restore_external_draw and 16 or 0) + "
			"(p.unconvert_beeb and 32 or 0) + "
			"(p.clear_insect_target and 64 or 0) + "
			"(p.enable_xplo and 128 or 0) + "
			"(p.drop_devices and 256 or 0) end; "
			"function weapons_nearest(ox, oy, width, height, candidates) "
			"local p = vangers.rules.weapons.select_nearest_target("
			"ox, oy, width, height, candidates) "
			"weapons_target_index = p.index "
			"weapons_target_distance = p.distance end; "
			"function items_grant(raffa) items_value = "
			"vangers.rules.items.inventory_grant_allowed(raffa) and 1 or 0 end; "
			"function items_radar(killer, caravan, ranger, thief) items_value = "
			"vangers.rules.items.inventory_grants_radar("
			"killer, caravan, ranger, thief) and 1 or 0 end; "
			"function items_copte(roll, here) items_value = "
			"vangers.rules.items.inventory_grants_copte(roll, here) and 1 or 0 end; "
			"function items_arch(kernoboo) items_count = "
			"vangers.rules.items.device_archimedean(kernoboo) end; "
			"function items_modulation(passenger) items_value = "
			"vangers.rules.items.device_modulation_for_passenger(passenger) "
			"and 1 or 0 end; "
			"function items_artefact(family) items_value = "
			"vangers.rules.items.device_creates_artefact_target(family) "
			"and 1 or 0 end; "
			"function items_stocked(stocked, rolls) items_count = "
			"vangers.rules.items.select_stocked_slot(stocked, rolls) end; "
			"function items_hypnotise(amp, deg, expired) "
			"local p = vangers.rules.items.plan_hypnotise_device(amp, deg, expired) "
			"items_hyp_hold = p.hold and 1 or 0 "
			"items_hyp_deform = p.deform and 1 or 0 "
			"items_hyp_scale = p.reset_scale and 1 or 0 "
			"items_hyp_control = p.release_control and 1 or 0 "
			"items_hyp_discharge = p.discharge and 1 or 0 end; "
			"function items_killer_loadout() items_value = "
			"vangers.rules.items.killer_loadout.heavy end",
			"item wrappers",
			&error
		),
		"define item wrappers",
		error
	);

	const int times[] = {-5, 0, 1, 2, 3, 100, 1000};
	for (int time : times) {
		int expected_time = time;
		const bool expected_expired = core::TickItemTimer(expected_time);
		const std::string call = "items_tick(" + std::to_string(time) + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual_time = 0;
		double actual_expired = 0;
		if (!Eval(engine, "items_time", &actual_time, &error) ||
			!Eval(engine, "items_expired", &actual_expired, &error)) {
			continue;
		}
		Check(
			actual_time == static_cast<double>(expected_time),
			"tick timer " + call,
			std::to_string(actual_time) + " != " + std::to_string(expected_time)
		);
		Check(
			(actual_expired != 0.0) == expected_expired,
			"tick expired " + call,
			std::to_string(actual_expired) + " != " + (expected_expired ? "1" : "0")
		);
	}

	for (int original : {0, 1, 2, 3, 4, 100, 65536}) {
		const int expected = core::HalveScale(original);
		const std::string call = "items_halve(" + std::to_string(original) + ")";
		if (!Call(engine, call, &error)) {
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "items_value", &actual, &error)) {
			continue;
		}
		Check(
			actual == static_cast<double>(expected),
			"halve scale " + call,
			std::to_string(actual) + " != " + std::to_string(expected)
		);
	}

	const std::vector<std::vector<core::WeaponCandidate>> weapon_sets = {
		{},
		{{0, 1}},
		{{0, 1}, {0, 2}},
		{{1, 5}},
		{{1, 5}, {2, 10}},
		{{2, 10}, {1, 1}},
		{{1, 5}, {1, 5}},
		{{1, 5}, {1, 3}},
		{{0, 7}, {1, 2}, {2, 20}, {3, 1}},
		{{3, 50}, {2, 10}, {1, 1}, {0, 9}},
	};
	for (int slot_size = 0; slot_size <= 4; ++slot_size) {
		for (const std::vector<core::WeaponCandidate> &candidates : weapon_sets) {
			const int expected =
				core::SelectWeapon(slot_size, candidates.data(), static_cast<int>(candidates.size()));
			const std::string call = "items_weapon(" + std::to_string(slot_size) + ", " +
				LuaCandidates(candidates) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "items_weapon_index", &actual, &error)) {
				continue;
			}
			const double expected_index = expected < 0 ? 0.0 : static_cast<double>(expected + 1);
			Check(
				actual == expected_index,
				"select weapon " + call,
				std::to_string(actual) + " != " + std::to_string(expected_index)
			);
		}
	}

	for (int power : {0, 1, 7, 100, 65535}) {
		for (int wait_time : {0, 1, 2, 3, 7, 100}) {
			const int expected = core::WeaponRate(power, wait_time);
			const std::string call = "items_weapon_rate(" + std::to_string(power) + ", " +
				std::to_string(wait_time) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "items_value", &actual, &error)) {
				continue;
			}
			Check(
				actual == static_cast<double>(expected),
				"weapon rate " + call,
				std::to_string(actual) + " != " + std::to_string(expected)
			);
		}
	}

	for (int empty_slots = 0; empty_slots <= 5; ++empty_slots) {
		for (int occupied_slots = 0; occupied_slots <= 5; ++occupied_slots) {
			const bool expected = core::AllGunsEmpty(empty_slots, occupied_slots);
			const std::string call = "items_all_empty(" + std::to_string(empty_slots) + ", " +
				std::to_string(occupied_slots) + ")";
			if (!Call(engine, call, &error)) {
				continue;
			}
			double actual = 0;
			if (!Eval(engine, "items_value", &actual, &error)) {
				continue;
			}
			Check(
				(actual != 0.0) == expected,
				"all guns empty " + call,
				std::to_string(actual) + " != " + (expected ? "1" : "0")
			);
		}
	}

	for (int mask = 0; mask < 8; ++mask) {
		const bool ready = (mask & 1) != 0;
		const bool beebonation = (mask & 2) != 0;
		const bool external_draw = (mask & 4) != 0;
		const bool expected = core::CanStartGunFire(ready, beebonation, external_draw);
		const std::string call = "items_can_fire(" +
			std::string(ready ? "true" : "false") + ", " +
			(beebonation ? "true" : "false") + ", " +
			(external_draw ? "true" : "false") + ")";
		if (!engine.LoadString(call, "items can fire", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "items_value", &actual, &error)) {
			continue;
		}
		Check((actual != 0.0) == expected, "can start gun fire " + call);
	}

	for (int ammo : {-1, 0, 1, 5}) {
		for (int primary = 0; primary < 2; ++primary) {
			for (int secondary = 0; secondary < 2; ++secondary) {
				const core::GunAmmoAction expected =
					core::DecideGunAmmo(ammo, primary != 0, secondary != 0);
				const std::string call = "items_ammo(" + std::to_string(ammo) + ", " +
					(primary ? "true" : "false") + ", " +
					(secondary ? "true" : "false") + ")";
				if (!engine.LoadString(call, "items ammo", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(
						engine,
						"(items_action == '" + std::string(GunAmmoName(expected)) +
							"' and 1 or 0)",
						&actual,
						&error
					)) {
					continue;
				}
				Check(actual == 1.0, "gun ammo shadow " + call);
			}
		}
	}

	for (int ground = 0; ground < 2; ++ground) {
		const bool expected = core::CanTerminatorFire(ground != 0);
		const std::string call =
			"items_terminator_fire(" + std::string(ground ? "true" : "false") + ")";
		if (!engine.LoadString(call, "items terminator fire", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (!Eval(engine, "items_value", &actual, &error)) {
			continue;
		}
		Check((actual != 0.0) == expected, "terminator ground gate " + call);
	}

	for (int ammo : {-1, 0, 1, 5}) {
		for (int spare = 0; spare < 2; ++spare) {
			const core::TerminatorAmmoOutcome expected =
				core::PlanTerminatorAmmoOut(ammo, spare != 0);
			const std::string call = "items_terminator_ammo(" +
				std::to_string(ammo) + ", " + (spare ? "true" : "false") + ")";
			if (!engine.LoadString(call, "items terminator ammo", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(
					engine,
					"(items_action == '" +
						std::string(TerminatorAmmoName(expected)) + "' and 1 or 0)",
					&actual,
					&error
				)) {
				continue;
			}
			Check(actual == 1.0, "terminator ammo shadow " + call);
		}
	}

	for (int active = 0; active < 2; ++active) {
		for (int bugs : {-1, 0, 5, 6, 10}) {
			const core::BeebbanozaShot expected =
				core::PlanBeebbanozaShot(active != 0, bugs);
			const std::string call = "items_beebbanoza(" +
				std::string(active ? "true" : "false") + ", " +
				std::to_string(bugs) + ")";
			if (!engine.LoadString(call, "items beebbanoza", &error)) {
				Check(false, "call " + call, error);
				continue;
			}
			double actual = 0;
			if (!Eval(
					engine,
					"(items_action == '" + std::string(BeebbanozaName(expected)) +
						"' and 1 or 0)",
					&actual,
					&error
				)) {
				continue;
			}
			Check(actual == 1.0, "beebbanoza shadow " + call);
		}
	}

	for (int expired = 0; expired < 2; ++expired) {
		for (int charged = 0; charged < 2; ++charged) {
			for (int empty = 0; empty < 2; ++empty) {
				const core::GunDeviceTimerAction expected =
					core::PlanGunDeviceTimer(expired != 0, charged != 0, empty != 0);
				const std::string call = "items_device_timer(" +
					std::string(expired ? "true" : "false") + ", " +
					std::string(charged ? "true" : "false") + ", " +
					std::string(empty ? "true" : "false") + ")";
				if (!engine.LoadString(call, "items device timer", &error)) {
					Check(false, "call " + call, error);
					continue;
				}
				double actual = 0;
				if (!Eval(
						engine,
						"(items_action == '" +
							std::string(GunDeviceTimerName(expected)) + "' and 1 or 0)",
						&actual,
						&error
					)) {
					continue;
				}
				Check(actual == 1.0, "gun device timer shadow " + call);
			}
		}
	}

	std::vector<std::vector<core::TargetCandidate>> target_cases = {
		{},
		{{10.0, 10.0, true, false}},
		{{10.0, 10.0, false, false}, {20.0, 20.0, true, false}},
		{{0.0, 0.0, true, true}, {-5.0, 0.0, true, false}},
		{{4095.0, 0.0, true, false}, {5.0, 0.0, true, false}},
		{{100.0, 100.0, true, false}, {100.0, 100.0, true, false}},
	};
	{
		core::TargetCandidate near;
		near.x = 12.7;
		near.y = -3.2;
		near.visible = true;
		core::TargetCandidate far;
		far.x = 200.0;
		far.y = 200.0;
		far.visible = true;
		target_cases.push_back({near, far});
	}
	for (const std::vector<core::TargetCandidate> &candidates : target_cases) {
		const core::TargetChoice expected = core::SelectNearestVisibleTarget(
			0.0,
			0.0,
			4096.0,
			4096.0,
			candidates.data(),
			static_cast<int>(candidates.size())
		);
		const std::string call = "weapons_nearest(0, 0, 4096, 4096, " +
			CandidateTable(candidates) + ")";
		if (!engine.LoadString(call, "weapons nearest", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double index = 0;
		double distance = 0;
		if (!Eval(engine, "weapons_target_index", &index, &error) ||
			!Eval(engine, "weapons_target_distance", &distance, &error)) {
			continue;
		}
		Check(
			index == expected.index && distance == expected.distance,
			"nearest target shadow " + call
		);
	}

	for (int raffa = 0; raffa < 2; ++raffa) {
		const bool expected = core::InventoryGrantAllowed(raffa != 0);
		const std::string call =
			"items_grant(" + std::string(raffa ? "true" : "false") + ")";
		if (engine.LoadString(call, "items grant", &error)) {
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check((actual != 0.0) == expected, "inventory grant shadow " + call);
			}
		}
	}

	for (int mask = 0; mask < 16; ++mask) {
		const bool killer = (mask & 1) != 0;
		const bool caravan = (mask & 2) != 0;
		const bool ranger = (mask & 4) != 0;
		const bool thief = (mask & 8) != 0;
		const bool expected =
			core::InventoryGrantsRadar(killer, caravan, ranger, thief);
		const std::string call = "items_radar(" +
			std::string(killer ? "true" : "false") + ", " +
			std::string(caravan ? "true" : "false") + ", " +
			std::string(ranger ? "true" : "false") + ", " +
			std::string(thief ? "true" : "false") + ")";
		if (engine.LoadString(call, "items radar", &error)) {
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check((actual != 0.0) == expected, "inventory radar shadow " + call);
			}
		}
	}

	for (int roll = 0; roll < 2; ++roll) {
		for (int here = 0; here < 2; ++here) {
			const bool expected =
				core::InventoryGrantsCopte(roll != 0, here != 0);
			const std::string call = "items_copte(" +
				std::string(roll ? "true" : "false") + ", " +
				std::string(here ? "true" : "false") + ")";
			if (engine.LoadString(call, "items copte", &error)) {
				double actual = 0;
				if (Eval(engine, "items_value", &actual, &error)) {
					Check((actual != 0.0) == expected, "inventory copte shadow " + call);
				}
			}
		}
	}

	for (int kernoboo = 0; kernoboo < 2; ++kernoboo) {
		const int expected = core::DeviceArchimedean(kernoboo != 0);
		const std::string call =
			"items_arch(" + std::string(kernoboo ? "true" : "false") + ")";
		if (engine.LoadString(call, "items arch", &error)) {
			double actual = 0;
			if (Eval(engine, "items_count", &actual, &error)) {
				Check(actual == expected, "device archimedean shadow " + call);
			}
		}
	}

	for (int flag = 0; flag < 2; ++flag) {
		const bool expected = core::DeviceModulationForPassenger(flag != 0);
		const std::string call =
			"items_modulation(" + std::string(flag ? "true" : "false") + ")";
		if (engine.LoadString(call, "items modulation", &error)) {
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check((actual != 0.0) == expected, "device modulation shadow " + call);
			}
		}
		const bool artefact = core::DeviceCreatesArtefactTarget(flag != 0);
		const std::string artefact_call =
			"items_artefact(" + std::string(flag ? "true" : "false") + ")";
		if (engine.LoadString(artefact_call, "items artefact", &error)) {
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check(
					(actual != 0.0) == artefact,
					"device artefact shadow " + artefact_call
				);
			}
		}
	}

	const std::vector<std::vector<bool>> stocked_cases = {
		{true, true, true},
		{false, true, true},
		{false, false, true},
	};
	for (const std::vector<bool> &stocked : stocked_cases) {
		for (int first : {0, 1, 2}) {
			const std::string call = "items_stocked(" + BoolTable(stocked) + ", {" +
				std::to_string(first) + ",0,1,2})";
			std::vector<int> rolls = {first, 0, 1, 2};
			std::size_t step = 0;
			const int expected = core::SelectStockedSlot(
				[&rolls, &step](int count) {
					(void)count;
					return rolls[step++ % rolls.size()];
				},
				static_cast<int>(stocked.size()),
				[&stocked](int index) { return stocked[static_cast<std::size_t>(index)]; }
			);
			if (!engine.LoadString(call, "items stocked", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "items_count", &actual, &error)) {
				Check(actual == expected, "stocked slot shadow " + call);
			}
		}
	}

	for (int amputator = 0; amputator < 2; ++amputator) {
		for (int degradator = 0; degradator < 2; ++degradator) {
			for (int expired = 0; expired < 2; ++expired) {
				const core::HypnotiseDevicePlan expected = core::PlanHypnotiseDevice(
					amputator != 0,
					degradator != 0,
					expired != 0
				);
				const std::string call = "items_hypnotise(" +
					std::string(amputator ? "true" : "false") + ", " +
					std::string(degradator ? "true" : "false") + ", " +
					std::string(expired ? "true" : "false") + ")";
				if (!engine.LoadString(call, "items hypnotise", &error)) {
					continue;
				}
				double hold = 0;
				double deform = 0;
				double scale = 0;
				double control = 0;
				double discharge = 0;
				if (!Eval(engine, "items_hyp_hold", &hold, &error) ||
					!Eval(engine, "items_hyp_deform", &deform, &error) ||
					!Eval(engine, "items_hyp_scale", &scale, &error) ||
					!Eval(engine, "items_hyp_control", &control, &error) ||
					!Eval(engine, "items_hyp_discharge", &discharge, &error)) {
					continue;
				}
				Check(
					(hold != 0.0) == expected.hold &&
						(deform != 0.0) == expected.deform &&
						(scale != 0.0) == expected.reset_scale &&
						(control != 0.0) == expected.release_control &&
						(discharge != 0.0) == expected.discharge,
					"hypnotise device shadow " + call
				);
			}
		}
	}

	for (int active = 0; active < 2; ++active) {
		for (int locator = 0; locator < 2; ++locator) {
			for (int ai = 0; ai < 2; ++ai) {
				const core::GunTargetSource expected = core::SelectGunTargetSource(
					active != 0,
					locator != 0,
					ai != 0
				);
				const char *expected_name = "none";
				if (expected == core::GunTargetSource::Locator) {
					expected_name = "locator";
				} else if (expected == core::GunTargetSource::Ai) {
					expected_name = "ai";
				}
				const std::string call = "items_gun_target(" +
					std::string(active ? "true" : "false") + ", " +
					std::string(locator ? "true" : "false") + ", " +
					std::string(ai ? "true" : "false") + ")";
				if (!engine.LoadString(call, "items gun target", &error)) {
					continue;
				}
				double actual = 0;
				if (Eval(
						engine,
						"(items_action == '" + std::string(expected_name) +
							"' and 1 or 0)",
						&actual,
						&error
					)) {
					Check(
						actual == 1.0,
						"gun target source shadow " + call
					);
				}
			}
		}
	}

	for (int control = 0; control < 2; ++control) {
		for (int size : {0, 1, 3, 8}) {
			const int expected = core::PlanGunTapeCount(control != 0, size);
			const std::string call = "items_gun_tape(" +
				std::string(control ? "true" : "false") + ", " +
				std::to_string(size) + ")";
			if (!engine.LoadString(call, "items gun tape", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check(actual == expected, "gun tape count shadow " + call);
			}
		}
	}

	for (int fire = 0; fire < 2; ++fire) {
		for (int wait = 0; wait < 2; ++wait) {
			for (int time : {0, 2, 5}) {
				for (int wait_time : {0, 3}) {
					const core::GunSlotTickPlan expected = core::PlanGunSlotTick(
						fire != 0,
						wait != 0,
						time,
						wait_time
					);
					const std::string call = "items_gun_tick(" +
						std::string(fire ? "true" : "false") + ", " +
						std::string(wait ? "true" : "false") + ", " +
						std::to_string(time) + ", " + std::to_string(wait_time) + ")";
					if (!engine.LoadString(call, "items gun tick", &error)) {
						continue;
					}
					double actual_fire = 0;
					double actual_time = 0;
					double ready = 0;
					if (!Eval(engine, "items_fire", &actual_fire, &error) ||
						!Eval(engine, "items_time", &actual_time, &error) ||
						!Eval(engine, "items_ready", &ready, &error)) {
						continue;
					}
					Check(
						(actual_fire != 0.0) == expected.fire &&
							actual_time == expected.time &&
							(ready != 0.0) == expected.ready,
						"gun slot tick shadow " + call
					);
				}
			}
		}
	}

	for (int active = 0; active < 2; ++active) {
		for (int amputator = 0; amputator < 2; ++amputator) {
			for (int degradator = 0; degradator < 2; ++degradator) {
				if (amputator && degradator) {
					continue;
				}
				const core::GunDeviceOutPlan expected = core::PlanGunDeviceOut(
					active != 0,
					amputator != 0,
					degradator != 0
				);
				const std::string call = "items_device_out(" +
					std::string(active ? "true" : "false") + ", " +
					std::string(amputator ? "true" : "false") + ", " +
					std::string(degradator ? "true" : "false") + ")";
				if (!engine.LoadString(call, "items device out", &error)) {
					continue;
				}
				double scale = 0;
				double deform = 0;
				if (!Eval(engine, "items_scale", &scale, &error) ||
					!Eval(engine, "items_deform", &deform, &error)) {
					continue;
				}
				Check(
					(scale != 0.0) == expected.restore_scale &&
						(deform != 0.0) == expected.create_deform,
					"gun device out shadow " + call
				);
			}
		}
	}

	for (int mask = 0; mask < 512; ++mask) {
		const bool flags[9] = {
			(mask & 1) != 0,
			(mask & 2) != 0,
			(mask & 4) != 0,
			(mask & 8) != 0,
			(mask & 16) != 0,
			(mask & 32) != 0,
			(mask & 64) != 0,
			(mask & 128) != 0,
			(mask & 256) != 0,
		};
		const char *names[9] = {
			"palladium", "molerizator", "scale", "unvisible", "prepassage",
			"beeb_nation", "beebos_dance", "open_spods", "item_fall",
		};
		const core::FunctionExpiryPlan expected = core::PlanFunctionExpiry(
			flags[0], flags[1], flags[2], flags[3], flags[4], flags[5], flags[6],
			flags[7], flags[8]
		);
		const int expected_bits =
			(expected.stop_barrier ? 1 : 0) |
			(expected.clear_molerizator ? 2 : 0) |
			(expected.restore_scale ? 4 : 0) |
			(expected.normal_draw ? 8 : 0) |
			(expected.restore_external_draw ? 16 : 0) |
			(expected.unconvert_beeb ? 32 : 0) |
			(expected.clear_insect_target ? 64 : 0) |
			(expected.enable_xplo ? 128 : 0) |
			(expected.drop_devices ? 256 : 0);
		std::string call = "items_function_expiry(";
		for (int i = 0; i < 9; ++i) {
			if (i != 0) {
				call += ", ";
			}
			call += flags[i] ? "true" : "false";
		}
		call += ")";
		if (!engine.LoadString(call, "items function expiry", &error)) {
			Check(false, "call " + call, error);
			continue;
		}
		double actual = 0;
		if (Eval(engine, "items_bits", &actual, &error)) {
			Check(
				static_cast<int>(actual) == expected_bits,
				"function expiry shadow " + call,
				names[mask % 9]
			);
		}
	}

	const char *motion_names[6] = {
		"jesteroid", "molerizator", "scale_up", "scale_down", "beebos", "prepassage",
	};
	for (int kind = 0; kind < 7; ++kind) {
		for (int active = 0; active < 2; ++active) {
			for (int after = 0; after < 2; ++after) {
				for (int at = 0; at < 2; ++at) {
					for (int dust = 0; dust < 2; ++dust) {
						for (int mole = 0; mole < 2; ++mole) {
							for (int z : {0, 500}) {
								const core::FunctionActiveMotionPlan expected =
									core::PlanFunctionActiveMotion(
										kind == 0,
										kind == 1,
										kind == 2,
										kind == 3,
										kind == 4,
										kind == 5,
										active != 0,
										after != 0,
										at != 0,
										dust != 0,
										mole != 0,
										z
									);
								const int expected_bits =
									(expected.jesteroid_impulse ? 1 : 0) |
									(expected.jesteroid_upward ? 2 : 0) |
									(expected.molerizator_hold ? 4 : 0) |
									(expected.molerizator_place ? 8 : 0) |
									(expected.molerizator_start ? 16 : 0) |
									(expected.scale_up ? 32 : 0) |
									(expected.scale_down ? 64 : 0) |
									(expected.beebos_target ? 128 : 0) |
									(expected.prepassage_start ? 256 : 0);
								std::string call = "items_active_motion(";
								call += std::string(kind == 0 ? "true" : "false") + ", ";
								call += std::string(kind == 1 ? "true" : "false") + ", ";
								call += std::string(kind == 2 ? "true" : "false") + ", ";
								call += std::string(kind == 3 ? "true" : "false") + ", ";
								call += std::string(kind == 4 ? "true" : "false") + ", ";
								call += std::string(kind == 5 ? "true" : "false") + ", ";
								call += std::string(active ? "true" : "false") + ", ";
								call += std::string(after ? "true" : "false") + ", ";
								call += std::string(at ? "true" : "false") + ", ";
								call += std::string(dust ? "true" : "false") + ", ";
								call += std::string(mole ? "true" : "false") + ", ";
								call += std::to_string(z) + ")";
								if (!engine.LoadString(call, "items active motion", &error)) {
									continue;
								}
								double actual = 0;
								if (Eval(engine, "items_bits", &actual, &error)) {
									Check(
										static_cast<int>(actual) == expected_bits,
										"function active motion shadow " + call,
										kind < 6 ? motion_names[kind] : "none"
									);
								}
							}
						}
					}
				}
			}
		}
	}

	const char *mech_names[5] = {
		"item_fall", "beeb_nation", "unvisible", "fire_garden", "palladium",
	};
	for (int kind = 0; kind < 6; ++kind) {
		for (int active = 0; active < 2; ++active) {
			for (int gamer = 0; gamer < 2; ++gamer) {
				for (int quake = 0; quake < 2; ++quake) {
					for (int delay = 0; delay < 2; ++delay) {
						for (int before = 0; before < 2; ++before) {
							for (int start = 0; start < 2; ++start) {
								for (int step = 0; step < 2; ++step) {
									const core::FunctionActiveMechanicsPlan expected =
										core::PlanFunctionActiveMechanics(
											kind == 0,
											kind == 1,
											kind == 2,
											kind == 3,
											kind == 4,
											active != 0,
											gamer != 0,
											quake != 0,
											delay != 0,
											before != 0,
											start != 0,
											step != 0
										);
									const int expected_bits =
										(expected.item_fall_quake ? 1 : 0) |
										(expected.beeb_nation_quake ? 2 : 0) |
										(expected.beeb_nation_convert ? 4 : 0) |
										(expected.unvisible_quake ? 8 : 0) |
										(expected.unvisible_cloak ? 16 : 0) |
										(expected.fire_garden_quake ? 32 : 0) |
										(expected.fire_garden_spawn ? 64 : 0) |
										(expected.palladium_start ? 128 : 0);
									std::string call = "items_active_mech(";
									call += std::string(kind == 0 ? "true" : "false") + ", ";
									call += std::string(kind == 1 ? "true" : "false") + ", ";
									call += std::string(kind == 2 ? "true" : "false") + ", ";
									call += std::string(kind == 3 ? "true" : "false") + ", ";
									call += std::string(kind == 4 ? "true" : "false") + ", ";
									call += std::string(active ? "true" : "false") + ", ";
									call += std::string(gamer ? "true" : "false") + ", ";
									call += std::string(quake ? "true" : "false") + ", ";
									call += std::string(delay ? "true" : "false") + ", ";
									call += std::string(before ? "true" : "false") + ", ";
									call += std::string(start ? "true" : "false") + ", ";
									call += std::string(step ? "true" : "false") + ")";
									if (!engine.LoadString(call, "items active mech", &error)) {
										continue;
									}
									double actual = 0;
									if (Eval(engine, "items_bits", &actual, &error)) {
										Check(
											static_cast<int>(actual) == expected_bits,
											"function active mechanics shadow " + call,
											kind < 5 ? mech_names[kind] : "none"
										);
									}
								}
							}
						}
					}
				}
			}
		}
	}

	const char *beeb_color_names[] = {
		"green", "red", "blue", "yellow", "crimson",
		"gray", "rotten", "material3", "material1", "material0",
	};
	for (int color = 0; color <= 10; ++color) {
		core::BeebBodyColor expected;
		const bool ok = core::BeebBodyColorFromMechos(color, &expected);
		const std::string call =
			"items_beeb_color(" + std::to_string(color) + ")";
		if (!engine.LoadString(call, "items beeb color", &error)) {
			continue;
		}
		if (!ok) {
			double actual = 0;
			if (Eval(
					engine,
					"(items_value == -1 and 1 or 0)",
					&actual,
					&error
				)) {
				Check(actual == 1.0, "beeb color unknown shadow " + call);
			}
			continue;
		}
		const char *name =
			beeb_color_names[static_cast<int>(expected)];
		double actual = 0;
		if (Eval(
				engine,
				"(items_value == '" + std::string(name) + "' and 1 or 0)",
				&actual,
				&error
			)) {
			Check(actual == 1.0, "beeb color shadow " + call);
		}
	}

	for (int energy : {0, 5, 10}) {
		for (int regen : {0, 2, 20}) {
			for (int drop : {0, 5}) {
				for (int drop_time : {-1, 0, 2}) {
					for (int devices = 0; devices < 2; ++devices) {
						for (int active = 0; active < 2; ++active) {
							const core::EnergyRegenPlan expected =
								core::PlanEnergyRegen(
									energy,
									10,
									regen,
									drop,
									drop_time,
									3,
									devices != 0,
									active != 0
								);
							const std::string call = "items_energy(" +
								std::to_string(energy) + ", 10, " +
								std::to_string(regen) + ", " +
								std::to_string(drop) + ", " +
								std::to_string(drop_time) + ", 3, " +
								std::string(devices ? "true" : "false") + ", " +
								std::string(active ? "true" : "false") + ")";
							if (!engine.LoadString(call, "items energy", &error)) {
								continue;
							}
							double actual_energy = 0;
							double actual_drop = 0;
							double discharge = 0;
							double last = 0;
							if (!Eval(engine, "items_time", &actual_energy, &error) ||
								!Eval(engine, "items_drop", &actual_drop, &error) ||
								!Eval(engine, "items_discharge", &discharge, &error) ||
								!Eval(engine, "items_last", &last, &error)) {
								continue;
							}
							Check(
								actual_energy == expected.energy &&
									actual_drop == expected.drop_time &&
									(discharge != 0.0) == expected.discharge &&
									(last != 0.0) == expected.use_last_device,
								"energy regen shadow " + call
							);
						}
					}
				}
			}
		}
	}

	for (int armor = 0; armor <= 10; ++armor) {
		for (int max_armor : {0, 10}) {
			const bool expected = core::ShouldUseGluek(armor, max_armor);
			const std::string call = "items_gluek(" +
				std::to_string(armor) + ", " + std::to_string(max_armor) + ")";
			if (!engine.LoadString(call, "items gluek", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check((actual != 0.0) == expected, "gluek use shadow " + call);
			}
		}
	}

	for (int lifetime : {0, 3, 7}) {
		for (double frame : {0.0, 0.5, 1.0}) {
			for (int speed : {-2, 0, 4}) {
				const int expected = core::WeaponAttackRange(lifetime, frame, speed);
				const std::string call = "items_attack_range(" +
					std::to_string(lifetime) + ", " +
					std::to_string(frame) + ", " + std::to_string(speed) + ")";
				if (!engine.LoadString(call, "items attack range", &error)) {
					continue;
				}
				double actual = 0;
				if (Eval(engine, "items_value", &actual, &error)) {
					Check(
						actual == expected,
						"weapon attack range shadow " + call
					);
				}
			}
		}
	}

	for (int energy : {0, 5, 10}) {
		for (int armor : {0, 5, 10}) {
			const int expected = core::PackVangerShellStatus(energy, 10, armor, 10);
			const std::string call = "items_shell(" + std::to_string(energy) +
				", 10, " + std::to_string(armor) + ", 10)";
			if (!engine.LoadString(call, "items shell", &error)) {
				continue;
			}
			double actual = 0;
			if (Eval(engine, "items_value", &actual, &error)) {
				Check(actual == expected, "shell status shadow " + call);
			}
		}
	}

	for (int mole : {0, 7, 256}) {
		for (int last : {0, 7, 256}) {
			for (int enable : {-1, 0, 3}) {
				for (int radius : {0, 20, 80}) {
					const core::MoleSensorPlan expected = core::PlanMoleSensor(
						mole,
						last,
						enable,
						5,
						radius
					);
					const std::string call = "items_mole_sensor(" +
						std::to_string(mole) + ", " + std::to_string(last) + ", " +
						std::to_string(enable) + ", 5, " + std::to_string(radius) + ")";
					if (!engine.LoadString(call, "items mole sensor", &error)) {
						continue;
					}
					double set_point = 0;
					double point_radius = 0;
					double sensor_enable = 0;
					double set_enable = 0;
					if (!Eval(engine, "items_flag", &set_point, &error) ||
						!Eval(engine, "items_time", &point_radius, &error) ||
						!Eval(engine, "items_drop", &sensor_enable, &error) ||
						!Eval(engine, "items_discharge", &set_enable, &error)) {
						continue;
					}
					Check(
						(set_point != 0.0) == expected.set_point2 &&
							point_radius == expected.point2_radius &&
							sensor_enable == expected.sensor_enable &&
							(set_enable != 0.0) == expected.set_sensor_enable,
						"mole sensor shadow " + call
					);
				}
			}
		}
	}

	for (int valid = 0; valid < 2; ++valid) {
		for (int step : {0, 1, 3}) {
			for (int ticks : {0, 2, 4}) {
				for (int moved = 0; moved < 2; ++moved) {
					for (int moved_trail = 0; moved_trail < 2; ++moved_trail) {
						const core::MoleTrailPlan expected = core::PlanMoleTrail(
							valid != 0,
							step,
							ticks,
							moved != 0,
							moved_trail != 0
						);
						const std::string call = "items_mole_trail(" +
							std::string(valid ? "true" : "false") + ", " +
							std::to_string(step) + ", " + std::to_string(ticks) + ", " +
							std::string(moved ? "true" : "false") + ", " +
							std::string(moved_trail ? "true" : "false") + ")";
						if (!engine.LoadString(call, "items mole trail", &error)) {
							continue;
						}
						double bits = 0;
						double actual_step = 0;
						if (!Eval(engine, "items_bits", &bits, &error) ||
							!Eval(engine, "items_time", &actual_step, &error)) {
							continue;
						}
						const int expected_bits =
							(expected.immediate ? 1 : 0) |
							(expected.early_return ? 2 : 0) |
							(expected.make_mole ? 4 : 0) |
							(expected.set_prev_prev ? 8 : 0) |
							(expected.set_prev_current ? 16 : 0) |
							(expected.valid ? 32 : 0);
						Check(
							static_cast<int>(bits) == expected_bits &&
								actual_step == expected.step,
							"mole trail shadow " + call
						);
					}
				}
			}
		}
	}

	if (engine.LoadString("items_killer_loadout()", "items killer loadout", &error)) {
		double heavy = 0;
		if (Eval(engine, "items_value", &heavy, &error)) {
			Check(heavy == core::kKillerLoadout.heavy, "killer loadout heavy");
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
