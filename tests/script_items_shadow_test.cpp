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
			"vangers.rules.items.plan_beebbanoza_shot(active, bugs) end",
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

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
