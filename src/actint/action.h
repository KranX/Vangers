#ifndef __ACTINT_ACTION_H__
#define __ACTINT_ACTION_H__

// Stable names for the actions that the legacy actint event queue dispatches.
//
// The old screen DSL stored raw numbers (`event $EV_BUY_ITEM`) and the runtime
// compared them with `switch` cases. Runtime events now carry a typed
// `ActIntAction`; the numeric form only survives inside the compiled `.uib`
// resources, where `ActIntActionFromUiCode` converts it once at load time.
//
// Item actions use the same numbering as `actintItemEvents` (1..15).
// Interface actions use the legacy DSL numbering plus `ACI_MAX_EVENT`; the
// values below are the final runtime values (17..67) so they can be compared
// directly with `actEventCodes` in `actint.h`.

enum class ActIntAction : int {
	none = 0,

	// Item actions (actintItemEvents).
	put_item = 1,
	drop_item = 2,
	change_item_data = 3,
	activate_item = 4,
	deactivate_item = 5,
	get_item_data = 6,
	check_mouse = 7,
	set_drop_level = 8,
	put_in_slot = 9,
	lock_interface = 10,
	unlock_interface = 11,
	show_text = 12,
	hide_text = 13,
	show_item_text = 14,
	drop_confirm = 15,

	// Interface actions (legacy DSL codes 1..51 + ACI_MAX_EVENT).
	change_mode = 17,
	set_mode = 18,
	activate_menu = 19,
	change_screen = 20,
	fullscreen_change = 21,
	activate_iinv = 22,
	deactivate_iinv = 23,
	activate_matrix = 24,
	deactivate_matrix = 25,
	evince_palette = 26,
	init_matrix_obj = 27,
	init_sc_matrix_obj = 28,
	redraw = 29,
	cancel_matrix = 30,
	auto_move_items = 31,
	set_mech_name = 32,

	next_shop_avi = 33,
	prev_shop_avi = 34,

	change_avi_list = 35,

	buy_item = 36,

	set_item_pickup = 37,
	set_weapon_pickup = 38,

	activate_shop_menu = 39,
	choose_shop_item = 40,

	next_phrase = 41,
	start_speech = 42,
	show_quests = 43,
	ask_quest = 44,

	try_enter = 45,
	get_cirt = 46,

	take_eleech = 47,
	get_eleech = 48,
	iscreen_keytrap = 49,

	lock_iscreen = 50,
	unlock_iscreen = 51,

	sell_move_item = 52,
	change_avi_index = 53,

	teleport = 54,

	init_buttons = 55,

	enter_text_mode = 56,
	leave_text_mode = 57,

	protractor_event = 58,
	mech_messiah_event = 59,

	get_block_phrase = 60,

	pause_aml = 61,
	resume_aml = 62,

	enter_chat = 63,
	leave_chat = 64,

	item_text = 65,

	get_rubox = 66,
	init_avi_object = 67,
};

const int ACTINT_UI_CODE_MIN = 1;
const int ACTINT_UI_CODE_MAX = 51;
const int ACTINT_ACTION_VALUE_MIN = 1;
const int ACTINT_ACTION_VALUE_MAX = 67;

struct ActIntActionInfo {
	ActIntAction action;
	const char *name;
};

