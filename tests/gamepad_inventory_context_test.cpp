#include "gamepad_ui_context.h"

#include <cstdio>

namespace {

using vangers::gamepad::evaluate_ui_context;
using vangers::gamepad::is_world_inventory_passthrough_action;
using vangers::gamepad::MouseButtonHoldState;
using vangers::gamepad::PhysicalInputOwner;
using vangers::gamepad::PhysicalInputOwnership;
using vangers::gamepad::UiContextInput;
using vangers::gamepad::UiContextState;

int failures = 0;

void check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "FAIL: %s\n", message);
		++failures;
	}
}

void prime_idle(PhysicalInputOwnership<4> &ownership, bool ui_context_active) {
	for (std::size_t slot = 0; slot < 4; ++slot)
		ownership.update_slot(slot, ui_context_active, false, false, true);
	ownership.finish_frame();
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

void test_opening_inventory_while_charging_kid_preserves_gameplay_hold() {
	constexpr std::size_t WEST = 0;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, false);

	// Player holds West (activate_kid) while driving before opening inventory.
	ownership.update_slot(WEST, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.slots[WEST].owner == PhysicalInputOwner::Gameplay,
		"button pressed while driving is owned by gameplay"
	);

	// World inventory opens while West is still held: must NOT synthesize release (no premature
	// jump) and must NOT trigger an inventory RMB click.
	ownership.update_slot(WEST, true, true, true, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(WEST, true, true),
		"pre-held KiD button is not suppressed when inventory opens"
	);
	check(
		!ownership.is_ui_just_pressed(WEST, true),
		"pre-held KiD button does not trigger inventory UI edge"
	);
	check(
		!ownership.is_ui_pressed(WEST, true),
		"pre-held KiD button does not hold inventory UI while still gameplay-owned"
	);

	// Releasing West returns it to Idle, after which pressing West inside inventory claims it for
	// UI.
	ownership.update_slot(WEST, true, false, false, true);
	ownership.finish_frame();
	check(ownership.slots[WEST].owner == PhysicalInputOwner::Idle, "release returns slot to idle");
	check(
		ownership.suppresses_gameplay(WEST, true, true),
		"idle UI-bound button inside inventory is suppressed before press"
	);
	ownership.update_slot(WEST, true, true, true, true);
	ownership.finish_frame();
	check(
		ownership.slots[WEST].owner == PhysicalInputOwner::Ui,
		"fresh press inside inventory is owned by UI"
	);
	check(ownership.suppresses_gameplay(WEST, true, true), "UI-owned press suppresses gameplay");
	check(ownership.is_ui_just_pressed(WEST, true), "fresh press inside inventory emits UI edge");
}

void test_gameplay_hold_through_inventory_to_pause_emits_no_phantom_click() {
	constexpr std::size_t SOUTH = 0;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, false);

	// 1. Hold South (open) during gameplay.
	ownership.update_slot(SOUTH, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.slots[SOUTH].owner == PhysicalInputOwner::Gameplay,
		"South pressed in gameplay is gameplay-owned"
	);

	// 2. Open world inventory without releasing South.
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.finish_frame();
	check(!ownership.is_ui_just_pressed(SOUTH, true), "no confirm edge in world inventory");
	check(
		!ownership.is_ui_pressed(SOUTH, true), "gameplay-owned South filtered in world inventory"
	);

	// 3. Enter Pause while still holding South (ui_context_active stays true).
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.finish_frame();
	check(
		!ownership.is_ui_just_pressed(SOUTH, false),
		"entering pause while still holding South must not emit a phantom click"
	);

	// 4. Release South on pause screen, then press it fresh to click a pause button.
	ownership.update_slot(SOUTH, true, false, false, true);
	ownership.finish_frame();
	check(!ownership.is_ui_pressed(SOUTH, false), "releasing South clears pressed state");
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.finish_frame();
	check(
		ownership.is_ui_just_pressed(SOUTH, false),
		"fresh press of South on pause screen triggers click"
	);
}

