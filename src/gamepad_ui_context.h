#ifndef VANGERS_GAMEPAD_UI_CONTEXT_H
#define VANGERS_GAMEPAD_UI_CONTEXT_H

#include <array>
#include <cstddef>
#include <string_view>

namespace vangers::gamepad {

struct UiContextInput {
	bool iscreen_active = false;
	bool world_pause = false;
	bool iscreen_pause = false;
	bool world_inventory = false;
	bool escave_inventory = false;
};

struct UiContextState {
	bool cursor_context_active = false;
	bool focus_navigation_allowed = false;
	bool world_inventory_active = false;
	bool inventory_secondary_allowed = false;
};

constexpr UiContextState evaluate_ui_context(const UiContextInput &input) {
	const bool paused = input.world_pause || input.iscreen_pause;
	const bool world_inv = !input.iscreen_active && !paused && input.world_inventory;
	const bool escave_inv = input.iscreen_active && !paused && input.escave_inventory;
	UiContextState state;
	state.cursor_context_active = input.iscreen_active || paused || world_inv;
	state.focus_navigation_allowed = input.iscreen_active && !paused;
	state.world_inventory_active = world_inv;
	state.inventory_secondary_allowed = world_inv || escave_inv;
	return state;
}

constexpr bool is_world_inventory_passthrough_action(std::string_view action) {
	return action == "menu_confirm" || action == "menu_secondary" || action == "menu_cancel" ||
		   action == "inventory" || action == "pause" || action == "fullscreen" ||
		   action == "screenshot" || action == "skip_text" || action == "frag_info" ||
		   action == "chat";
}

enum class PhysicalInputOwner {
	Idle,
	Gameplay,
	Ui,
};

struct PhysicalInputSlot {
	PhysicalInputOwner owner = PhysicalInputOwner::Idle;
	bool digital_down = false;
	bool digital_just_pressed = false;
};

// Tracks ownership and physical press edges per button/trigger independently so:
// 1) inputs already held for gameplay before UI opens (e.g. charging KiD or
//    holding throttle) are NOT synthetically released on inventory entry;
// 2) inputs pressed while any UI cursor context is active (menus, pause, or
//    world inventory) stay owned by UI and suppressed from gameplay (both
//    digital actions and trigger axes) until that specific physical input is
//    released, without suppressing other physical bindings of the same action;
// 3) UI edge detection tracks physical presses rather than context-filtered
//    action state, and the first snapshot after reset/reconnect/re-enable
//    primes held state without emitting phantom press edges.
template<std::size_t SlotCount> struct PhysicalInputOwnership {
	std::array<PhysicalInputSlot, SlotCount> slots{};
	bool primed = false;

	void reset() {
		slots.fill(PhysicalInputSlot{});
		primed = false;
	}

	void finish_frame() {
		primed = true;
	}

	void claim_ui_if_idle(std::size_t index, bool digital_active) {
		if (index >= SlotCount)
			return;
		PhysicalInputSlot &slot = slots[index];
		if (slot.owner == PhysicalInputOwner::Idle)
			slot.owner = PhysicalInputOwner::Ui;
		if (digital_active) {
			slot.digital_down = true;
			slot.digital_just_pressed = false;
		}
	}

	void update_slot(
		std::size_t index,
		bool ui_context_active,
		bool physical_active,
		bool digital_active,
		bool bound_to_ui
	) {
		if (index >= SlotCount)
			return;
		PhysicalInputSlot &slot = slots[index];
		if (!primed) {
			slot.digital_just_pressed = false;
			slot.digital_down = digital_active;
			if (!physical_active) {
				slot.owner = PhysicalInputOwner::Idle;
			} else {
				slot.owner = (ui_context_active && bound_to_ui) ? PhysicalInputOwner::Ui
																: PhysicalInputOwner::Gameplay;
			}
			return;
		}
		slot.digital_just_pressed = digital_active && !slot.digital_down;
		slot.digital_down = digital_active;
		if (!physical_active) {
			slot.owner = PhysicalInputOwner::Idle;
			return;
		}
		if (slot.owner == PhysicalInputOwner::Idle) {
			slot.owner = (ui_context_active && bound_to_ui) ? PhysicalInputOwner::Ui
															: PhysicalInputOwner::Gameplay;
		}
	}

	bool
	suppresses_gameplay(std::size_t index, bool world_inventory_active, bool bound_to_ui) const {
		if (index >= SlotCount)
			return false;
		const PhysicalInputOwner owner = slots[index].owner;
		if (owner == PhysicalInputOwner::Ui)
			return true;
		return owner == PhysicalInputOwner::Idle && world_inventory_active && bound_to_ui;
	}

	bool allows_inventory_ui(std::size_t index) const {
		if (index >= SlotCount)
			return false;
		return slots[index].owner != PhysicalInputOwner::Gameplay;
	}

	bool is_ui_pressed(std::size_t index, bool ignore_gameplay_owned) const {
		if (index >= SlotCount)
			return false;
		if (ignore_gameplay_owned && !allows_inventory_ui(index))
			return false;
		return slots[index].digital_down;
	}

	bool is_ui_just_pressed(std::size_t index, bool ignore_gameplay_owned) const {
		if (index >= SlotCount)
			return false;
		if (ignore_gameplay_owned && !allows_inventory_ui(index))
			return false;
		return slots[index].digital_just_pressed;
	}
};

struct MouseButtonTransition {
	bool press = false;
	bool release = false;
};

// Pairs every synthetic mouse press with a single release even when multiple
// physical bindings for the same UI action overlap.
struct MouseButtonHoldState {
	bool pressed = false;

	MouseButtonTransition update(bool allowed, bool just_pressed, bool any_held) {
		MouseButtonTransition transition;
		if (allowed && just_pressed && !pressed) {
			pressed = true;
			transition.press = true;
		}
		if (pressed && (!allowed || !any_held)) {
			pressed = false;
			transition.release = true;
		}
		return transition;
	}
};

} // namespace vangers::gamepad

#endif
