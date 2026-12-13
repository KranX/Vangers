#include "core/rng.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <cstdint>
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

std::string BoolExpression(const std::string &expression) {
	return "((" + expression + ") and 1 or 0)";
}

bool LegacyPassengerReset(std::uint32_t &state, int wait) {
	if (wait > 1 && vangers::core::LegacyRandom(state, 5) == 0) {
		return true;
	}
	if (wait > 2 && vangers::core::LegacyRandom(state, 3) == 0) {
		return true;
	}
	return wait > 3;
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/legacy.lua", &error), "load legacy rules", error);

	auto set_state = [&](std::uint32_t state) {
		return engine.LoadString(
			"vangers.rng.legacy_set_state('legacy.rules', " + std::to_string(state) + ")",
			"legacy rules state",
			&error
		);
	};
	auto evaluate = [&](const std::string &expression, double *value) {
		return engine.EvaluateNumber(expression, value, &error);
	};
	auto state_is = [&](std::uint32_t expected) {
		double value = 0;
		return evaluate("vangers.rng.legacy_get_state('legacy.rules')", &value) &&
			   value == static_cast<double>(expected);
	};

	const std::uint32_t seeds[] = {1u, 42u, 0x12345678u, 0x7FFFFFFEu};
	for (std::uint32_t seed : seeds) {
		// Starting mech offset: RND(constructor_count).
		std::uint32_t expected_state = seed;
		const std::uint32_t expected_offset = core::LegacyRandom(expected_state, 7);
		Check(set_state(seed), "set start seed");
		double offset = 0;
		Check(
			evaluate(
				"vangers.rules.legacy.start_mech_offset("
				"vangers.rng.legacy('legacy.rules'), 7)",
				&offset
			),
			"lua start mech offset",
			error
		);
		Check(
			offset == static_cast<double>(expected_offset),
			"start mech offset matches",
			std::to_string(offset) + " != " + std::to_string(expected_offset)
		);
		Check(state_is(expected_state), "start mech state matches");

		// Fly-farmer corn: RND(5) + 1.
		expected_state = seed;
		const std::uint32_t expected_param = core::LegacyRandom(expected_state, 5) + 1;
		Check(set_state(seed), "set farmer seed");
		double param = 0;
		Check(
			evaluate(
				"vangers.rules.legacy.fly_farmer_param("
				"vangers.rng.legacy('legacy.rules'))",
				&param
			),
			"lua farmer param",
			error
		);
		Check(param == static_cast<double>(expected_param), "farmer param matches");
		Check(state_is(expected_state), "farmer state matches");

		// Crypt item selection: RND(count).
		expected_state = seed;
		const std::uint32_t expected_index = core::LegacyRandom(expected_state, 9);
		Check(set_state(seed), "set crypt seed");
		double index = 0;
		Check(
			evaluate(
				"vangers.rules.legacy.crypt_item_index("
				"vangers.rng.legacy('legacy.rules'), 9)",
				&index
			),
			"lua crypt index",
			error
		);
		Check(index == static_cast<double>(expected_index), "crypt index matches");
		Check(state_is(expected_state), "crypt state matches");

		// Passenger reset short-circuits exactly like the C++ code.
		for (int wait = 0; wait <= 5; ++wait) {
			std::uint32_t expected_passenger_state = seed;
			const bool expected_reset = LegacyPassengerReset(expected_passenger_state, wait);
			Check(set_state(seed), "set passenger seed");
			double reset = 0;
			Check(
				evaluate(
					BoolExpression(
						"vangers.rules.legacy.passenger_reset("
						"vangers.rng.legacy('legacy.rules'), " +
						std::to_string(wait) + ")"
					),
					&reset
				),
				"lua passenger reset",
				error
			);
			Check(
				(reset != 0.0) == expected_reset,
				"passenger reset matches wait " + std::to_string(wait)
			);
			Check(
				state_is(expected_passenger_state),
				"passenger state matches wait " + std::to_string(wait)
			);
		}
	}

	// Invalid ranges are rejected before the stream is created/drawn.
	Check(
		!engine.LoadString(
			"vangers.rules.legacy.start_mech_offset("
			"vangers.rng.legacy('legacy.bad'), 0)",
			"legacy bad count",
			&error
		),
		"zero constructor count fails"
	);
	Check(!error.empty(), "zero constructor error", error);

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