void test_pause_press_returning_to_world_and_inventory_stays_suppressed() {
	constexpr std::size_t SOUTH = 0;
	constexpr std::size_t WEST = 1;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, true);

	// Player presses South (e.g. clicking Resume) and West while in Pause (ui_context_active=true).
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.update_slot(WEST, true, true, true, true);
	ownership.finish_frame();
	check(
		ownership.slots[SOUTH].owner == PhysicalInputOwner::Ui, "South pressed in pause is UI-owned"
	);
	check(
		ownership.slots[WEST].owner == PhysicalInputOwner::Ui, "West pressed in pause is UI-owned"
	);

	// Pause closes into an open world inventory while South/West remain held: neither leaks into
	// gameplay (`open`/`activate_kid`) nor fires a second click.
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.update_slot(WEST, true, true, true, true);
	ownership.finish_frame();
	check(
		ownership.suppresses_gameplay(SOUTH, true, true),
		"pause-pressed South stays suppressed upon returning to world inventory"
	);
	check(
		ownership.suppresses_gameplay(WEST, true, true),
		"pause-pressed West stays suppressed upon returning to world inventory"
	);
	check(!ownership.is_ui_just_pressed(SOUTH, true), "no duplicate click on pause -> inventory");

	// Pause closes directly into world driving while South remains held: stays suppressed until
	// physically released.
	ownership.update_slot(SOUTH, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.suppresses_gameplay(SOUTH, false, true),
		"pause-pressed South stays suppressed upon returning to driving until released"
	);

	// Releasing South restores normal gameplay input.
	ownership.update_slot(SOUTH, false, false, false, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(SOUTH, false, true),
		"releasing pause-pressed South restores gameplay action"
	);
}

void test_reconnect_or_reenable_while_held_emits_no_phantom_edge() {
	constexpr std::size_t SOUTH = 0;
	constexpr std::size_t START = 1;
	constexpr std::size_t RIGHT_TRIGGER = 2;
	PhysicalInputOwnership<4> ownership;

	// After reset/reconnect/re-enable, first poll sees South, Start, and Right Trigger already
	// held inside a UI context: must NOT emit phantom press edges, and UI-bound inputs stay
	// UI-owned so they cannot leak into gameplay until released.
	ownership.reset();
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.update_slot(START, true, true, true, false);
	ownership.update_slot(RIGHT_TRIGGER, true, true, true, true);
	ownership.finish_frame();

	check(!ownership.is_ui_just_pressed(SOUTH, false), "priming held South emits no phantom click");
	check(!ownership.is_ui_just_pressed(START, false), "priming held Start emits no phantom pause");
	check(
		!ownership.is_ui_just_pressed(RIGHT_TRIGGER, true),
		"priming held trigger emits no phantom click"
	);
	check(
		ownership.suppresses_gameplay(SOUTH, false, true),
		"UI-primed South stays suppressed from gameplay until released"
	);
	check(
		ownership.suppresses_gameplay(RIGHT_TRIGGER, false, true),
		"UI-primed trigger stays suppressed from throttle until released"
	);

	// Continued hold on frame 2 also emits no edge.
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.update_slot(RIGHT_TRIGGER, true, true, true, true);
	ownership.finish_frame();
	check(!ownership.is_ui_just_pressed(SOUTH, false), "continued hold emits no edge");

	// Releasing and pressing fresh works normally.
	ownership.update_slot(SOUTH, true, false, false, true);
	ownership.finish_frame();
	ownership.update_slot(SOUTH, true, true, true, true);
	ownership.finish_frame();
	check(ownership.is_ui_just_pressed(SOUTH, false), "fresh press after release emits UI edge");
}

