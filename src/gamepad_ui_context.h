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
	Inventory,
};

// Tracks ownership per physical button/trigger independently so:
// 1) inputs already held for gameplay before world inventory opens (e.g. charging KiD
//    or holding throttle) are NOT synthetically released on inventory entry;
// 2) inputs pressed while world inventory is active stay suppressed from gameplay
//    (both digital actions and trigger axes) until that specific physical input is
//    released, without suppressing other physical bindings of the same UI action.
template<std::size_t SlotCount> struct PhysicalInputOwnership {
	std::array<PhysicalInputOwner, SlotCount> slots{};

	void reset() {
		slots.fill(PhysicalInputOwner::Idle);
	}

	void update_slot(
		std::size_t index,
		bool world_inventory_active,
		bool physical_active,
		bool bound_to_inventory_ui
	) {
		if (index >= SlotCount)
			return;
		if (!physical_active) {
			slots[index] = PhysicalInputOwner::Idle;
			return;
		}
		if (slots[index] == PhysicalInputOwner::Idle) {
			slots[index] = (world_inventory_active && bound_to_inventory_ui)
							   ? PhysicalInputOwner::Inventory
							   : PhysicalInputOwner::Gameplay;
		}
	}

	bool suppresses_gameplay(
		std::size_t index,
		bool world_inventory_active,
		bool bound_to_inventory_ui
	) const {
		if (index >= SlotCount)
			return false;
		if (slots[index] == PhysicalInputOwner::Inventory)
			return true;
		return slots[index] == PhysicalInputOwner::Idle && world_inventory_active &&
			   bound_to_inventory_ui;
	}

	bool allows_inventory_ui(std::size_t index) const {
		if (index >= SlotCount)
			return false;
		return slots[index] != PhysicalInputOwner::Gameplay;
	}
};

} // namespace vangers::gamepad

#endif
