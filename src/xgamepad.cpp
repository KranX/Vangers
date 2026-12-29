#include "xgamepad.h"

#include "gamepad_menu_stick.h"
#include "gamepad_ui_context.h"
#include "settings/gamepad_mapping.h"
#include "settings/settings.h"

#include "xglobal.h"
#include "xgraph.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>

void xtRegisterSysMsgFnc(void (*fPtr)(SDL_Event *), int id);
bool aciGamepadWorldInventoryActive();
bool aciGamepadEscaveInventoryActive();
void aciGamepadCloseWorldInventory();
bool aciGamepadCycleCompass(bool shared_with_frag_info);
bool iScreenInputStringActive();

extern int iScreenActive;
extern int iPause;
extern int Pause;
extern int iChatON;

namespace {

constexpr int XGAMEPAD_SYSOBJ_ID = 0x05;
constexpr float CURSOR_PIXELS_PER_SECOND = 600.0f;
constexpr SDL_KeyboardID XGAMEPAD_VIRTUAL_KEYBOARD_ID = std::numeric_limits<SDL_KeyboardID>::max();
constexpr SDL_JoystickID XGAMEPAD_VIRTUAL_JOYSTICK_ID = std::numeric_limits<SDL_JoystickID>::max();
constexpr std::size_t PHYSICAL_INPUT_SLOT_COUNT =
	static_cast<std::size_t>(SDL_GAMEPAD_BUTTON_COUNT) +
	static_cast<std::size_t>(SDL_GAMEPAD_AXIS_COUNT);

SDL_Gamepad *active_gamepad = nullptr;
SDL_JoystickID active_gamepad_id = 0;
bool gamepad_initialized = false;
bool message_handler_registered = false;
bool quant_registered = false;
vangers::gamepad::MouseButtonHoldState confirm_mouse_hold;
vangers::gamepad::MouseButtonHoldState secondary_mouse_hold;
bool focus_navigation_active = false;
vangers::gamepad::MenuStickNavigator menu_stick_navigator;
vangers::gamepad::PhysicalInputOwnership<PHYSICAL_INPUT_SLOT_COUNT> physical_input_ownership;
Uint64 previous_cursor_time = 0;
float cursor_remainder_x = 0.0f;
float cursor_remainder_y = 0.0f;

const vangers::settings::GameSettings &current_settings() {
	auto &manager = vangers::settings::settings_manager();
	if (!manager.is_loaded())
		manager.load();
	return manager.get();
}

bool controller_enabled() {
	return current_settings().input.controller.enabled;
}

vangers::gamepad::UiContextState current_ui_context() {
	return vangers::gamepad::evaluate_ui_context(
		{
			iScreenActive != 0,
			Pause != 0,
			iPause != 0,
			aciGamepadWorldInventoryActive(),
			aciGamepadEscaveInventoryActive(),
		}
	);
}

bool gamepad_cursor_context_active() {
	return current_ui_context().cursor_context_active;
}

bool text_input_or_rebind_active() {
	return SDL_TextInputActive(XGR_Obj.get_window()) || iScreenInputStringActive();
}

void release_confirm() {
	if (!confirm_mouse_hold.pressed)
		return;
	if (XGR_MouseObj.flags & XGM_INIT) {
		XGR_MouseUnPress(XGM_LEFT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	}
	confirm_mouse_hold.pressed = false;
}

void release_secondary() {
	if (!secondary_mouse_hold.pressed)
		return;
	if (XGR_MouseObj.flags & XGM_INIT) {
		XGR_MouseUnPress(XGM_RIGHT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	}
	secondary_mouse_hold.pressed = false;
}

void reset_ui_actions() {
	release_confirm();
	release_secondary();
	focus_navigation_active = false;
	menu_stick_navigator.reset();
	physical_input_ownership.reset();
}

void close_active_gamepad() {
	reset_ui_actions();
	if (active_gamepad)
		SDL_CloseGamepad(active_gamepad);
	active_gamepad = nullptr;
	active_gamepad_id = 0;
}

bool open_gamepad(SDL_JoystickID instance_id) {
	if (active_gamepad || !SDL_IsGamepad(instance_id))
		return false;

	SDL_Gamepad *opened = SDL_OpenGamepad(instance_id);
	if (!opened)
		return false;

	active_gamepad = opened;
	active_gamepad_id = SDL_GetGamepadID(opened);
	physical_input_ownership.reset();
	const char *name = SDL_GetGamepadName(opened);
	std::printf(
		"Gamepad '%u' opened: '%s'\n",
		static_cast<unsigned>(active_gamepad_id),
		name ? name : "unknown"
	);
	return true;
}

bool open_first_gamepad() {
	int count = 0;
	SDL_JoystickID *gamepads = SDL_GetGamepads(&count);
	if (!gamepads)
		return false;

	bool opened = false;
	for (int i = 0; i < count && !opened; ++i)
		opened = open_gamepad(gamepads[i]);
	SDL_free(gamepads);
	return opened;
}

std::size_t button_slot(SDL_GamepadButton button) {
	return static_cast<std::size_t>(button);
}

std::optional<std::size_t> axis_slot(SDL_GamepadAxis axis) {
	if (axis < 0 || axis >= SDL_GAMEPAD_AXIS_COUNT)
		return std::nullopt;
	return static_cast<std::size_t>(SDL_GAMEPAD_BUTTON_COUNT) + static_cast<std::size_t>(axis);
}

bool action_has_binding(std::string_view action, std::string_view binding_name) {
	const auto &bindings = current_settings().input.sdl_gamepad.bindings;
	const auto action_bindings = bindings.find(std::string(action));
	if (action_bindings == bindings.end())
		return false;

	for (const std::string &name : action_bindings->second) {
		if (name == binding_name)
			return true;
	}
	return false;
}

bool action_has_button(std::string_view action, SDL_GamepadButton button) {
	const auto &bindings = current_settings().input.sdl_gamepad.bindings;
	const auto action_bindings = bindings.find(std::string(action));
	if (action_bindings == bindings.end())
		return false;

	for (const std::string &name : action_bindings->second) {
		if (vangers::settings::gamepad_button_from_name(name) == button)
			return true;
	}
	return false;
}

bool slot_matches_action(std::string_view action, std::size_t slot) {
	const auto &bindings = current_settings().input.sdl_gamepad.bindings;
	const auto action_bindings = bindings.find(std::string(action));
	if (action_bindings == bindings.end())
		return false;

	for (const std::string &name : action_bindings->second) {
		if (const auto button = vangers::settings::gamepad_button_from_name(name)) {
			if (button_slot(*button) == slot)
				return true;
		} else if (const auto axis = vangers::settings::gamepad_axis_from_name(name);
			axis && vangers::settings::gamepad_axis_is_trigger(*axis)) {
			if (axis_slot(*axis) == slot)
				return true;
		}
	}
	return false;
}

bool binding_bound_to_world_inventory_ui(std::string_view binding_name) {
	return action_has_binding("menu_confirm", binding_name) ||
		   action_has_binding("menu_secondary", binding_name) ||
		   action_has_binding("menu_cancel", binding_name);
}

bool button_bound_to_world_inventory_ui(SDL_GamepadButton button) {
	return action_has_button("menu_confirm", button) ||
		   action_has_button("menu_secondary", button) || action_has_button("menu_cancel", button);
}

bool axis_bound_to_cursor(SDL_GamepadAxis axis) {
	const auto &axes = current_settings().input.sdl_gamepad.axes;
	for (const char *logical_axis : {"cursor_x", "cursor_y"}) {
		const auto binding = axes.find(logical_axis);
		if (binding != axes.end() &&
			vangers::settings::gamepad_axis_from_name(binding->second.axis) == axis) {
			return true;
		}
	}
	return false;
}

bool axis_bound_to_ui(SDL_GamepadAxis axis) {
	if (axis_bound_to_cursor(axis))
		return true;
	const auto name = vangers::settings::gamepad_axis_name(axis);
	return name && binding_bound_to_world_inventory_ui(*name);
}

bool raw_button_pressed(SDL_GamepadButton button) {
	return active_gamepad && controller_enabled() && SDL_GamepadHasButton(active_gamepad, button) &&
		   SDL_GetGamepadButton(active_gamepad, button);
}

float axis_value(SDL_GamepadAxis axis, bool inverted) {
	if (!active_gamepad || !SDL_GamepadHasAxis(active_gamepad, axis))
		return 0.0f;
	const auto &settings = current_settings().input.sdl_gamepad;
	return vangers::settings::normalize_gamepad_axis(
		SDL_GetGamepadAxis(active_gamepad, axis),
		axis,
		settings.stick_deadzone,
		settings.trigger_deadzone,
		inverted
	);
}

void update_physical_input_ownership(bool ui_context_active, bool chat_active, bool defer_buttons) {
	const bool ownership_active = ui_context_active || chat_active;
	for (int index = 0; index < SDL_GAMEPAD_BUTTON_COUNT; ++index) {
		const auto button = static_cast<SDL_GamepadButton>(index);
		const bool pressed =
			defer_buttons ? physical_input_ownership.is_ui_pressed(button_slot(button), false)
						  : raw_button_pressed(button);
		physical_input_ownership.update_slot(
			button_slot(button),
			ownership_active,
			pressed,
			pressed,
			chat_active || button_bound_to_world_inventory_ui(button)
		);
	}
	for (int index = 0; index < SDL_GAMEPAD_AXIS_COUNT; ++index) {
		const auto axis = static_cast<SDL_GamepadAxis>(index);
		if (const auto slot = axis_slot(axis)) {
			const float value = axis_value(axis, false);
			const bool is_trigger = vangers::settings::gamepad_axis_is_trigger(axis);
			physical_input_ownership.update_slot(
				*slot,
				ownership_active,
				std::abs(value) > 0.0f,
				is_trigger && vangers::settings::gamepad_trigger_pressed(value),
				chat_active || axis_bound_to_ui(axis)
			);
		}
	}
	physical_input_ownership.finish_frame();
}

bool button_suppressed_for_gameplay(SDL_GamepadButton button, bool world_inventory_active) {
	return physical_input_ownership.suppresses_gameplay(
		button_slot(button), world_inventory_active, button_bound_to_world_inventory_ui(button)
	);
}

bool axis_suppressed_for_gameplay(SDL_GamepadAxis axis, bool world_inventory_active) {
	const auto slot = axis_slot(axis);
	if (!slot)
		return false;
	return physical_input_ownership.suppresses_gameplay(
		*slot, world_inventory_active, axis_bound_to_ui(axis)
	);
}

std::optional<std::size_t> ui_action_slot(
	std::string_view action,
	bool ignore_gameplay_owned,
	bool edge_only,
	std::optional<std::size_t> excluded_a = std::nullopt,
	std::optional<std::size_t> excluded_b = std::nullopt,
	bool ignore_ui_owned = false
) {
	if (!active_gamepad || !controller_enabled())
		return std::nullopt;

	const auto &settings = current_settings().input.sdl_gamepad;
	const auto action_bindings = settings.bindings.find(std::string(action));
	if (action_bindings == settings.bindings.end())
		return std::nullopt;

	for (const std::string &name : action_bindings->second) {
		std::optional<std::size_t> slot;
		if (const auto button = vangers::settings::gamepad_button_from_name(name)) {
			slot = button_slot(*button);
		} else if (const auto axis = vangers::settings::gamepad_axis_from_name(name);
			axis && vangers::settings::gamepad_axis_is_trigger(*axis)) {
			slot = axis_slot(*axis);
		}
		if (!slot || slot == excluded_a || slot == excluded_b)
			continue;
		if (ignore_ui_owned && physical_input_ownership.suppresses_gameplay(*slot, false, false))
			continue;
		const bool matched =
			edge_only ? physical_input_ownership.is_ui_just_pressed(*slot, ignore_gameplay_owned)
					  : physical_input_ownership.is_ui_pressed(*slot, ignore_gameplay_owned);
		if (matched)
			return slot;
	}
	return std::nullopt;
}

void push_key_event(SDL_Scancode scancode, SDL_Keycode keycode, XGamepadKeySink emit) {
	SDL_Event event;
	SDL_zero(event);
	event.type = SDL_EVENT_KEY_DOWN;
	event.key.timestamp = SDL_GetTicksNS();
	event.key.which = XGAMEPAD_VIRTUAL_KEYBOARD_ID;
	event.key.scancode = scancode;
	event.key.key = keycode;
	event.key.down = true;
	if (emit)
		emit(&event);
	else
		SDL_PushEvent(&event);
}

void push_virtual_gamepad_button(SDL_GamepadButton button) {
	SDL_Event event;
	SDL_zero(event);
	event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
	event.gbutton.timestamp = SDL_GetTicksNS();
	event.gbutton.which = XGAMEPAD_VIRTUAL_JOYSTICK_ID;
	event.gbutton.button = static_cast<Uint8>(button);
	event.gbutton.down = true;
	SDL_PushEvent(&event);
}

bool gamepad_navigation_pressed() {
	for (const auto button : {SDL_GAMEPAD_BUTTON_DPAD_UP,
			 SDL_GAMEPAD_BUTTON_DPAD_DOWN,
			 SDL_GAMEPAD_BUTTON_DPAD_LEFT,
			 SDL_GAMEPAD_BUTTON_DPAD_RIGHT}) {
		if (physical_input_ownership.is_ui_pressed(button_slot(button), false))
			return true;
	}
	return false;
}

void update_ui_actions(
	bool cursor_visible,
	const vangers::gamepad::UiContextState &context,
	bool actions_enabled,
	XGamepadKeySink emit = nullptr
) {
	if (!cursor_visible || !context.focus_navigation_allowed)
		focus_navigation_active = false;
	else if (gamepad_navigation_pressed() || menu_stick_navigator.held_direction.has_value())
		focus_navigation_active = true;

	const bool world_inventory_cursor = cursor_visible && context.world_inventory_active;
	const bool confirm = ui_action_slot("menu_confirm", world_inventory_cursor, false).has_value();
	const auto confirm_edge = (actions_enabled && cursor_visible)
								  ? ui_action_slot("menu_confirm", world_inventory_cursor, true)
								  : std::nullopt;
	bool confirm_consumed = false;
	if (confirm_edge && focus_navigation_active) {
		push_key_event(SDL_SCANCODE_RETURN, SDLK_RETURN, emit);
		confirm_consumed = true;
	}
	const auto confirm_transition = confirm_mouse_hold.update(
		actions_enabled && cursor_visible && !focus_navigation_active,
		confirm_edge.has_value(),
		confirm
	);
	if (confirm_transition.press) {
		XGR_MousePress(XGM_LEFT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
		confirm_consumed = true;
	}
	if (confirm_transition.release && (XGR_MouseObj.flags & XGM_INIT))
		XGR_MouseUnPress(XGM_LEFT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	const std::optional<std::size_t> confirm_claimed =
		confirm_consumed ? confirm_edge : std::nullopt;

	const bool secondary_allowed =
		actions_enabled && cursor_visible && context.inventory_secondary_allowed;
	const bool secondary =
		ui_action_slot("menu_secondary", world_inventory_cursor, false, confirm_claimed)
			.has_value();
	const auto secondary_edge =
		secondary_allowed
			? ui_action_slot("menu_secondary", world_inventory_cursor, true, confirm_claimed)
			: std::nullopt;
	const auto secondary_transition =
		secondary_mouse_hold.update(secondary_allowed, secondary_edge.has_value(), secondary);
	if (secondary_transition.press)
		XGR_MousePress(XGM_RIGHT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	if (secondary_transition.release && (XGR_MouseObj.flags & XGM_INIT))
		XGR_MouseUnPress(XGM_RIGHT_BUTTON, 0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
	const std::optional<std::size_t> secondary_claimed =
		secondary_transition.press ? secondary_edge : std::nullopt;

	const auto cancel_edge =
		(actions_enabled && world_inventory_cursor)
			? ui_action_slot(
				  "menu_cancel", world_inventory_cursor, true, confirm_claimed, secondary_claimed
			  )
			: std::nullopt;
	if (cancel_edge)
		aciGamepadCloseWorldInventory();

	const bool pause_just_pressed = ui_action_slot("pause", false, true).has_value();
	if (actions_enabled && pause_just_pressed)
		push_key_event(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, emit);

	if (actions_enabled && !context.cursor_context_active) {
		if (const auto compass_slot =
				ui_action_slot("compass_next", false, true, std::nullopt, std::nullopt, true)) {
			aciGamepadCycleCompass(slot_matches_action("frag_info", *compass_slot));
		}
	}
}

void handle_gamepad_event(SDL_Event *event) {
	if (!gamepad_initialized)
		return;

	switch (event->type) {
	case SDL_EVENT_GAMEPAD_ADDED:
		if (!active_gamepad)
			open_gamepad(event->gdevice.which);
		break;
	case SDL_EVENT_GAMEPAD_REMOVED:
		if (event->gdevice.which == active_gamepad_id) {
			close_active_gamepad();
			open_first_gamepad();
		}
		break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		if (event->gbutton.which == active_gamepad_id && controller_enabled() &&
			(iChatON != 0 || text_input_or_rebind_active())) {
			physical_input_ownership.claim_ui_if_idle(
				button_slot(static_cast<SDL_GamepadButton>(event->gbutton.button)), true
			);
		}
		if ((event->gbutton.which == active_gamepad_id ||
				event->gbutton.which == XGAMEPAD_VIRTUAL_JOYSTICK_ID) &&
			current_ui_context().focus_navigation_allowed && XGamepadIsControllingCursor() &&
			!text_input_or_rebind_active()) {
			switch (event->gbutton.button) {
			case SDL_GAMEPAD_BUTTON_DPAD_UP:
			case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
			case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
			case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
				focus_navigation_active = true;
				break;
			default:
				break;
			}
		}
		break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		if (event->gaxis.which == active_gamepad_id && controller_enabled() &&
			(iChatON != 0 || text_input_or_rebind_active())) {
			const auto axis = static_cast<SDL_GamepadAxis>(event->gaxis.axis);
			if (const auto slot = axis_slot(axis)) {
				const auto &settings = current_settings().input.sdl_gamepad;
				const float value = vangers::settings::normalize_gamepad_axis(
					event->gaxis.value,
					axis,
					settings.stick_deadzone,
					settings.trigger_deadzone,
					false
				);
				if (std::abs(value) > 0.0f) {
					const bool is_trigger = vangers::settings::gamepad_axis_is_trigger(axis);
					physical_input_ownership.claim_ui_if_idle(
						*slot, is_trigger && vangers::settings::gamepad_trigger_pressed(value)
					);
				}
			}
		}
		break;
	case SDL_EVENT_MOUSE_MOTION:
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		focus_navigation_active = false;
		break;
	default:
		break;
	}
}

void update_gamepad_cursor(Uint64 now, bool cursor_visible) {
	const Uint64 elapsed = previous_cursor_time ? now - previous_cursor_time : 0;
	previous_cursor_time = now;
	if (!cursor_visible) {
		cursor_remainder_x = 0.0f;
		cursor_remainder_y = 0.0f;
		return;
	}

	const float x_axis = XGamepadAxisValue("cursor_x");
	const float y_axis = XGamepadAxisValue("cursor_y");
	if (x_axis == 0.0f && y_axis == 0.0f) {
		cursor_remainder_x = 0.0f;
		cursor_remainder_y = 0.0f;
		return;
	}
	focus_navigation_active = false;

	const float seconds = static_cast<float>(std::min<Uint64>(elapsed, 100)) / 1000.0f;
	const float resolution_scale = std::max(1.0f, static_cast<float>(XGR_MAXX) / 800.0f);
	const float speed = CURSOR_PIXELS_PER_SECOND *
						current_settings().input.controller.cursor_speed * resolution_scale;
	cursor_remainder_x += x_axis * speed * seconds;
	cursor_remainder_y += y_axis * speed * seconds;

	const int step_x = static_cast<int>(cursor_remainder_x);
	const int step_y = static_cast<int>(cursor_remainder_y);
	if (!step_x && !step_y)
		return;
	cursor_remainder_x -= static_cast<float>(step_x);
	cursor_remainder_y -= static_cast<float>(step_y);

	const int current_x = XGR_MouseObj.PosX + XGR_MouseObj.SpotX;
	const int current_y = XGR_MouseObj.PosY + XGR_MouseObj.SpotY;
	const int next_x = std::clamp(current_x + step_x, 0, XGR_MAXX - 1);
	const int next_y = std::clamp(current_y + step_y, 0, XGR_MAXY - 1);
	XGR_MouseSetPos(next_x, next_y);
	XGR_MouseObj.MovementX = next_x - current_x;
	XGR_MouseObj.MovementY = next_y - current_y;
	XGR_MouseMove(0, XGR_MouseObj.PosX, XGR_MouseObj.PosY);
}

// Sample menu motion after both SDL and the pending message buffer have
// delivered their button edges. A release ends a drag before this step,
// without delaying the cursor until the next presentation.
void update_menu_cursor() {
	if (iScreenActive)
		update_gamepad_cursor(SDL_GetTicks(), XGamepadIsControllingCursor());
}

void update_gamepad_input() {
	const Uint64 now = SDL_GetTicks();

	if (!gamepad_initialized || !active_gamepad || !controller_enabled()) {
		previous_cursor_time = now;
		reset_ui_actions();
		cursor_remainder_x = 0.0f;
		cursor_remainder_y = 0.0f;
		return;
	}

	SDL_UpdateGamepads();
	const auto context = current_ui_context();
	const bool text_input_active = text_input_or_rebind_active();
	const bool cursor_active = context.cursor_context_active && XGR_MouseVisible();
	const bool focus_nav_allowed = cursor_active && context.focus_navigation_allowed;
	// A snapshot sees the end of the pump, not the order of its presses.
	// With queued menu input, leave button transitions to XGamepadMenuButton.
	// Still prime reconnects and reconcile held state on quiet frames.
	const bool defer_buttons =
		iScreenActive && cursor_active && physical_input_ownership.primed && !iChatON &&
		!text_input_active &&
		((XMsgBuf && XMsgBuf->Size) ||
			SDL_HasEvents(SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_EVENT_GAMEPAD_BUTTON_UP));
	update_physical_input_ownership(cursor_active, iChatON != 0, defer_buttons);
	if (!iScreenActive)
		update_gamepad_cursor(now, cursor_active);
	if (const auto direction = menu_stick_navigator.update(
			axis_bound_to_cursor(SDL_GAMEPAD_AXIS_LEFTX)
				? 0.0f
				: axis_value(SDL_GAMEPAD_AXIS_LEFTX, false),
			axis_bound_to_cursor(SDL_GAMEPAD_AXIS_LEFTY)
				? 0.0f
				: axis_value(SDL_GAMEPAD_AXIS_LEFTY, false),
			now,
			focus_nav_allowed && !text_input_active
		)) {
		focus_navigation_active = true;
		push_virtual_gamepad_button(*direction);
	}
	update_ui_actions(cursor_active, context, !text_input_active);
}

} // namespace

void XGamepadMenuButton(const SDL_GamepadButtonEvent &event, XGamepadKeySink emit) {
	if (!iScreenActive || event.which != active_gamepad_id ||
		event.button >= SDL_GAMEPAD_BUTTON_COUNT || !physical_input_ownership.primed ||
		!XGamepadIsControllingCursor() || iChatON || text_input_or_rebind_active())
		return;
	const auto button = static_cast<SDL_GamepadButton>(event.button);
	const auto slot = button_slot(button);
	const bool down = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
	if (physical_input_ownership.is_ui_pressed(slot, false) == down)
		return;

	// Only this physical edge can generate a new action. Earlier edges and
	// the sampled trigger axes have already been consumed.
	for (auto &input : physical_input_ownership.slots)
		input.digital_just_pressed = false;
	physical_input_ownership.update_slot(
		slot, true, down, down, button_bound_to_world_inventory_ui(button)
	);
	update_ui_actions(true, current_ui_context(), true, emit);
}

bool XGamepadInit() {
	if (gamepad_initialized)
		return active_gamepad != nullptr;
	if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
		std::fprintf(stderr, "Unable to initialize SDL gamepads: %s\n", SDL_GetError());
		return false;
	}

	gamepad_initialized = true;
	previous_cursor_time = SDL_GetTicks();
	cursor_remainder_x = 0.0f;
	cursor_remainder_y = 0.0f;
	SDL_SetGamepadEventsEnabled(true);
	if (!message_handler_registered) {
		xtRegisterSysMsgFnc(handle_gamepad_event, XGAMEPAD_SYSOBJ_ID);
		message_handler_registered = true;
	}
	if (!quant_registered) {
		xtRegisterSysQuant(update_gamepad_input, XGAMEPAD_SYSOBJ_ID, update_menu_cursor);
		quant_registered = true;
	}
	open_first_gamepad();
	return active_gamepad != nullptr;
}

void XGamepadCleanup() {
	if (!gamepad_initialized)
		return;
	close_active_gamepad();
	if (quant_registered) {
		xtUnRegisterSysQuant(XGAMEPAD_SYSOBJ_ID);
		quant_registered = false;
	}
	previous_cursor_time = 0;
	cursor_remainder_x = 0.0f;
	cursor_remainder_y = 0.0f;
	gamepad_initialized = false;
	SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

bool XGamepadIsAvailable() {
	return active_gamepad != nullptr;
}

bool XGamepadActionPressed(std::string_view action) {
	if (!active_gamepad || !controller_enabled())
		return false;

	const auto &settings = current_settings().input.sdl_gamepad;
	const auto action_bindings = settings.bindings.find(std::string(action));
	if (action_bindings == settings.bindings.end())
		return false;

	const bool world_inventory_cursor =
		current_ui_context().world_inventory_active && XGR_MouseVisible();
	const bool check_suppression = !vangers::gamepad::is_world_inventory_passthrough_action(action);

	for (const std::string &name : action_bindings->second) {
		if (const auto button = vangers::settings::gamepad_button_from_name(name)) {
			if (check_suppression &&
				button_suppressed_for_gameplay(*button, world_inventory_cursor))
				continue;
			if (raw_button_pressed(*button)) {
				return true;
			}
			continue;
		}
		const auto axis = vangers::settings::gamepad_axis_from_name(name);
		if (axis && vangers::settings::gamepad_axis_is_trigger(*axis)) {
			if (check_suppression && axis_suppressed_for_gameplay(*axis, world_inventory_cursor))
				continue;
			if (vangers::settings::gamepad_trigger_pressed(axis_value(*axis, false)))
				return true;
		}
	}
	return false;
}

bool XGamepadButtonPressed(SDL_GamepadButton button) {
	if (!raw_button_pressed(button))
		return false;
	const bool world_inventory_cursor =
		current_ui_context().world_inventory_active && XGR_MouseVisible();
	return !button_suppressed_for_gameplay(button, world_inventory_cursor);
}

bool XGamepadButtonMatchesAction(std::string_view action, SDL_GamepadButton button) {
	return active_gamepad && controller_enabled() && action_has_button(action, button);
}

bool XGamepadOwnsEvent(const SDL_Event &event) {
	// Configuration must still see the connected device while gameplay input is
	// disabled, otherwise the controls screen cannot bind a button before the
	// controller option is enabled again.
	if (!active_gamepad)
		return false;
	if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
		return event.gbutton.which == active_gamepad_id ||
			   (controller_enabled() && event.gbutton.which == XGAMEPAD_VIRTUAL_JOYSTICK_ID);
	}
	return false;
}

bool XGamepadGeneratedKeyEvent(const SDL_Event &event) {
	return (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
		   event.key.which == XGAMEPAD_VIRTUAL_KEYBOARD_ID;
}

bool XGamepadGeneratedButtonEvent(const SDL_Event &event) {
	return (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
			   event.type == SDL_EVENT_GAMEPAD_BUTTON_UP) &&
		   event.gbutton.which == XGAMEPAD_VIRTUAL_JOYSTICK_ID;
}

float XGamepadAxisValue(std::string_view logical_axis) {
	if (!active_gamepad || !controller_enabled())
		return 0.0f;

	const auto &axes = current_settings().input.sdl_gamepad.axes;
	const auto binding = axes.find(std::string(logical_axis));
	if (binding == axes.end())
		return 0.0f;
	const auto axis = vangers::settings::gamepad_axis_from_name(binding->second.axis);
	if (!axis)
		return 0.0f;
	if (logical_axis != "cursor_x" && logical_axis != "cursor_y") {
		const bool world_inventory_cursor =
			current_ui_context().world_inventory_active && XGR_MouseVisible();
		if (axis_suppressed_for_gameplay(*axis, world_inventory_cursor))
			return 0.0f;
	}
	return axis_value(*axis, binding->second.inverted);
}

bool XGamepadIsControllingCursor() {
	return active_gamepad && controller_enabled() && gamepad_cursor_context_active() &&
		   XGR_MouseVisible();
}

void XGamepadUseFocusNavigation() {
	if (current_ui_context().focus_navigation_allowed && XGamepadIsControllingCursor())
		focus_navigation_active = true;
}

bool XGamepadHasManualDrivingInput() {
	if (XGamepadAxisValue("steering") != 0.0f || XGamepadAxisValue("throttle_forward") != 0.0f ||
		XGamepadAxisValue("throttle_reverse") != 0.0f)
		return true;
	if (XGamepadIsControllingCursor())
		return false;
	return std::abs(XGamepadAxisValue("roll")) > XGAMEPAD_DIGITAL_AXIS_THRESHOLD ||
		   std::abs(XGamepadAxisValue("rig")) > XGAMEPAD_DIGITAL_AXIS_THRESHOLD;
}

void XGamepadRumble(float low_frequency, float high_frequency, Uint32 duration_ms) {
	if (!active_gamepad || !controller_enabled() || !current_settings().input.controller.rumble)
		return;

	const auto intensity = [](float value) {
		return static_cast<Uint16>(std::lround(std::clamp(value, 0.0f, 1.0f) * 65535.0f));
	};
	SDL_RumbleGamepad(
		active_gamepad, intensity(low_frequency), intensity(high_frequency), duration_ms
	);
}

SDL_Gamepad *XGamepadHandle() {
	return active_gamepad;
}
