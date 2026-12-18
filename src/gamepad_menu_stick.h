#ifndef VANGERS_GAMEPAD_MENU_STICK_H
#define VANGERS_GAMEPAD_MENU_STICK_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

#include <SDL3/SDL.h>

namespace vangers::gamepad {

constexpr float MENU_STICK_ACTIVATE_THRESHOLD = 0.5f;
constexpr float MENU_STICK_RELEASE_THRESHOLD = 0.35f;
constexpr std::uint64_t MENU_STICK_REPEAT_DELAY_MS = 400;
constexpr std::uint64_t MENU_STICK_REPEAT_INTERVAL_MS = 140;

struct MenuStickNavigator {
	std::optional<SDL_GamepadButton> held_direction;
	std::uint64_t next_repeat_ms = 0;

	void reset() {
		held_direction.reset();
		next_repeat_ms = 0;
	}

	std::optional<SDL_GamepadButton>
	update(float x_axis, float y_axis, std::uint64_t now_ms, bool enabled) {
		if (!enabled || !std::isfinite(x_axis) || !std::isfinite(y_axis)) {
			reset();
			return std::nullopt;
		}

		const float abs_x = std::abs(x_axis);
		const float abs_y = std::abs(y_axis);
		std::optional<SDL_GamepadButton> candidate;

		if (abs_x >= MENU_STICK_ACTIVATE_THRESHOLD || abs_y >= MENU_STICK_ACTIVATE_THRESHOLD) {
			const SDL_GamepadButton horizontal =
				x_axis < 0.0f ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
			const SDL_GamepadButton vertical =
				y_axis < 0.0f ? SDL_GAMEPAD_BUTTON_DPAD_UP : SDL_GAMEPAD_BUTTON_DPAD_DOWN;
			if (abs_x > abs_y) {
				candidate = horizontal;
			} else if (abs_y > abs_x) {
				candidate = vertical;
			} else if (held_direction == horizontal || held_direction == vertical) {
				candidate = held_direction;
			} else {
				candidate = vertical;
			}
		} else if (held_direction) {
			const bool still_held = (*held_direction == SDL_GAMEPAD_BUTTON_DPAD_LEFT &&
										x_axis <= -MENU_STICK_RELEASE_THRESHOLD) ||
									(*held_direction == SDL_GAMEPAD_BUTTON_DPAD_RIGHT &&
										x_axis >= MENU_STICK_RELEASE_THRESHOLD) ||
									(*held_direction == SDL_GAMEPAD_BUTTON_DPAD_UP &&
										y_axis <= -MENU_STICK_RELEASE_THRESHOLD) ||
									(*held_direction == SDL_GAMEPAD_BUTTON_DPAD_DOWN &&
										y_axis >= MENU_STICK_RELEASE_THRESHOLD);
			if (still_held)
				candidate = held_direction;
		}

		if (!candidate) {
			reset();
			return std::nullopt;
		}

		if (held_direction != candidate) {
			held_direction = candidate;
			next_repeat_ms = now_ms + MENU_STICK_REPEAT_DELAY_MS;
			return candidate;
		}

		if (now_ms >= next_repeat_ms) {
			next_repeat_ms = now_ms + MENU_STICK_REPEAT_INTERVAL_MS;
			return candidate;
		}

		return std::nullopt;
	}
};

} // namespace vangers::gamepad

#endif