constexpr ActIntActionInfo ACTINT_ACTIONS[] = {
	{ActIntAction::put_item, "put_item"},
	{ActIntAction::drop_item, "drop_item"},
	{ActIntAction::change_item_data, "change_item_data"},
	{ActIntAction::activate_item, "activate_item"},
	{ActIntAction::deactivate_item, "deactivate_item"},
	{ActIntAction::get_item_data, "get_item_data"},
	{ActIntAction::check_mouse, "check_mouse"},
	{ActIntAction::set_drop_level, "set_drop_level"},
	{ActIntAction::put_in_slot, "put_in_slot"},
	{ActIntAction::lock_interface, "lock_interface"},
	{ActIntAction::unlock_interface, "unlock_interface"},
	{ActIntAction::show_text, "show_text"},
	{ActIntAction::hide_text, "hide_text"},
	{ActIntAction::show_item_text, "show_item_text"},
	{ActIntAction::drop_confirm, "drop_confirm"},

	{ActIntAction::change_mode, "change_mode"},
	{ActIntAction::set_mode, "set_mode"},
	{ActIntAction::activate_menu, "activate_menu"},
	{ActIntAction::change_screen, "change_screen"},
	{ActIntAction::fullscreen_change, "fullscreen_change"},
	{ActIntAction::activate_iinv, "activate_iinv"},
	{ActIntAction::deactivate_iinv, "deactivate_iinv"},
	{ActIntAction::activate_matrix, "activate_matrix"},
	{ActIntAction::deactivate_matrix, "deactivate_matrix"},
	{ActIntAction::evince_palette, "evince_palette"},
	{ActIntAction::init_matrix_obj, "init_matrix_obj"},
	{ActIntAction::init_sc_matrix_obj, "init_sc_matrix_obj"},
	{ActIntAction::redraw, "redraw"},
	{ActIntAction::cancel_matrix, "cancel_matrix"},
	{ActIntAction::auto_move_items, "auto_move_items"},
	{ActIntAction::set_mech_name, "set_mech_name"},
	{ActIntAction::next_shop_avi, "next_shop_avi"},
	{ActIntAction::prev_shop_avi, "prev_shop_avi"},
	{ActIntAction::change_avi_list, "change_avi_list"},
	{ActIntAction::buy_item, "buy_item"},
	{ActIntAction::set_item_pickup, "set_item_pickup"},
	{ActIntAction::set_weapon_pickup, "set_weapon_pickup"},
	{ActIntAction::activate_shop_menu, "activate_shop_menu"},
	{ActIntAction::choose_shop_item, "choose_shop_item"},
	{ActIntAction::next_phrase, "next_phrase"},
	{ActIntAction::start_speech, "start_speech"},
	{ActIntAction::show_quests, "show_quests"},
	{ActIntAction::ask_quest, "ask_quest"},
	{ActIntAction::try_enter, "try_enter"},
	{ActIntAction::get_cirt, "get_cirt"},
	{ActIntAction::take_eleech, "take_eleech"},
	{ActIntAction::get_eleech, "get_eleech"},
	{ActIntAction::iscreen_keytrap, "iscreen_keytrap"},
	{ActIntAction::lock_iscreen, "lock_iscreen"},
	{ActIntAction::unlock_iscreen, "unlock_iscreen"},
	{ActIntAction::sell_move_item, "sell_move_item"},
	{ActIntAction::change_avi_index, "change_avi_index"},
	{ActIntAction::teleport, "teleport"},
	{ActIntAction::init_buttons, "init_buttons"},
	{ActIntAction::enter_text_mode, "enter_text_mode"},
	{ActIntAction::leave_text_mode, "leave_text_mode"},
	{ActIntAction::protractor_event, "protractor_event"},
	{ActIntAction::mech_messiah_event, "mech_messiah_event"},
	{ActIntAction::get_block_phrase, "get_block_phrase"},
	{ActIntAction::pause_aml, "pause_aml"},
	{ActIntAction::resume_aml, "resume_aml"},
	{ActIntAction::enter_chat, "enter_chat"},
	{ActIntAction::leave_chat, "leave_chat"},
	{ActIntAction::item_text, "item_text"},
	{ActIntAction::get_rubox, "get_rubox"},
	{ActIntAction::init_avi_object, "init_avi_object"},
};

constexpr int ACTINT_ACTION_COUNT =
	sizeof(ACTINT_ACTIONS) / sizeof(ACTINT_ACTIONS[0]);

constexpr bool ActIntActionIsValid(ActIntAction action) {
	for (int i = 0; i < ACTINT_ACTION_COUNT; i++) {
		if (ACTINT_ACTIONS[i].action == action)
			return true;
	}
	return false;
}

// Converts a value that is already a runtime action code (1..67). Item actions
// and interface actions share this function; the gap at 16 (ACI_MAX_EVENT) is
// not an action.
constexpr ActIntAction ActIntActionFromEventCode(int code) {
	if (code < ACTINT_ACTION_VALUE_MIN || code > ACTINT_ACTION_VALUE_MAX)
		return ActIntAction::none;
	if (code == 16)
		return ActIntAction::none;
	return static_cast<ActIntAction>(code);
}

// Converts a code stored in a compiled `.uib` resource. The old DSL numbered
// interface actions from 1, so the runtime offset is added here once.
constexpr ActIntAction ActIntActionFromUiCode(int code) {
	if (code < ACTINT_UI_CODE_MIN || code > ACTINT_UI_CODE_MAX)
		return ActIntAction::none;
	return static_cast<ActIntAction>(code + 16);
}

constexpr const char *ActIntActionName(ActIntAction action) {
	for (int i = 0; i < ACTINT_ACTION_COUNT; i++) {
		if (ACTINT_ACTIONS[i].action == action)
			return ACTINT_ACTIONS[i].name;
	}
	return nullptr;
}

constexpr bool ActIntActionSameName(const char *a, const char *b) {
	if (!a || !b)
		return false;
	while (*a && *b) {
		if (*a != *b)
			return false;
		a++;
		b++;
	}
	return *a == *b;
}

constexpr bool ActIntActionFromName(const char *name, ActIntAction *action) {
	if (!name || !action)
		return false;
	for (int i = 0; i < ACTINT_ACTION_COUNT; i++) {
		if (ActIntActionSameName(ACTINT_ACTIONS[i].name, name)) {
			*action = ACTINT_ACTIONS[i].action;
			return true;
		}
	}
	return false;
}

#endif
