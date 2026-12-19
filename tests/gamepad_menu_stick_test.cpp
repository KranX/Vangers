#include "gamepad_menu_stick.h"

#include <cstdio>
#include <limits>

namespace {

using vangers::gamepad::MENU_STICK_ACTIVATE_THRESHOLD;
using vangers::gamepad::MENU_STICK_RELEASE_THRESHOLD;
using vangers::gamepad::MENU_STICK_REPEAT_DELAY_MS;
using vangers::gamepad::MENU_STICK_REPEAT_INTERVAL_MS;
using vangers::gamepad::MenuStickNavigator;

int failures = 0;

void check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "FAIL: %s\n", message);
		++failures;
	}
}

void test_cardinal_activation_and_hysteresis() {
	MenuStickNavigator nav;

	check(
		!nav.update(MENU_STICK_ACTIVATE_THRESHOLD - 0.01f, 0.0f, 100, true).has_value(),
		"below activate threshold does not fire"
	);
	check(!nav.held_direction.has_value(), "below activate threshold leaves direction unset");

	check(
		nav.update(MENU_STICK_ACTIVATE_THRESHOLD, 0.0f, 110, true) == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		"right fires at activate threshold"
	);
	check(
		!nav.update(MENU_STICK_RELEASE_THRESHOLD, 0.0f, 120, true).has_value(),
		"staying at release threshold does not double-fire"
	);
	check(
		nav.held_direction == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		"release threshold keeps held direction"
	);

	// Dropping below release threshold resets so pushing again fires immediately.
	check(
		!nav.update(MENU_STICK_RELEASE_THRESHOLD - 0.01f, 0.0f, 130, true).has_value(),
		"below release threshold does not fire"
	);
	check(!nav.held_direction.has_value(), "below release threshold clears held direction");

	check(
		nav.update(-0.6f, 0.0f, 140, true) == SDL_GAMEPAD_BUTTON_DPAD_LEFT,
		"left fires immediately after release"
	);
	nav.reset();
	check(
		nav.update(0.0f, -0.6f, 150, true) == SDL_GAMEPAD_BUTTON_DPAD_UP, "up fires on negative Y"
	);
	nav.reset();
	check(
		nav.update(0.0f, 0.6f, 160, true) == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"down fires on positive Y"
	);
}

void test_no_spurious_perpendicular_direction_on_release() {
	MenuStickNavigator nav;

	check(nav.update(0.0f, 0.8f, 1000, true) == SDL_GAMEPAD_BUTTON_DPAD_DOWN, "initial down fires");
	// User releases Y while X sits between release and activate thresholds.
	check(
		!nav.update(0.42f, 0.1f, 1020, true).has_value(),
		"sub-activate perpendicular drift does not trigger horizontal step"
	);
	check(!nav.held_direction.has_value(), "releasing held axis clears direction");
}

void test_diagonal_dominance_and_jitter_hysteresis() {
	MenuStickNavigator nav;

	check(
		nav.update(0.71f, 0.70f, 2000, true) == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		"dominant X selects horizontal direction"
	);
	// Noisy stationary diagonal oscillating around 45 degrees must not bypass repeat throttling.
	check(
		!nav.update(0.70f, 0.71f, 2016, true).has_value(),
		"small perpendicular overshoot does not switch axis"
	);
	check(!nav.update(0.71f, 0.70f, 2032, true).has_value(), "oscillating back does not re-fire");
	check(
		!nav.update(0.70f, 0.70f, 2048, true).has_value(),
		"exact tie preserves held direction without re-firing"
	);
	check(
		nav.held_direction == SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		"noisy diagonal keeps initial horizontal direction"
	);
	check(
		nav.update(0.70f, 0.71f, 2000 + MENU_STICK_REPEAT_DELAY_MS, true) ==
			SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
		"noisy diagonal still repeats held direction at normal delay"
	);

	// Decisive perpendicular movement exceeding switch margin switches immediately.
	check(
		nav.update(0.60f, 0.85f, 2500, true) == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"crossing switch margin fires new direction immediately"
	);
	check(
		!nav.update(0.60f, 0.85f, 2500 + MENU_STICK_REPEAT_DELAY_MS - 1, true).has_value(),
		"direction switch resets initial repeat delay"
	);
	check(
		nav.update(0.60f, 0.85f, 2500 + MENU_STICK_REPEAT_DELAY_MS, true) ==
			SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"repeat fires after initial delay on new direction"
	);
}

void test_auto_repeat_cadence() {
	MenuStickNavigator nav;
	constexpr std::uint64_t t0 = 5000;

	check(nav.update(0.0f, 0.9f, t0, true) == SDL_GAMEPAD_BUTTON_DPAD_DOWN, "initial press fires");
	check(
		!nav.update(0.0f, 0.9f, t0 + MENU_STICK_REPEAT_DELAY_MS - 1, true).has_value(),
		"no repeat before delay"
	);
	check(
		nav.update(0.0f, 0.9f, t0 + MENU_STICK_REPEAT_DELAY_MS, true) ==
			SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"first repeat fires at delay"
	);
	check(
		!nav.update(
				0.0f,
				0.9f,
				t0 + MENU_STICK_REPEAT_DELAY_MS + MENU_STICK_REPEAT_INTERVAL_MS - 1,
				true
		)
			.has_value(),
		"no second repeat before interval"
	);
	check(
		nav.update(
			0.0f, 0.9f, t0 + MENU_STICK_REPEAT_DELAY_MS + MENU_STICK_REPEAT_INTERVAL_MS, true
		) == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"second repeat fires at interval"
	);
}

void test_disable_and_non_finite_reset() {
	MenuStickNavigator nav;

	check(nav.update(0.0f, -0.9f, 100, true) == SDL_GAMEPAD_BUTTON_DPAD_UP, "initial up fires");
	check(
		!nav.update(0.0f, -0.9f, 200, false).has_value(), "disabling navigation suppresses output"
	);
	check(!nav.held_direction.has_value(), "disabling navigation clears held state");

	const float nan = std::numeric_limits<float>::quiet_NaN();
	check(nav.update(-0.9f, 0.0f, 300, true) == SDL_GAMEPAD_BUTTON_DPAD_LEFT, "re-enable fires");
	check(!nav.update(nan, 0.0f, 320, true).has_value(), "NaN axis suppresses output");
	check(!nav.held_direction.has_value(), "NaN axis clears held state");

	// Entering controls rebind (SD_INPUT_STRING) right at the autorepeat boundary must suppress
	// the pending repeat immediately instead of emitting a synthetic D-pad button into rebind.
	constexpr std::uint64_t t_rebind = 9000;
	check(
		nav.update(0.0f, 0.9f, t_rebind, true) == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		"initial press before rebind fires"
	);
	check(
		!nav.update(0.0f, 0.9f, t_rebind + MENU_STICK_REPEAT_DELAY_MS, false).has_value(),
		"entering rebind at exact repeat timestamp suppresses autorepeat"
	);
	check(!nav.held_direction.has_value(), "entering rebind clears held stick state");
}

} // namespace

int main() {
	test_cardinal_activation_and_hysteresis();
	test_no_spurious_perpendicular_direction_on_release();
	test_diagonal_dominance_and_jitter_hysteresis();
	test_auto_repeat_cadence();
	test_disable_and_non_finite_reset();
	return failures == 0 ? 0 : 1;
}
