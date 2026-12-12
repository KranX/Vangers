#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/ui_model.h"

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

const vangers::script::UiWidgetModel *
Find(const vangers::script::UiScreenModel &screen, std::string_view id) {
	const auto *widget = screen.Find(id);
	Check(widget != nullptr, "widget exists: " + std::string(id));
	return widget;
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.RequireModule("ui/renderer", &error), "load ui/renderer", error);

	UiScreenModel menu;
	Check(StartUiScreen(engine, "main_menu", &menu, &error), "start main menu", error);
	Check(menu.name == "main_menu", "main menu name", menu.name);
	Check(menu.widgets.size() == 6, "main menu widget count");

	const auto *load_game = Find(menu, "load_game");
	if (load_game != nullptr) {
		Check(load_game->action == "open_load", "load action", load_game->action);
		Check(load_game->label == "LOAD GAME", "load label", load_game->label);
	}

	Check(SelectUiLanguage(engine, "ru", &error), "select Russian", error);
	UiScreenModel ru_menu;
	Check(StartUiScreen(engine, "main_menu", &ru_menu, &error), "start Russian menu", error);
	const auto *ru_new_game = Find(ru_menu, "new_game");
	if (ru_new_game != nullptr) {
		Check(ru_new_game->label == "НОВАЯ ИГРА", "Russian new-game label", ru_new_game->label);
	}
	std::string dynamic_text;
	Check(
		LookupUiText(engine, "load.empty", &dynamic_text, &error), "lookup Russian load text", error
	);
	Check(dynamic_text == "Пустой слот", "Russian empty-slot label", dynamic_text);
	UiScreenModel ru_sound;
	Check(LoadUiScreen(engine, "sound", &ru_sound, &error), "load Russian sound", error);
	const auto *ru_effects = Find(ru_sound, "sound_effects_label");
	if (ru_effects != nullptr) {
		Check(ru_effects->x == 115, "Russian sound geometry", std::to_string(ru_effects->x));
	}
	const auto *ru_toggle = Find(ru_sound, "sound_effects");
	if (ru_toggle != nullptr) {
		Check(ru_toggle->alt_label == "НЕТ", "Russian sound alt label", ru_toggle->alt_label);
	}
	UiScreenModel ru_controls;
	Check(
		LoadUiScreen(engine, "controls_movement", &ru_controls, &error),
		"load Russian controls",
		error
	);
	const auto *ru_controls_title = Find(ru_controls, "title");
	if (ru_controls_title != nullptr) {
		Check(
			ru_controls_title->label == "Базовое управление",
			"Russian controls title",
			ru_controls_title->label
		);
	}
	UiScreenModel ru_hud;
	Check(LoadUiScreen(engine, "hud", &ru_hud, &error), "load Russian hud", error);
	const auto *ru_category_menu = Find(ru_hud, "category_menu");
	if (ru_category_menu != nullptr && ru_category_menu->rows.size() == 6) {
		Check(
			ru_category_menu->rows[0].label == "Выкл.",
			"Russian function-menu off",
			ru_category_menu->rows[0].label
		);
		Check(
			ru_category_menu->rows[2].label == "ЦЕПЬ МИРОВ",
			"Russian function-menu world map",
			ru_category_menu->rows[2].label
		);
	}
	Check(SelectUiLanguage(engine, "en", &error), "select English", error);
	UiScreenModel en_sound;
	Check(LoadUiScreen(engine, "sound", &en_sound, &error), "load English sound", error);
	const auto *en_effects = Find(en_sound, "sound_effects_label");
	if (en_effects != nullptr) {
		Check(en_effects->x == 130, "English sound geometry", std::to_string(en_effects->x));
	}
	Check(
		LookupUiText(engine, "load.empty", &dynamic_text, &error), "lookup English load text", error
	);
	Check(dynamic_text == "Empty slot", "English empty-slot label", dynamic_text);

	UiScreenModel hud;
	Check(LoadUiScreen(engine, "hud", &hud, &error), "load hud", error);
	const auto *category_menu = Find(hud, "category_menu");
	if (category_menu != nullptr) {
		Check(category_menu->kind == "actint_menu", "hud menu kind", category_menu->kind);
		Check(
			category_menu->menu_type == 1, "hud menu type", std::to_string(category_menu->menu_type)
		);
		Check(category_menu->menu_visible_items == 6, "hud menu visible items");
		Check(
			category_menu->menu_bitmap == "resource/actint/800x600/fncmenu/w01.bmo",
			"hud menu bitmap",
			category_menu->menu_bitmap
		);
		Check(category_menu->menu_range_font, "hud menu range font");
		Check(category_menu->rows.size() == 6, "hud menu row count");
		if (category_menu->rows.size() == 6) {
			Check(
				category_menu->rows[0].label == "OFF",
				"hud menu first row",
				category_menu->rows[0].label
			);
			Check(category_menu->rows[0].function_code == 0, "hud menu first function");
			Check(
				category_menu->rows[5].label == "PARAMETERS",
				"hud menu last row",
				category_menu->rows[5].label
			);
			Check(category_menu->rows[5].function_code == 6, "hud menu last function");
		}
	}
	const auto *targets_menu = Find(hud, "world_menu");
	if (targets_menu != nullptr) {
		Check(targets_menu->menu_type == 10, "hud targets menu type");
		Check(targets_menu->menu_visible_items == 5, "hud targets visible items");
		Check(targets_menu->rows.size() == 1, "hud targets row count");
	}
	const auto *surface_menu = Find(hud, "function_menu");
	if (surface_menu != nullptr) {
		Check(surface_menu->menu_type == 2, "hud function menu type");
		Check(surface_menu->menu_visible_items == 6, "hud function menu visible items");
		Check(
			surface_menu->menu_ibs == "resource/actint/800x600/fncmenu/w02",
			"hud function menu ibs",
			surface_menu->menu_ibs
		);
	}

	UiActionPayload payload;
	UiActionResult result;
	Check(
		ActivateUiAction(engine, "main_menu", "new_game", payload, &result, &error),
		"activate new_game",
		error
	);
	Check(result.screen == "intro", "new_game screen", result.screen);
	Check(
		ActivateUiAction(engine, "intro", "play", payload, &result, &error),
		"activate intro play",
		error
	);
	Check(result.command == "new_game", "new_game command", result.command);
	Check(
		ActivateUiAction(engine, "intro", "back", payload, &result, &error), "leave intro", error
	);
	Check(result.screen == "main_menu", "intro back screen", result.screen);

	Check(
		ActivateUiAction(engine, "main_menu", "settings", payload, &result, &error),
		"open settings",
		error
	);
	Check(result.screen == "options", "options screen", result.screen);

	UiScreenModel options;
	Check(LoadUiScreen(engine, "options", &options, &error), "load options", error);
	Check(options.widgets.size() == 5, "options widget count");
	Check(Find(options, "graphics") != nullptr, "graphics option");
	Check(
		ActivateUiAction(engine, "options", "graphics", payload, &result, &error),
		"open graphics",
		error
	);
	Check(result.screen == "graphics", "graphics screen", result.screen);
	UiScreenModel graphics;
	Check(LoadUiScreen(engine, "graphics", &graphics, &error), "load graphics", error);
	Check(graphics.widgets.size() == 14, "graphics widget count");
	Check(Find(graphics, "tutorial") != nullptr, "tutorial option");
	Check(Find(graphics, "fullscreen") != nullptr, "fullscreen option");
	Check(
		ActivateUiAction(engine, "graphics", "toggle_tutorial", payload, &result, &error),
		"toggle tutorial",
		error
	);
	Check(
		ActivateUiAction(engine, "graphics", "back", payload, &result, &error),
		"graphics back",
		error
	);
	Check(result.screen == "options", "graphics back screen", result.screen);

	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "options", "sound", payload, &result, &error), "open sound", error
	);
	Check(result.screen == "sound", "sound screen", result.screen);
	UiScreenModel sound;
	Check(LoadUiScreen(engine, "sound", &sound, &error), "load sound", error);
	Check(sound.widgets.size() == 16, "sound widget count");
	const auto *sound_effects = Find(sound, "sound_effects");
	if (sound_effects != nullptr) {
		Check(!sound_effects->focusable, "sound effects are not selectable");
		Check(sound_effects->label == "ON", "sound effects label", sound_effects->label);
		Check(
			sound_effects->alt_label == "OFF", "sound effects alt label", sound_effects->alt_label
		);
	}
	const auto *sound_volume = Find(sound, "sound_volume");
	if (sound_volume != nullptr) {
		Check(sound_volume->kind == "slider", "sound volume slider", sound_volume->kind);
		Check(sound_volume->max_value == 26, "sound volume maximum");
	}
	payload = UiActionPayload{};
	payload.has_channel = true;
	payload.channel = "sound";
	payload.has_value = true;
	payload.value = 13;
	Check(
		ActivateUiAction(engine, "sound", "set_volume", payload, &result, &error),
		"set sound volume",
		error
	);
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "sound", "toggle_sound", payload, &result, &error),
		"toggle sound",
		error
	);
	Check(ActivateUiAction(engine, "sound", "back", payload, &result, &error), "sound back", error);
	Check(result.screen == "options", "sound back screen", result.screen);

	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "options", "controls", payload, &result, &error),
		"open controls",
		error
	);
	Check(result.screen == "controls", "controls menu screen", result.screen);
	UiScreenModel controls;
	Check(LoadUiScreen(engine, "controls", &controls, &error), "load controls", error);
	Check(controls.widgets.size() == 7, "controls menu widget count");
	Check(Find(controls, "movement") != nullptr, "movement menu row");
	Check(Find(controls, "misc") != nullptr, "misc menu row");
	Check(
		ActivateUiAction(engine, "controls", "movement", payload, &result, &error),
		"open movement controls",
		error
	);
	Check(result.screen == "controls_movement", "movement screen", result.screen);
	UiScreenModel movement;
	Check(
		LoadUiScreen(engine, "controls_movement", &movement, &error),
		"load movement controls",
		error
	);
	Check(movement.widgets.size() == 28, "movement widget count");
	const auto *forward_key = Find(movement, "key_3_0");
	if (forward_key != nullptr) {
		Check(forward_key->kind == "key", "forward key kind", forward_key->kind);
		Check(forward_key->control == 3, "forward control id");
		Check(forward_key->control_slot == 0, "forward control slot");
		Check(!forward_key->focusable, "key bindings are not focusable");
	}
	const auto *forward_label = Find(movement, "label_0");
	if (forward_label != nullptr) {
		Check(forward_label->label == "Drive Forward", "forward label", forward_label->label);
		Check(forward_label->x == 0 && forward_label->w == 355, "forward label geometry");
	}
	Check(Find(movement, "auto_acceleration") != nullptr, "auto acceleration trigger");
	Check(
		ActivateUiAction(engine, "controls_movement", "more", payload, &result, &error),
		"movement more",
		error
	);
	Check(result.screen == "controls_utility", "utility screen", result.screen);
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "controls_utility", "back", payload, &result, &error),
		"utility back",
		error
	);
	Check(result.screen == "controls", "utility back screen", result.screen);
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "controls", "back", payload, &result, &error),
		"controls menu back",
		error
	);
	Check(result.screen == "options", "controls back screen", result.screen);

	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "options", "back", payload, &result, &error), "options back", error
	);
	Check(result.screen == "main_menu", "options back screen", result.screen);

	UiScreenModel settings;
	Check(StartUiScreen(engine, "settings", &settings, &error), "start settings", error);
	Check(settings.widgets.size() == 6, "settings widget count");
	Check(Find(settings, "fullscreen") != nullptr, "fullscreen widget");

	payload = UiActionPayload{};
	payload.has_channel = true;
	payload.channel = "music";
	payload.has_value = true;
	payload.value = 40;
	Check(
		ActivateUiAction(engine, "settings", "set_volume", payload, &result, &error),
		"set music volume",
		error
	);

	UiScreenModel menu_again;
	Check(StartUiScreen(engine, "main_menu", &menu_again, &error), "restart main menu", error);
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "main_menu", "open_load", payload, &result, &error),
		"open load menu",
		error
	);
	Check(result.screen == "load_menu", "load menu screen", result.screen);
	Check(
		ActivateUiAction(engine, "load_menu", "back", payload, &result, &error),
		"load menu back",
		error
	);
	Check(result.screen == "main_menu", "load back screen", result.screen);

	UiScreenModel load_menu;
	Check(StartUiScreen(engine, "load_menu", &load_menu, &error), "start load_menu", error);
	Check(Find(load_menu, "slots") != nullptr, "slots widget");

	payload = UiActionPayload{};
	payload.has_slot = true;
	payload.slot = 0;
	payload.has_has_save = true;
	payload.has_save = false;
	Check(
		!ActivateUiAction(engine, "load_menu", "select", payload, &result, &error),
		"empty slot is rejected"
	);
	Check(error.find("empty") != std::string::npos, "empty slot detail", error);

	payload.has_save = true;
	Check(
		ActivateUiAction(engine, "load_menu", "select", payload, &result, &error),
		"select save slot",
		error
	);
	Check(result.command == "load", "load command", result.command);

	payload = UiActionPayload{};
	Check(
		!ActivateUiAction(engine, "load_menu", "missing", payload, &result, &error),
		"unknown action is rejected"
	);
	Check(error.find("unknown screen action") != std::string::npos, "unknown detail", error);

	UiScreenModel escave;
	Check(StartUiScreen(engine, "escave_chrome", &escave, &error), "start escave chrome", error);
	Check(escave.widgets.size() == 6, "escave chrome widget count");
	const auto *save_button = Find(escave, "save");
	if (save_button != nullptr) {
		Check(save_button->kind == "image", "escave save kind", save_button->kind);
		Check(save_button->action == "save", "escave save action", save_button->action);
		Check(save_button->variants.size() == 7, "escave save variant count");
		Check(save_button->x == 22 && save_button->y == 204, "escave save l0 geometry");
	}
	const auto *shop = Find(escave, "shop");
	if (shop != nullptr) {
		Check(shop->kind == "image", "escave shop kind", shop->kind);
		Check(shop->action == "shop", "escave shop action", shop->action);
		Check(shop->x == 688 && shop->y == 400, "escave shop l0 geometry");
	}
	ApplyUiWidgetVariants(&escave, 1);
	if (save_button != nullptr) {
		Check(save_button->x == 37 && save_button->y == 383, "escave save l1 geometry");
		Check(
			save_button->file.find("/l1/") != std::string::npos,
			"escave save l1 art",
			save_button->file
		);
	}
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "escave_chrome", "next_phrase", payload, &result, &error),
		"activate escave next_phrase",
		error
	);

	UiScreenModel shop_chrome;
	Check(
		StartUiScreen(engine, "escave_shop_chrome", &shop_chrome, &error),
		"start escave shop chrome",
		error
	);
	Check(shop_chrome.widgets.size() == 10, "escave shop chrome widget count");
	const auto *buy = Find(shop_chrome, "buy");
	if (buy != nullptr) {
		Check(buy->kind == "image", "escave buy kind", buy->kind);
		Check(buy->variants.size() == 7, "escave buy variant count");
		Check(buy->x == 1132 && buy->y == 496, "escave buy l0 geometry");
	}
	const auto *mechos = Find(shop_chrome, "mechos");
	if (mechos != nullptr) {
		Check(mechos->variants.size() == 3, "escave mechos variant count");
		Check(mechos->x == 974 && mechos->w == 92, "escave mechos l0 geometry");
	}
	ApplyUiWidgetVariants(&shop_chrome, 1);
	if (mechos != nullptr) {
		Check(!mechos->visible, "escave mechos hidden in l1");
	}
	ApplyUiWidgetVariants(&shop_chrome, 2);
	if (mechos != nullptr) {
		Check(mechos->visible, "escave mechos visible in l2");
		Check(mechos->x == 975 && mechos->w == 91, "escave mechos l2 geometry");
	}
	ApplyUiWidgetVariants(&shop_chrome, 3);
	if (mechos != nullptr) {
		Check(!mechos->visible, "escave mechos hidden in l3");
	}
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "escave_shop_chrome", "cancel", payload, &result, &error),
		"activate escave shop cancel",
		error
	);

	UiScreenModel identification;
	Check(
		StartUiScreen(engine, "identification", &identification, &error),
		"start identification",
		error
	);
	Check(identification.widgets.size() == 10, "identification widget count");
	const auto *identification_title = Find(identification, "title");
	if (identification_title != nullptr) {
		Check(
			identification_title->native_object == "TitleStr", "identification title native binding"
		);
	}
	const auto *identification_name = Find(identification, "player_name");
	if (identification_name != nullptr) {
		Check(identification_name->native_text, "identification name native text");
	}
	const auto *identification_ok = Find(identification, "ok");
	if (identification_ok != nullptr) {
		Check(
			identification_ok->kind == "hitbox", "identification ok kind", identification_ok->kind
		);
	}

	UiScreenModel lan;
	Check(StartUiScreen(engine, "lan", &lan, &error), "start lan", error);
	Check(lan.width == 1600 && lan.height == 600, "lan resolution");
	Check(lan.widgets.size() == 5, "lan widget count");
	const auto *lan_title = Find(lan, "title");
	if (lan_title != nullptr) {
		Check(lan_title->kind == "label", "lan title kind", lan_title->kind);
		Check(lan_title->native_object == "TitleStr", "lan title native binding");
	}
	const auto *join = Find(lan, "join");
	if (join != nullptr) {
		Check(join->kind == "hitbox", "lan join kind", join->kind);
		Check(join->x == 800 && join->y == 150 && join->w == 800, "lan join geometry");
		Check(join->action == "join", "lan join action", join->action);
		Check(join->native_object == "Join Option", "lan join native binding");
	}
	payload = UiActionPayload{};
	Check(
		ActivateUiAction(engine, "lan", "port", payload, &result, &error),
		"activate lan port",
		error
	);

	UiScreenModel server;
	Check(StartUiScreen(engine, "server", &server, &error), "start server", error);
	Check(server.widgets.size() == 4, "server widget count");
	const auto *server_title = Find(server, "title");
	if (server_title != nullptr) {
		Check(server_title->kind == "label", "server title kind", server_title->kind);
		Check(server_title->native_object == "TitleStr", "server title native binding");
	}
	const auto *server_back = Find(server, "back");
	if (server_back != nullptr) {
		Check(server_back->kind == "hitbox", "server back kind", server_back->kind);
		Check(server_back->x == 20 && server_back->y == 20, "server back EN geometry");
		Check(server_back->native_object == "Back Option", "server back native binding");
	}
	Check(SelectUiLanguage(engine, "ru", &error), "select Russian for server", error);
	UiScreenModel server_ru;
	Check(StartUiScreen(engine, "server", &server_ru, &error), "start Russian server", error);
	const auto *server_back_ru = Find(server_ru, "back");
	if (server_back_ru != nullptr) {
		Check(server_back_ru->x == 330 && server_back_ru->y == 393, "server back RU geometry");
	}
	Check(SelectUiLanguage(engine, "en", &error), "restore English after server", error);

	UiScreenModel server_player;
	Check(
		StartUiScreen(engine, "server_player", &server_player, &error), "start server player", error
	);
	Check(server_player.widgets.size() == 6, "server player widget count");
	const auto *player_name = Find(server_player, "player_name");
	if (player_name != nullptr) {
		Check(player_name->native_object == "PlayerStr", "server player name native binding");
		Check(player_name->native_text, "server player name native text");
	}
	const auto *player_color = Find(server_player, "color");
	if (player_color != nullptr) {
		Check(player_color->native_object == "ColorTrig", "server player color native binding");
		Check(player_color->native_text, "server player color native text");
	}

	UiScreenModel server_player2;
	Check(
		StartUiScreen(engine, "server_player2", &server_player2, &error),
		"start server player 2",
		error
	);
	Check(server_player2.widgets.size() == 6, "server player 2 widget count");
	const auto *player2_name = Find(server_player2, "name_label");
	if (player2_name != nullptr) {
		Check(player2_name->font == 3, "server player 2 name font");
		Check(player2_name->space == 2, "server player 2 name space");
	}

	UiScreenModel server_search;
	Check(
		StartUiScreen(engine, "server_search", &server_search, &error), "start server search", error
	);
	Check(server_search.width == 1600 && server_search.height == 600, "server search resolution");
	Check(server_search.widgets.size() == 10, "server search widget count");
	const auto *search_back = Find(server_search, "back");
	if (search_back != nullptr) {
		Check(search_back->x == 840 && search_back->y == 20, "server search back EN geometry");
	}
	const auto *search_list4 = Find(server_search, "list4");
	if (search_list4 != nullptr) {
		Check(search_list4->x == 800 && search_list4->y == 300, "server search list4 geometry");
	}
	Check(SelectUiLanguage(engine, "ru", &error), "select Russian for server search", error);
	UiScreenModel server_search_ru;
	Check(
		StartUiScreen(engine, "server_search", &server_search_ru, &error),
		"start Russian server search",
		error
	);
	const auto *search_back_ru = Find(server_search_ru, "back");
	if (search_back_ru != nullptr) {
		Check(
			search_back_ru->x == 1120 && search_back_ru->y == 450, "server search back RU geometry"
		);
	}
	Check(SelectUiLanguage(engine, "en", &error), "restore English after server search", error);

	UiScreenModel server_info;
	Check(StartUiScreen(engine, "server_info", &server_info, &error), "start server info", error);
	Check(server_info.widgets.size() == 11, "server info widget count");
	const auto *info_chat = Find(server_info, "chat");
	if (info_chat != nullptr) {
		Check(
			info_chat->x == 910 && info_chat->y == 358 && info_chat->w == 220,
			"server info chat geometry"
		);
	}
	const auto *info_start = Find(server_info, "start_game");
	if (info_start != nullptr) {
		Check(info_start->x == 1416 && info_start->w == 180, "server info start geometry");
	}
	const auto *info_back = Find(server_info, "back");
	if (info_back != nullptr) {
		Check(info_back->y == 454, "server info back geometry");
	}

	UiScreenModel server_searching;
	Check(
		StartUiScreen(engine, "server_searching", &server_searching, &error),
		"start server searching",
		error
	);
	Check(server_searching.widgets.size() == 3, "server searching text count");
	const auto *searching_title = Find(server_searching, "search");
	if (searching_title != nullptr) {
		Check(searching_title->kind == "label", "server searching title kind");
		Check(
			searching_title->native_object == "SearchStr", "server searching title native binding"
		);
	}

	UiScreenModel server_game_params;
	Check(
		StartUiScreen(engine, "server_game_params", &server_game_params, &error),
		"start server game params",
		error
	);
	Check(server_game_params.widgets.size() == 22, "server game params widget count");
	const auto *params_artefacts = Find(server_game_params, "artefacts_value");
	if (params_artefacts != nullptr) {
		Check(
			params_artefacts->x == 1280 && params_artefacts->y == 120,
			"server game params artefacts geometry"
		);
		Check(params_artefacts->native_center, "server game params artefacts centering");
	}
	const auto *params_cancel = Find(server_game_params, "cancel");
	if (params_cancel != nullptr) {
		Check(
			params_cancel->x == 1167 && params_cancel->y == 410,
			"server game params cancel geometry"
		);
	}

	UiScreenModel server_game_params1;
	Check(
		StartUiScreen(engine, "server_game_params1", &server_game_params1, &error),
		"start server game params 1",
		error
	);
	const auto *params_world = Find(server_game_params1, "world_value");
	if (params_world != nullptr) {
		Check(
			params_world->x == 1205 && params_world->y == 200, "server game params 1 world geometry"
		);
	}

	UiScreenModel server_game_params3;
	Check(
		StartUiScreen(engine, "server_game_params3", &server_game_params3, &error),
		"start server game params 3",
		error
	);
	Check(server_game_params3.widgets.size() == 11, "server game params 3 widget count");

	UiScreenModel server_host;
	Check(StartUiScreen(engine, "server_host", &server_host, &error), "start server host", error);
	Check(server_host.widgets.size() == 13, "server host widget count");
	const auto *host_ok = Find(server_host, "ok");
	if (host_ok != nullptr) {
		Check(host_ok->x == 294 && host_ok->y == 400, "server host ok geometry");
	}
	const auto *host_back = Find(server_host, "back");
	if (host_back != nullptr) {
		Check(host_back->x == 400 && host_back->w == 160, "server host back geometry");
	}
	const auto *host_proxy = Find(server_host, "proxy_server");
	if (host_proxy != nullptr) {
		Check(host_proxy->native_terrain, "server host proxy terrain binding");
	}

	UiScreenModel server_port;
	Check(StartUiScreen(engine, "server_port", &server_port, &error), "start server port", error);
	Check(server_port.widgets.size() == 7, "server port widget count");
	const auto *port = Find(server_port, "port");
	if (port != nullptr) {
		Check(port->y == 189, "server port input geometry");
	}
	const auto *port_text = Find(server_port, "port_text");
	if (port_text != nullptr) {
		Check(port_text->native_object == "PortStr", "server port native binding");
		Check(port_text->native_text, "server port native text");
	}
	const auto *port_default = Find(server_port, "default");
	if (port_default != nullptr) {
		Check(port_default->x == 40 && port_default->y == 290, "server port default geometry");
	}

	UiScreenModel menu_decorations;
	Check(
		LoadUiScreen(engine, "menu_decorations", &menu_decorations, &error),
		"load menu decorations",
		error
	);
	Check(menu_decorations.widgets.size() == 11, "menu decorations widget count");
	const auto *bug00 = Find(menu_decorations, "Bug00");
	if (bug00 != nullptr) {
		Check(bug00->kind == "image", "menu decorations bug kind", bug00->kind);
		Check(bug00->x == 40 && bug00->y == 402, "menu decorations bug hit box");
		Check(bug00->obj_x == 55, "menu decorations bug object x");
		Check(bug00->shadow_size == 15, "menu decorations bug shadow");
		Check(
			bug00->file == "resource/iscreen/bitmap/bug00.bmp",
			"menu decorations bug file",
			bug00->file
		);
		Check(bug00->bmp_level == 0 && bug00->level == 128, "menu decorations bug levels");
	}
	const auto *bug10 = Find(menu_decorations, "Bug10");
	if (bug10 != nullptr) {
		Check(bug10->x == 1432 && bug10->obj_x == 1447, "menu decorations second-page bug");
	}

	UiScreenModel pause;
	Check(LoadUiScreen(engine, "pause", &pause, &error), "load pause", error);
	Check(pause.width == 800 && pause.height == 600, "pause resolution");
	Check(pause.acs_screen_id == 2, "pause screen id");
	Check(pause.acs_background_id == 26, "pause background id");
	Check(pause.widgets.size() == 13, "pause widget count");
	const auto *pause_sound = Find(pause, "sound_label");
	if (pause_sound != nullptr) {
		Check(pause_sound->kind == "acs_input", "pause sound kind", pause_sound->kind);
		Check(pause_sound->acs_id == 29, "pause sound id");
		Check(pause_sound->x == 260 && pause_sound->w == 90, "pause sound geometry");
		Check(pause_sound->label == "SOUND", "pause sound label", pause_sound->label);
	}
	const auto *pause_volume = Find(pause, "sound_volume");
	if (pause_volume != nullptr) {
		Check(pause_volume->kind == "acs_scroller", "pause volume kind", pause_volume->kind);
		Check(pause_volume->acs_id == 12, "pause volume id");
		Check(pause_volume->x == 430 && pause_volume->max_value == 256, "pause volume geometry");
		Check(
			pause_volume->acs_colors[0] == 103 && pause_volume->acs_colors[1] == 80,
			"pause volume colors"
		);
		Check(
			pause_volume->acs_active_w == 90 && pause_volume->acs_active_h == 20,
			"pause volume active size"
		);
	}

	Check(SelectUiLanguage(engine, "ru", &error), "select Russian for pause", error);
	UiScreenModel ru_pause;
	Check(LoadUiScreen(engine, "pause", &ru_pause, &error), "load Russian pause", error);
	const auto *ru_pause_sound = Find(ru_pause, "sound_label");
	if (ru_pause_sound != nullptr) {
		Check(ru_pause_sound->x == 250 && ru_pause_sound->w == 100, "Russian pause sound geometry");
	}
	Check(SelectUiLanguage(engine, "en", &error), "restore English after pause", error);

	UiScreenModel pause_game;
	Check(LoadUiScreen(engine, "pause_game", &pause_game, &error), "load pause_game", error);
	Check(pause_game.width == 640 && pause_game.height == 480, "pause_game resolution");
	Check(pause_game.acs_screen_id == 1, "pause_game screen id");
	Check(pause_game.acs_background_id == 14, "pause_game background id");
	Check(pause_game.widgets.size() == 13, "pause_game widget count");
	const auto *game_sound = Find(pause_game, "sound_label");
	if (game_sound != nullptr) {
		Check(game_sound->kind == "acs_input", "pause_game sound kind", game_sound->kind);
		Check(game_sound->x == 185 && game_sound->w == 90, "pause_game sound geometry");
	}
	const auto *game_volume = Find(pause_game, "music_volume");
	if (game_volume != nullptr) {
		Check(game_volume->kind == "acs_scroller", "pause_game volume kind", game_volume->kind);
		Check(game_volume->acs_id == 11, "pause_game volume id");
		Check(game_volume->x == 355 && game_volume->max_value == 256, "pause_game volume geometry");
	}

	UiScreenModel save;
	Check(StartUiScreen(engine, "save", &save, &error), "start save", error);
	Check(save.width == 800 && save.height == 600, "save resolution");
	Check(save.acs_screen_id == 3, "save screen id");
	Check(save.acs_background_id == 15, "save background id");
	Check(
		save.acs_background == "resource/actint/iscreen/save/scr00/back.bmp",
		"save background",
		save.acs_background
	);
	Check(save.widgets.size() == 11, "save widget count");
	const auto *save_title = Find(save, "save_title");
	if (save_title != nullptr) {
		Check(save_title->kind == "acs_input", "save title kind", save_title->kind);
		Check(save_title->acs_id == 36, "save title id");
		Check(save_title->x == 250 && save_title->y == 40, "save title geometry");
		Check(save_title->label == "SAVE GAME", "save title label", save_title->label);
	}
	const auto *save_slot0 = Find(save, "save_slot_0");
	if (save_slot0 != nullptr) {
		Check(save_slot0->kind == "acs_input", "save slot kind", save_slot0->kind);
		Check(save_slot0->acs_id == 16 && save_slot0->acs_slot == 0, "save slot id");
		Check(save_slot0->x == 225 && save_slot0->y == 140, "save slot geometry");
		Check(save_slot0->acs_string_len == 15, "save slot string length");
		Check(
			save_slot0->acs_colors[0] == 304 && save_slot0->acs_colors[1] == 320 &&
				save_slot0->acs_colors[2] == 352,
			"save slot colors"
		);
	}
	const auto *save_slot7 = Find(save, "save_slot_7");
	if (save_slot7 != nullptr) {
		Check(save_slot7->acs_id == 23 && save_slot7->acs_slot == 7, "save last slot id");
		Check(save_slot7->y == 476, "save last slot geometry");
	}
	const auto *save_ok = Find(save, "save_ok");
	if (save_ok != nullptr) {
		Check(save_ok->kind == "acs_base", "save ok kind", save_ok->kind);
		Check(save_ok->acs_id == 24, "save ok id");
		Check(
			save_ok->x == 640 && save_ok->y == 332 && save_ok->w == 66 && save_ok->h == 106,
			"save ok geometry"
		);
		Check(save_ok->acs_sequence == 1 && save_ok->acs_frame_end == -1, "save ok frame sequence");
	}
	const auto *save_cancel = Find(save, "save_cancel");
	if (save_cancel != nullptr) {
		Check(save_cancel->acs_id == 25, "save cancel id");
		Check(save_cancel->x == 92 && save_cancel->y == 361, "save cancel geometry");
	}
	for (int slot = 0; slot < 8; ++slot) {
		const auto *widget = Find(save, "save_slot_" + std::to_string(slot));
		if (widget == nullptr) {
			continue;
		}
		Check(widget->acs_id == 16 + slot, "save slot id", widget->id);
		Check(widget->acs_slot == slot, "save slot index", widget->id);
		Check(widget->x == 225 && widget->y == 140 + 48 * slot, "save slot geometry", widget->id);
	}

	payload = UiActionPayload{};
	payload.has_slot = true;
	payload.slot = 3;
	Check(
		ActivateUiAction(engine, "save", "save_slot", payload, &result, &error),
		"activate save slot",
		error
	);
	Check(
		ActivateUiAction(engine, "save", "save_cancel", payload, &result, &error),
		"activate save cancel",
		error
	);

	UiScreenModel save_scr01;
	Check(LoadUiScreen(engine, "save_scr01", &save_scr01, &error), "load save_scr01", error);
	Check(save_scr01.acs_screen_id == 4, "save_scr01 screen id");
	Check(
		save_scr01.acs_background == "resource/actint/iscreen/save/scr01/back.bmp",
		"save_scr01 background",
		save_scr01.acs_background
	);
	const auto *scr01_slot0 = Find(save_scr01, "save_slot_0");
	if (scr01_slot0 != nullptr) {
		Check(scr01_slot0->x == 215 && scr01_slot0->y == 155, "save_scr01 slot geometry");
	}
	const auto *scr01_ok = Find(save_scr01, "save_ok");
	if (scr01_ok != nullptr) {
		Check(scr01_ok->x == 621 && scr01_ok->y == 375, "save_scr01 ok geometry");
	}
	const auto *scr01_cancel = Find(save_scr01, "save_cancel");
	if (scr01_cancel != nullptr) {
		Check(
			scr01_cancel->x == 87 && scr01_cancel->y == 391 && scr01_cancel->w == 93 &&
				scr01_cancel->h == 69,
			"save_scr01 cancel geometry"
		);
	}
	for (int slot = 0; slot < 8; ++slot) {
		const auto *widget = Find(save_scr01, "save_slot_" + std::to_string(slot));
		if (widget == nullptr) {
			continue;
		}
		Check(
			widget->x == 215 && widget->y == 155 + 48 * slot, "save_scr01 slot geometry", widget->id
		);
	}

	UiScreenModel save_scr02;
	Check(LoadUiScreen(engine, "save_scr02", &save_scr02, &error), "load save_scr02", error);
	Check(save_scr02.acs_screen_id == 5, "save_scr02 screen id");
	Check(
		save_scr02.acs_background == "resource/actint/iscreen/save/scr02/back.bmp",
		"save_scr02 background",
		save_scr02.acs_background
	);
	const auto *scr02_title = Find(save_scr02, "save_title");
	if (scr02_title != nullptr) {
		Check(scr02_title->x == 220, "save_scr02 title geometry");
	}
	const auto *scr02_slot0 = Find(save_scr02, "save_slot_0");
	if (scr02_slot0 != nullptr) {
		Check(scr02_slot0->x == 200 && scr02_slot0->y == 145, "save_scr02 slot geometry");
	}
	const auto *scr02_ok = Find(save_scr02, "save_ok");
	if (scr02_ok != nullptr) {
		Check(
			scr02_ok->x == 632 && scr02_ok->y == 352 && scr02_ok->w == 75 && scr02_ok->h == 101,
			"save_scr02 ok geometry"
		);
	}
	const auto *scr02_cancel = Find(save_scr02, "save_cancel");
	if (scr02_cancel != nullptr) {
		Check(
			scr02_cancel->x == 74 && scr02_cancel->y == 344 && scr02_cancel->w == 90 &&
				scr02_cancel->h == 72,
			"save_scr02 cancel geometry"
		);
	}
	for (int slot = 0; slot < 8; ++slot) {
		const auto *widget = Find(save_scr02, "save_slot_" + std::to_string(slot));
		if (widget == nullptr) {
			continue;
		}
		Check(
			widget->x == 200 && widget->y == 145 + 48 * slot, "save_scr02 slot geometry", widget->id
		);
	}

	Check(SelectUiLanguage(engine, "ru", &error), "select Russian for save", error);
	UiScreenModel ru_save;
	Check(LoadUiScreen(engine, "save", &ru_save, &error), "load Russian save", error);
	const auto *ru_save_title = Find(ru_save, "save_title");
	if (ru_save_title != nullptr) {
		Check(ru_save_title->label == "СОХРАНИТЬ ИГРУ", "Russian save title", ru_save_title->label);
		Check(ru_save_title->x == 250, "Russian save title geometry");
	}
	Check(SelectUiLanguage(engine, "en", &error), "restore English after save", error);

	engine.Shutdown();
	if (failures != 0) {
		std::cerr << failures << " failures\n";
		return 1;
	}
	std::cout << "ui renderer model tests passed\n";
	return 0;
}
