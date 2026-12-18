#include "gamepad_ui_context.h"

#include <cstdio>

namespace {

using vangers::gamepad::evaluate_ui_context;
using vangers::gamepad::is_world_inventory_passthrough_action;
using vangers::gamepad::UiContextInput;
using vangers::gamepad::UiContextState;
using vangers::gamepad::WorldInventoryActionLatch;

int failures = 0;

void check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "FAIL: %s\n", message);
		++failures;
	}
}

void test_driving_and_world_inventory_contexts() {
	const UiContextState driving = evaluate_ui_context({});
	check(!driving.cursor_context_active, "driving disables gamepad cursor");
	check(!driving.focus_navigation_allowed, "driving disables focus navigation");
	check(!driving.world_inventory_active, "driving has no active world inventory");
	check(!driving.inventory_secondary_allowed, "driving disables inventory RMB");

	UiContextInput world_inv_input;
	world_inv_input.world_inventory = true;
	const UiContextState world_inv = evaluate_ui_context(world_inv_input);
	check(world_inv.cursor_context_active, "world inventory enables gamepad cursor");
	check(!world_inv.focus_navigation_allowed, "world inventory keeps cursor clicks over focus");
	check(world_inv.world_inventory_active, "world inventory reports active");
	check(world_inv.inventory_secondary_allowed, "world inventory enables inventory RMB");
}

void test_menu_escave_and_pause_precedence() {
	UiContextInput main_menu_input;
	main_menu_input.iscreen_active = true;
	const UiContextState main_menu = evaluate_ui_context(main_menu_input);
	check(main_menu.cursor_context_active, "main menu enables cursor");
	check(main_menu.focus_navigation_allowed, "main menu allows focus navigation");
	check(!main_menu.world_inventory_active, "main menu is not world inventory");
	check(!main_menu.inventory_secondary_allowed, "main menu does not trigger inventory RMB");

	UiContextInput escave_inv_input;
	escave_inv_input.iscreen_active = true;
	escave_inv_input.escave_inventory = true;
	const UiContextState escave_inv = evaluate_ui_context(escave_inv_input);
	check(escave_inv.cursor_context_active, "escave inventory enables cursor");
	check(escave_inv.focus_navigation_allowed, "escave inventory preserves shop focus navigation");
	check(!escave_inv.world_inventory_active, "escave inventory is distinct from world inventory");
	check(escave_inv.inventory_secondary_allowed, "escave inventory enables inventory RMB");

	UiContextInput world_pause_input;
	world_pause_input.world_pause = true;
	world_pause_input.world_inventory = true;
	const UiContextState world_pause = evaluate_ui_context(world_pause_input);
	check(world_pause.cursor_context_active, "pause over world inventory keeps cursor active");
	check(!world_pause.focus_navigation_allowed, "world pause menu disables focus navigation");
	check(!world_pause.world_inventory_active, "world pause takes precedence over world inventory");
	check(!world_pause.inventory_secondary_allowed, "world pause disables inventory RMB");

	UiContextInput escave_pause_input;
	escave_pause_input.iscreen_active = true;
	escave_pause_input.iscreen_pause = true;
	escave_pause_input.escave_inventory = true;
	const UiContextState escave_pause = evaluate_ui_context(escave_pause_input);
	check(escave_pause.cursor_context_active, "escave pause keeps cursor active");
	check(!escave_pause.focus_navigation_allowed, "escave pause disables focus navigation");
	check(!escave_pause.inventory_secondary_allowed, "escave pause disables inventory RMB");
}

void test_world_inventory_button_latch_and_passthrough() {
	WorldInventoryActionLatch latch;

	// While world inventory is open, all three UI actions are suppressed from gameplay.
	check(latch.suppresses_confirm(true), "open world inventory suppresses confirm binding");
	check(latch.suppresses_secondary(true), "open world inventory suppresses secondary binding");
	check(latch.suppresses_cancel(true), "open world inventory suppresses cancel binding");

	// Press B (cancel) and X (secondary) inside world inventory, then inventory closes while held.
	latch.update(true, false, true, true);
	latch.update(false, false, true, true);
	check(!latch.suppresses_confirm(false), "unheld confirm is unsuppressed after close");
	check(
		latch.suppresses_secondary(false),
		"held secondary stays suppressed after world inventory closes"
	);
	check(
		latch.suppresses_cancel(false), "held cancel stays suppressed after world inventory closes"
	);

	// Releasing the buttons clears the latch immediately.
	latch.update(false, false, false, false);
	check(!latch.suppresses_secondary(false), "releasing secondary restores gameplay binding");
	check(!latch.suppresses_cancel(false), "releasing cancel restores gameplay binding");

	// Pressing outside world inventory never latches.
	latch.update(false, true, true, true);
	check(!latch.suppresses_confirm(false), "confirm pressed outside inventory is not latched");
	check(!latch.suppresses_secondary(false), "secondary pressed outside inventory is not latched");
	check(!latch.suppresses_cancel(false), "cancel pressed outside inventory is not latched");

	// Verify passthrough vs suppressed gameplay actions.
	check(is_world_inventory_passthrough_action("inventory"), "inventory toggle passes through");
	check(is_world_inventory_passthrough_action("pause"), "pause passes through");
	check(is_world_inventory_passthrough_action("menu_secondary"), "menu_secondary passes through");
	check(!is_world_inventory_passthrough_action("open"), "open is suppressed when sharing button");
	check(
		!is_world_inventory_passthrough_action("activate_kid"),
		"activate_kid is suppressed when sharing button"
	);
	check(
		!is_world_inventory_passthrough_action("handbrake"),
		"handbrake is suppressed when sharing button"
	);
}

} // namespace

int main() {
	test_driving_and_world_inventory_contexts();
	test_menu_escave_and_pause_precedence();
	test_world_inventory_button_latch_and_passthrough();
	return failures == 0 ? 0 : 1;
}
