#ifndef VANGERS_GAMEPAD_UI_CONTEXT_H
#define VANGERS_GAMEPAD_UI_CONTEXT_H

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

// Tracks world-inventory UI buttons so buttons held while closing world
// inventory stay suppressed from gameplay actions until physically released.
struct WorldInventoryActionLatch {
	bool confirm_latched = false;
	bool secondary_latched = false;
	bool cancel_latched = false;

	void reset() {
		confirm_latched = false;
		secondary_latched = false;
		cancel_latched = false;
	}

	void
	update(bool world_inventory_active, bool confirm_down, bool secondary_down, bool cancel_down) {
		if (!confirm_down)
			confirm_latched = false;
		else if (world_inventory_active)
			confirm_latched = true;

		if (!secondary_down)
			secondary_latched = false;
		else if (world_inventory_active)
			secondary_latched = true;

		if (!cancel_down)
			cancel_latched = false;
		else if (world_inventory_active)
			cancel_latched = true;
	}

	bool suppresses_confirm(bool world_inventory_active) const {
		return world_inventory_active || confirm_latched;
	}

	bool suppresses_secondary(bool world_inventory_active) const {
		return world_inventory_active || secondary_latched;
	}

	bool suppresses_cancel(bool world_inventory_active) const {
		return world_inventory_active || cancel_latched;
	}
};

} // namespace vangers::gamepad

#endif