void test_multi_binding_rollover_and_trigger_axis_suppression() {
	constexpr std::size_t WEST = 0;
	constexpr std::size_t NORTH = 1;
	constexpr std::size_t RIGHT_TRIGGER = 2;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, true);

	// Configure menu_secondary = [west, north] and hold West inside inventory.
	ownership.update_slot(WEST, true, true, true, true);
	ownership.update_slot(NORTH, true, false, false, true);
	ownership.finish_frame();

	// Close inventory while holding West, then press North (fire_all) as a fresh gameplay press.
	ownership.update_slot(WEST, false, true, true, true);
	ownership.update_slot(NORTH, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.suppresses_gameplay(WEST, false, true),
		"West stays suppressed after inventory closes while still held"
	);
	check(
		!ownership.suppresses_gameplay(NORTH, false, true),
		"fresh North press is NOT suppressed by West being held across close"
	);

	// Releasing West while North stays held clears West independently.
	ownership.update_slot(WEST, false, false, false, true);
	ownership.update_slot(NORTH, false, true, true, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(WEST, false, true),
		"releasing West clears West suppression even while North remains held"
	);
	check(
		ownership.slots[NORTH].owner == PhysicalInputOwner::Gameplay,
		"North remains gameplay-owned independently"
	);

	// Trigger bound to menu_secondary pulled inside world inventory suppresses throttle axis
	// during the analog ramp, emits a single digital edge when crossing threshold, and stays
	// suppressed across close until fully released.
	check(
		ownership.suppresses_gameplay(RIGHT_TRIGGER, true, true),
		"UI-bound trigger is suppressed in world inventory even during analog ramp"
	);
	// Analog ramp (0.2 < 0.5): physical_active=true, digital_active=false.
	ownership.update_slot(RIGHT_TRIGGER, true, true, false, true);
	ownership.finish_frame();
	check(
		ownership.suppresses_gameplay(RIGHT_TRIGGER, true, true),
		"trigger suppresses throttle during analog ramp"
	);
	check(
		!ownership.is_ui_just_pressed(RIGHT_TRIGGER, true),
		"analog ramp below threshold does not fire UI click"
	);
	// Crosses threshold (0.6 >= 0.5): fires digital click once while keeping throttle suppressed.
	ownership.update_slot(RIGHT_TRIGGER, true, true, true, true);
	ownership.finish_frame();
	check(
		ownership.is_ui_just_pressed(RIGHT_TRIGGER, true),
		"crossing trigger threshold fires UI click edge"
	);
	ownership.update_slot(RIGHT_TRIGGER, false, true, true, true);
	ownership.finish_frame();
	check(
		!ownership.is_ui_just_pressed(RIGHT_TRIGGER, true),
		"holding trigger across close does not re-fire UI click"
	);
	check(
		ownership.suppresses_gameplay(RIGHT_TRIGGER, false, true),
		"trigger held across close keeps suppressing throttle axis until released"
	);
	ownership.update_slot(RIGHT_TRIGGER, false, false, false, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(RIGHT_TRIGGER, false, true),
		"releasing trigger restores throttle axis"
	);

	// Rebound trigger shared between UI and compass_next: partially pulled in inventory
	// (owner == Ui, below digital threshold) and pushed past threshold after closing UI
	// must stay suppressed from gameplay edge dispatch until physically released.
	ownership.update_slot(RIGHT_TRIGGER, true, true, false, true);
	ownership.finish_frame();
	ownership.update_slot(RIGHT_TRIGGER, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.is_ui_just_pressed(RIGHT_TRIGGER, false) &&
			ownership.suppresses_gameplay(RIGHT_TRIGGER, false, false),
		"UI-owned trigger crossing digital threshold after close must stay suppressed from gameplay"
	);
	ownership.update_slot(RIGHT_TRIGGER, false, false, false, true);
	ownership.finish_frame();
	ownership.update_slot(RIGHT_TRIGGER, false, true, true, true);
	ownership.finish_frame();
	check(
		ownership.is_ui_just_pressed(RIGHT_TRIGGER, false) &&
			!ownership.suppresses_gameplay(RIGHT_TRIGGER, false, false),
		"fresh trigger pull after release dispatches gameplay compass_next edge"
	);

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

void test_overlapping_bindings_emit_balanced_mouse_press_and_release() {
	constexpr std::size_t WEST = 0;
	constexpr std::size_t NORTH = 1;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, true);
	MouseButtonHoldState hold;

	auto step = [&](bool allowed, bool west_down, bool north_down) {
		ownership.update_slot(WEST, true, west_down, west_down, true);
		ownership.update_slot(NORTH, true, north_down, north_down, true);
		ownership.finish_frame();
		const bool just_pressed =
			ownership.is_ui_just_pressed(WEST, true) || ownership.is_ui_just_pressed(NORTH, true);
		const bool any_held =
			ownership.is_ui_pressed(WEST, true) || ownership.is_ui_pressed(NORTH, true);
		return hold.update(allowed, just_pressed, any_held);
	};

	const auto t1 = step(true, true, false);
	check(t1.press && !t1.release, "first binding press emits single mouse press");

	const auto t2 = step(true, true, true);
	check(
		!t2.press && !t2.release, "overlapping second binding press does not emit duplicate press"
	);

	const auto t3 = step(true, false, true);
	check(!t3.press && !t3.release, "releasing first binding while second held keeps button down");

	const auto t4 = step(true, false, false);
	check(!t4.press && t4.release, "releasing last held binding emits single mouse release");

	// Disabling context while pressed releases cleanly without re-pressing.
	const auto t5 = step(true, true, false);
	check(t5.press && !t5.release, "fresh press after full release emits mouse press");
	const auto t6 = step(false, true, false);
	check(!t6.press && t6.release, "context exit releases held mouse button");
}

void test_right_stick_cursor_axis_stays_suppressed_after_closing_inventory() {
	constexpr std::size_t LEFT_X = 0;
	constexpr std::size_t RIGHT_X = 1;
	constexpr std::size_t RIGHT_Y = 2;
	PhysicalInputOwnership<4> ownership;
	prime_idle(ownership, true);

	// Player moves cursor with right stick (cursor_x/cursor_y) while also steering with left stick
	// inside world inventory.
	ownership.update_slot(LEFT_X, true, true, false, false);
	ownership.update_slot(RIGHT_X, true, true, false, true);
	ownership.update_slot(RIGHT_Y, true, true, false, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(LEFT_X, true, false),
		"steering axis not bound to cursor stays available while inventory is open"
	);
	check(
		ownership.slots[RIGHT_X].owner == PhysicalInputOwner::Ui &&
			ownership.slots[RIGHT_Y].owner == PhysicalInputOwner::Ui,
		"right-stick cursor axes become UI-owned while moving cursor in inventory"
	);

	// Player closes world inventory while still tilting right stick: roll/rig must remain
	// suppressed until the stick returns to neutral.
	ownership.update_slot(RIGHT_X, false, true, false, true);
	ownership.update_slot(RIGHT_Y, false, true, false, true);
	ownership.finish_frame();
	check(
		ownership.suppresses_gameplay(RIGHT_X, false, true),
		"tilted right_x stays suppressed from roll after closing inventory"
	);
	check(
		ownership.suppresses_gameplay(RIGHT_Y, false, true),
		"tilted right_y stays suppressed from rig after closing inventory"
	);

	// Returning right stick to neutral clears UI ownership so fresh deflections drive roll/rig.
	ownership.update_slot(RIGHT_X, false, false, false, true);
	ownership.update_slot(RIGHT_Y, false, false, false, true);
	ownership.finish_frame();
	check(
		!ownership.suppresses_gameplay(RIGHT_X, false, true) &&
			!ownership.suppresses_gameplay(RIGHT_Y, false, true),
		"returning right stick to neutral restores roll and rig"
	);
	ownership.update_slot(RIGHT_X, false, true, false, true);
	ownership.finish_frame();
	check(
		ownership.slots[RIGHT_X].owner == PhysicalInputOwner::Gameplay &&
			!ownership.suppresses_gameplay(RIGHT_X, false, true),
		"fresh right-stick deflection in driving is gameplay-owned"
	);
}

} // namespace

int main() {
	test_driving_and_world_inventory_contexts();
	test_menu_escave_and_pause_precedence();
	test_opening_inventory_while_charging_kid_preserves_gameplay_hold();
	test_gameplay_hold_through_inventory_to_pause_emits_no_phantom_click();
	test_pause_press_returning_to_world_and_inventory_stays_suppressed();
	test_reconnect_or_reenable_while_held_emits_no_phantom_edge();
	test_multi_binding_rollover_and_trigger_axis_suppression();
	test_overlapping_bindings_emit_balanced_mouse_press_and_release();
	test_right_stick_cursor_axis_stays_suppressed_after_closing_inventory();
	return failures == 0 ? 0 : 1;
}
