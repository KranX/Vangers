#include "global.h"

#include "actint/a_consts.h"
#include "actint/aci_evnt.h"
#include "actint/aci_scr.h"
#include "actint/acsconst.h"
#include "actint/actint.h"
#include "frame_cadence.h"
#include "iscreen/controls.h"
#include "iscreen/hfont.h"
#include "iscreen/i_mem.h"
#include "iscreen/ikeys.h"
#include "iscreen/ime.h"
#include "iscreen/iscreen.h"
#include "iscreen/iscreen_options.h"
#include "iscreen/ivmap.h"
#include "iscreen/relief_font.h"
#include "iscreen/settings_adapter.h"
#include "localization/description.h"
#include "runtime.h"
#include "settings/settings.h"
#include "settings/text_encoding.h"
#include "xgamepad.h"

#include "render_fixture.h"
#include "test_check.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

using test::check;

extern iScreenDispatcher *iScrDisp;
extern actIntDispatcher *aScrDisp;
extern iListElement *iShopItem;
extern int iEvLineID;
extern int aCellSize;
extern iListElement **ObjTable;
extern char *BackupStr;
extern iScreenOption **iScrOpt;
extern int iFrameFlag;
extern int iScreenActive;
extern int iPause;
void MS_init();
extern int iScreenLastInput;
extern int iChatON;
extern int iScreenChat;
extern int actIntLog;
int iGamepadButtonEventCode(const SDL_Event &event);
extern int iNumFonts;
extern HFont **HFntTable;
extern iScreenFont **iScrFontTable;
extern uint iclip_mask_y;
extern iStringElement **iControlsStr;
void iDeleteControl(int, int);
void iYSetup();
void iRenderPrepare();
void init_hfonts();
void free_hfonts();
void aLoadFonts32();
extern aciFont **aScrFonts32;
void iPutStr2buf(int, int, int, int, int, unsigned char *, unsigned char *, int, int, int);
void scale_buf(int, int, int, const unsigned char *, unsigned char *);
void smooth_buf(int, int, unsigned char *, int);

namespace {
void font_fixture() {
	test::write_height_font("resource/iscreen/fonts/hfont00.fnh", 26, 50, [](int x, int y) {
		if (x < 4 || x >= 22 || y < 8 || y >= 44)
			return 128;
		return x < 8 ? 124 : 128 + (x - 7) * 2;
	});
	for (const auto name : {"hfont01.fnh", "hfont02.fnh"})
		std::filesystem::copy_file(
			"resource/iscreen/fonts/hfont00.fnh",
			std::filesystem::path("resource/iscreen/fonts") / name,
			std::filesystem::copy_options::overwrite_existing
		);
}

// iscreen models live for the process in the game. Explicitly release the
// fixture's model and parser-owned globals so sanitizer tests can check leaks.
void free_dispatcher(bool parsed) {
	if (parsed) {
		auto *screen = static_cast<iScreen *>(iScrDisp->last);
		delete[] screen->t_objID;
		// Legacy iScreenElement is a non-virtual tagged base. Delete the known
		// fixture types explicitly; do not mask sanitizer type-mismatch checks.
		auto *object = static_cast<iScreenObject *>(screen->objList->last);
		while (object->ElementList->last) {
			auto *element = static_cast<iScreenElement *>(object->ElementList->last);
			object->remove_element(element);
			if (element->type == I_STRING_ELEM)
				delete static_cast<iStringElement *>(element);
			else
				delete static_cast<iS_StringElement *>(element);
		}
		delete screen;
		delete[] iScrDisp->t_scrID;
		delete[] ObjTable;
		ObjTable = nullptr;
		auto *id = static_cast<iObjID *>(iScrDisp->ScreenIDs->last);
		while (id) {
			auto *prev = static_cast<iObjID *>(id->prev);
			delete id;
			id = prev;
		}
		auto *page = static_cast<iTextData *>(iScrDisp->texts->last);
		while (page) {
			auto *prev = static_cast<iTextData *>(page->prev);
			delete page;
			page = prev;
		}
	}
	delete iScrDisp->ObjHeap;
	delete iScrDisp->drwObjHeap;
	delete iScrDisp->ScreenIDs;
	delete iScrDisp->ExtScreens;
	delete iScrDisp->texts;
	delete[] iScrDisp->curPal;
	delete[] iScrDisp->trgPal;
	delete[] BackupStr;
	BackupStr = nullptr;
	delete iScrDisp;
	iScrDisp = nullptr;
}

void parse(const char *in, const char *out, bool unicode, bool flow = false, bool keyed = false) {
	font_fixture();
	std::array<char, 8 * 256> small_pixels{};
	iScreenFont small_font(small_pixels.data(), small_pixels.size());
	iScreenFont *small_fonts[]{&small_font};
	iScrFontTable = small_fonts;
	ParseScript(in, out, false);
	const auto expected = keyed		? std::string("NEW GAME")
						  : unicode ? std::string("Ёж 日本 😀")
									: std::string("Ёж");
	auto *screen = static_cast<iScreen *>(iScrDisp->last);
	auto *object = static_cast<iScreenObject *>(screen->objList->last);
	check(object && object->promptData == expected, "Prompt did not decode at the boundary");
	auto *small_element = static_cast<iS_StringElement *>(object->ElementList->last);
	auto *large = static_cast<iStringElement *>(small_element->prev);
	check(large && large->string == expected, "STRING lost Unicode in source/SCB");
	check(small_element->string == expected, "S_STRING lost Unicode in source/SCB");
	int text_count = 0;
	for (auto *e = large->prev; e; e = e->prev) {
		auto *element = static_cast<iScreenElement *>(e);
		const char *text = element->type == I_STRING_ELEM
							   ? static_cast<iStringElement *>(element)->string
							   : static_cast<iS_StringElement *>(element)->string;
		check(text == expected, "text/s_text resource decoded incorrectly");
		++text_count;
	}
	check(text_count == 4, "Static text loaders lost final lines or added blank elements");
	auto *page = static_cast<iTextData *>(iScrDisp->texts->last);
	check(page && page->objName == expected, "Text title lost Unicode");
	check(page->flow_width == (flow ? 240 : 0), "text_flow policy lost in source/SCB");
	page->load();
	const vangers::text::Lines expected_lines{expected, "", expected};
	check(
		page->lines == expected_lines, "Page dropped a blank or unterminated line or decoded twice"
	);
	page->free();
	check(page->lines.empty() && page->source_text.empty(), "Freed page retained text");
	page->load();
	check(page->lines == expected_lines, "Reload appended to the previous page");
	init_hfonts();
	std::array<iScreenOption *, iMAX_OPTION_ID> options{};
	iScrOpt = options.data();
	iScreenOption option(iSTRING, 0, "screen", "large");
	options[iPLAYER_NAME2] = &option;
	const char *legacy_view = iGetOptionValueCHR(iPLAYER_NAME2);
	iSetOptionText(iPLAYER_NAME2, "Ёж日本😀");
	check(
		std::string(iGetOptionText(iPLAYER_NAME2)) == "Ёж日本😀",
		"Canonical option lost unsupported scalars"
	);
	check(
		legacy_view == iGetOptionValueCHR(iPLAYER_NAME2) &&
			std::string(legacy_view) == vangers::settings::utf8_to_cp866("Ёж日本😀"),
		"Stable legacy network view was not refreshed"
	);
	vangers::settings::capture_settings_from_interface();
	check(
		vangers::settings::settings_manager().get().network.player_name == "Ёж日本😀",
		"Saving settings round-tripped through CP866"
	);
	large->init_string("Имя日");
	option.update();
	check(
		std::string(legacy_view) == vangers::settings::utf8_to_cp866("Имя日"),
		"Committed edit did not refresh legacy view"
	);
	iSetOptionValueCHR(iPLAYER_NAME2, vangers::settings::utf8_to_cp866("Ёж").c_str());
	check(
		std::string(iGetOptionText(iPLAYER_NAME2)) == "Ёж",
		"Legacy option setter did not decode once"
	);
	delete option.pLinks;
	iScrOpt = nullptr;
	free_hfonts();
	free_dispatcher(true);
	iScrFontTable = nullptr;
	delete[] small_font.LeftOffs;
	delete[] small_font.RightOffs;
}

void flow(bool ttf) {
	font_fixture();
	vangers::settings::settings_manager().get_mutable().video.ttf_text = ttf;
	init_hfonts();
	for (int f = 0; f < AS_NUM_FONTS_32; ++f)
		test::write_bitmap_font(
			"resource/actint/fonts/cfont0" + std::to_string(f) + ".bml",
			4,
			18,
			[](int, int x, int y) { return x == 0 && y == 4 ? 31 : 0; }
		);
	aLoadFonts32();
	iScrDisp = new iScreenDispatcher;
	for (bool small_font : {false, true}) {
		iScreenObject object;
		object.SizeX = 240;
		object.SizeY = 90;
		for (int i = 0; i < 3; ++i) {
			iScreenElement *el = small_font ? static_cast<iScreenElement *>(new iS_StringElement)
											: new iStringElement;
			el->lY = i * 40;
			object.add_element(el);
		}
		iTextData text;
		text.flow_width = 240;
		text.source_text = "Первый абзац. A long paragraph without authored manual line breaks. "
						   "More words to ensure multiple pages.\n\nLast paragraph.\fEND";
		text.layout_for(&object);
		check(
			text.lines.size() > 3 && text.source_text.find("\f") != std::string::npos,
			"Layout discarded source/page breaks"
		);
		const auto *stable = text.lines.data();
		text.layout_for(&object);
		check(text.lines.data() == stable, "Unchanged history was laid out again");
		text.reset();
		std::vector<std::string> shown;
		while (!text.eof()) {
			const int start = text.curLine;
			text.copy(&object);
			auto *el = (iScreenElement *)object.ElementList->first;
			for (int i = start; i < text.curLine; ++i, el = (iScreenElement *)el->next) {
				const char *value =
					small_font ? ((iS_StringElement *)el)->string : ((iStringElement *)el)->string;
				check(
					std::string(value) == text.lines[i],
					"Flow page was clipped by old scalar input limit"
				);
				check(el->SizeX <= object.SizeX, "History row exceeds its box");
				shown.emplace_back(value);
			}
		}
		check(
			shown.size() == text.lines.size() && shown.back() == "END", "History lost its last page"
		);
		iTextData history;
		history.source_text = "a\nb\n\nc\n\nd";
		history.layout_for(&object);
		check(
			history.lines == vangers::text::Lines{"a", "b", "c", "", "d"},
			"History must skip a page-top separator, not a blank inside the page"
		);
		while (object.ElementList->last) {
			auto *el = (iScreenElement *)object.ElementList->last;
			object.remove_element(el);
			if (small_font)
				delete (iS_StringElement *)el;
			else
				delete (iStringElement *)el;
		}
	}
	if (!ttf) {
		iScreenObject narrow;
		narrow.SizeX = 700;
		narrow.SizeY = 18;
		auto *row = new iS_StringElement;
		row->space = 0;
		narrow.add_element(row);
		iTextData text;
		text.source_text =
			std::string(1200, 'i'); // No flow flag is required for measured wrapping.
		text.copy(&narrow);
		check(std::strlen(row->string) > iS_STR_LEN, "Measured body still has the old scalar cap");
		std::string restored = row->string;
		while (!text.eof()) {
			text.copy(&narrow);
			restored += row->string;
		}
		check(restored == text.source_text, "Narrow unbroken text lost data across pages");
		narrow.remove_element(row);
		delete row;
	}

	// Display rows no longer obey editable-input caps. Cloning the element must
	// preserve the same owned capacity, including multi-byte UTF-8 text.
	std::string long_line;
	for (int i = 0; i < 400; ++i)
		long_line += "Ё日😀";
	iStringElement large_source, large_copy;
	large_source.init_text_line(long_line);
	large_source.copy(&large_copy);
	check(large_copy.string == long_line, "STRING clone truncated a dynamic display row");
	iS_StringElement small_source, small_copy;
	small_source.init_text_line(long_line);
	small_source.copy(&small_copy);
	check(small_copy.string == long_line, "S_STRING clone truncated a dynamic display row");

	// Exercise the production previous-page entry point, including exact full pages.
	iScreen screen;
	iScreenObject object;
	screen.curObj = &object;
	iObjID id;
	id.init("Text00", 0, &object);
	screen.ObjIDs->connect(&id);
	for (int i = 0; i < 2; ++i)
		object.add_element(new iStringElement);
	iTextData text;
	iScrDisp->curText = &text;
	for (int count : {3, 4, 5, 6}) {
		std::vector<std::string> lines;
		for (int i = 0; i < count; ++i)
			lines.push_back(std::to_string(i));
		text.lines = lines;
		text.layout_ready = true;
		text.layout_rows = 2;
		text.curLine = count;
		text.flags |= iTEXT_EOF;
		check(iScrDisp->copy_text_prev(&screen, 0) == 0, "Previous page rejected");
		const int expected = ((count - 1) / 2 - 1) * 2;
		check(
			std::string(((iStringElement *)object.ElementList->first)->string) ==
				std::to_string(expected),
			"Previous page skips or repeats rows"
		);
	}
	setLang(ENGLISH);
	text.ID = 1;
	iTextData following;
	following.ID = 2;
	following.layout_ready = true;
	following.layout_rows = 2;
	iScrDisp->texts->connect(&text);
	iScrDisp->texts->connect(&following);
	iScrDisp->curScr = &screen;
	// Borrowing a legacy layout is independent of the selected text language.
	setLang(RUSSIAN);
	iScrDisp->curText = nullptr;
	iScrDisp->prev_text();
	check(!iScrDisp->curText, "Previous history selected a document before initialization");
	iScrDisp->next_text();
	check(iScrDisp->curText == &text, "English fallback history depends on Language");
	following.ID = 42; // A package need not use adjacent legacy numeric IDs.
	iScrDisp->next_text();
	check(iScrDisp->curText == &following, "History skipped a nonconsecutive document ID");
	iScrDisp->next_text();
	check(iScrDisp->curText == &text, "History failed to wrap within the loaded package");
	iScrDisp->prev_text();
	check(iScrDisp->curText == &text, "Previous history wrapped before the first document");
	for (int count : {0, 1, 4, 5}) {
		std::vector<std::string> lines;
		for (int i = 0; i < count; ++i)
			lines.push_back(std::to_string(i));
		text.lines = lines;
		text.reset();
		following.curLine = 1;
		iScrDisp->curText = &following;
		iScreenEvent event;
		iScrDisp->ActiveEv = &event;
		check(
			iScrDisp->copy_text_prev(&screen, 0) == 1 && iScrDisp->curText == &text,
			"Previous document selection failed"
		);
		// The existing script schedules this second invocation after the transition.
		check(iScrDisp->copy_text_prev(&screen, 0) == 0, "Previous document last page failed");
		const auto value = std::string(((iStringElement *)object.ElementList->first)->string);
		check(
			count ? value == std::to_string((count - 1) / 2 * 2) : value == " ",
			"Previous document last page is off by one"
		);
	}
	iScrDisp->texts->dconnect(&text);
	iScrDisp->texts->dconnect(&following);
	iScrDisp->curScr = nullptr;

	screen.ObjIDs->dconnect(&id);
	iScrDisp->curText = nullptr;
	while (object.ElementList->last) {
		auto *el = (iStringElement *)object.ElementList->last;
		object.remove_element(el);
		delete el;
	}
	free_dispatcher(false);
	free_hfonts();
	for (int f = 0; f < AS_NUM_FONTS_32; ++f)
		delete aScrFonts32[f];
	delete[] aScrFonts32;
	aScrFonts32 = nullptr;
}

void input() {
	test::init_video();
	// Catalog labels are already UTF-8, including the control-removal fallback.
	setLang(RUSSIAN);
	check(std::string(iGetKeyNameText(0)) == "НЕТ", "Empty control lost the selected locale");
	{
		iScreenObject object;
		iStringElement element;
		object.add_element(&element);
		element.init_string("old binding");
		std::array<iStringElement *, iKEY_MAX_ID * iKEY_OBJECT_SIZE> controls{};
		controls[iKEY_MOVE_FORWARD * iKEY_OBJECT_SIZE] = &element;
		iControlsStr = controls.data();
		iDeleteControl(0, -1); // With no control model, the fixture's code is unbound.
		check(std::string(element.string) == "НЕТ", "Control removal decoded UTF-8 as CP866");
		iInitControlObjects();
		check(std::string(element.string) == "НЕТ", "Control refresh corrupted a catalog label");
		iControlsStr = nullptr;
		object.remove_element(&element);
	}
	iScrDisp = new iScreenDispatcher;
	std::vector<char> heap(1 << 20);
	iMemHeap = heap.data();
	iHeapSize = heap.size();
	iHeapOffs = 0;
	KeyBuf = new KeyBuffer;
	iFrameFlag = 0;
	for (bool small_font : {false, true}) {
		iScreenObject object;
		iScreenElement *element =
			small_font ? static_cast<iScreenElement *>(new iS_StringElement) : new iStringElement;
		object.add_element(element);
		char *value = small_font ? static_cast<iS_StringElement *>(element)->string
								 : static_cast<iStringElement *>(element)->string;
		std::strcpy(value, "Ё");
		iScrDisp->cur_max_input = 6;
		iScrDisp->init_input_string(element);
		const auto text = [&](const char *s) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_TEXT_INPUT;
			ev.text.text = s;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			iScrDisp->input_string_quant();
		};
		const auto key = [&](SDL_Keycode code) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_KEY_DOWN;
			ev.key.key = code;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			iScrDisp->input_string_quant();
		};
		const auto edit = [&](const char *s) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_TEXT_EDITING;
			ev.edit.text = s;
			::key(&ev);
			iScrDisp->input_string_quant();
		};
		edit("にほん");
		key(SDLK_BACKSPACE);
		key(SDLK_ESCAPE);
		key(SDLK_RETURN);
		check(
			vangers::ime::composing() && (iScrDisp->flags & SD_INPUT_STRING) &&
				std::string(value) == "Ё_",
			"IME keys leaked into the player name"
		);
		edit("");
		check(!vangers::ime::composing() && std::string(value) == "Ё_", "Preedit cancel failed");
		edit("にほん");
		text("日本");
		check(std::string(value) == "Ё日本_" && !vangers::ime::composing(), "IME commit failed");
		key(SDLK_ESCAPE);
		iScrDisp->init_input_string(element);
		text("ж日😀abc");
		check(std::string(value) == "Ёж日😀a_", "SDL event must append whole scalars up to limit");
		key(SDLK_BACKSPACE);
		key(SDLK_LEFT);
		check(std::string(value) == "Ёж日_", "Backspace/left split a scalar");
		key(SDLK_ESCAPE);
		check(std::string(value) == "Ё", "Escape did not restore original UTF-8");
		iScrDisp->init_input_string(element);
		text("ж日😀");
		key(SDLK_RETURN);
		check(std::string(value) == "Ёж日😀", "Return lost the last scalar/cursor");
		check(!(iScrDisp->flags & SD_INPUT_STRING), "Return did not finish input");
		{
			SDL_VirtualJoystickDesc desc{};
			SDL_INIT_INTERFACE(&desc);
			desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
			desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
			desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
			desc.name = "Vangers Test Virtual Gamepad";
			const SDL_JoystickID virtual_id = SDL_AttachVirtualJoystick(&desc);
			check(virtual_id != 0, "Failed to attach SDL virtual gamepad");
			struct GamepadGuard {
				SDL_JoystickID id;
				~GamepadGuard() {
					XGamepadCleanup();
					if (id)
						SDL_DetachVirtualJoystick(id);
				}
			} gamepad_guard{virtual_id};
			vangers::settings::settings_manager().get_mutable().input.controller.enabled = true;
			check(XGamepadInit(), "XGamepadInit did not open virtual gamepad");
			const SDL_JoystickID gamepad_id = SDL_GetGamepadID(XGamepadHandle());
			const SDL_JoystickID synthetic_id = std::numeric_limits<SDL_JoystickID>::max();
			const auto pad = [&](SDL_GamepadButton button, SDL_JoystickID which) {
				SDL_Event ev{};
				ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
				ev.gbutton.which = which;
				ev.gbutton.button = static_cast<Uint8>(button);
				ev.gbutton.down = true;
				KeyBuf->put(&ev, CUR_KEY_PRESSED);
				iScrDisp->input_string_quant();
			};
			std::strcpy(value, "Ё");
			iScrDisp->init_input_string(element);
			edit("にほん");
			pad(SDL_GAMEPAD_BUTTON_SOUTH, gamepad_id);
			check(
				(iScrDisp->flags & SD_INPUT_STRING) && vangers::ime::composing(),
				"Gamepad confirm committed active IME preedit in iscreen"
			);
			pad(SDL_GAMEPAD_BUTTON_EAST, gamepad_id + 1);
			check(
				(iScrDisp->flags & SD_INPUT_STRING) && vangers::ime::composing(),
				"Inactive controller cancelled iscreen text input"
			);
			pad(SDL_GAMEPAD_BUTTON_EAST, synthetic_id);
			check(
				(iScrDisp->flags & SD_INPUT_STRING) && vangers::ime::composing(),
				"Synthetic gamepad button cancelled iscreen text input"
			);
			pad(SDL_GAMEPAD_BUTTON_EAST, gamepad_id);
			check(
				!(iScrDisp->flags & SD_INPUT_STRING) && !vangers::ime::composing() &&
					std::string(value) == "Ё",
				"Gamepad cancel did not cancel iscreen text input during IME"
			);
			iScrDisp->init_input_string(element);
			text("ж");
			pad(SDL_GAMEPAD_BUTTON_SOUTH, gamepad_id);
			check(
				!(iScrDisp->flags & SD_INPUT_STRING) && std::string(value) == "Ёж",
				"Gamepad confirm did not commit iscreen text input"
			);

			// Lobby chat (iScreenChat) keeps SDL text input active; menu_cancel/pause must
			// still map to SDL_SCANCODE_ESCAPE so mainmenu.scr exits back to Server Info.
			struct LobbyChatGuard {
				int prev_on = iChatON;
				int prev_screen_chat = iScreenChat;
				int prev_actint = actIntLog;
				~LobbyChatGuard() {
					vangers::ime::stop();
					iChatON = prev_on;
					iScreenChat = prev_screen_chat;
					actIntLog = prev_actint;
				}
			} lobby_guard;
			iChatON = 1;
			iScreenChat = 1;
			actIntLog = 0;
			vangers::ime::start();
			const auto lobby_code = [&](SDL_GamepadButton button, SDL_JoystickID which) {
				SDL_Event ev{};
				ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
				ev.gbutton.which = which;
				ev.gbutton.button = static_cast<Uint8>(button);
				ev.gbutton.down = true;
				return iGamepadButtonEventCode(ev);
			};
			check(
				lobby_code(SDL_GAMEPAD_BUTTON_EAST, gamepad_id) == SDL_SCANCODE_ESCAPE,
				"Gamepad menu_cancel did not map to Escape in lobby chat"
			);
			check(
				lobby_code(SDL_GAMEPAD_BUTTON_START, gamepad_id) == SDL_SCANCODE_ESCAPE,
				"Gamepad pause did not map to Escape in lobby chat"
			);
			check(
				lobby_code(SDL_GAMEPAD_BUTTON_EAST, gamepad_id + 1) != SDL_SCANCODE_ESCAPE,
				"Inactive controller mapped to Escape in lobby chat"
			);
			check(
				lobby_code(SDL_GAMEPAD_BUTTON_EAST, synthetic_id) != SDL_SCANCODE_ESCAPE,
				"Synthetic button mapped to Escape in lobby chat"
			);
		}
		element->flags |= EL_KEY_NAME;
		std::strcpy(value, "Space");
		iScrDisp->init_input_string(element);
		const auto rebind_key = [&](SDL_Scancode scancode, SDL_Keycode keycode) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_KEY_DOWN;
			ev.key.scancode = scancode;
			ev.key.key = keycode;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			iScrDisp->input_string_quant();
		};
		rebind_key(SDL_SCANCODE_X, SDLK_X);
		check(
			!(iScrDisp->flags & SD_INPUT_STRING) && iScreenLastInput == SDL_SCANCODE_X &&
				std::string(value) == iGetKeyNameText(SDL_SCANCODE_X, lang()),
			"SDL_SCANCODE_X must bind X instead of matching SDLK_ESCAPE"
		);
		iScrDisp->init_input_string(element);
		rebind_key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
		check(
			!(iScrDisp->flags & SD_INPUT_STRING) && iScreenLastInput == SDL_SCANCODE_ESCAPE &&
				std::string(value) == iGetKeyNameText(SDL_SCANCODE_X, lang()),
			"SDL_SCANCODE_ESCAPE must cancel rebinding and restore previous label"
		);
		// EL_JOYSTICK_KEY must accept only real gamepad buttons (SDLK_GAMEPAD_BUTTON_MASK),
		// not high-numbered keyboard scancodes (>= 256) such as media/navigation keys.
		const char *media_name = iGetKeyNameText(SDL_SCANCODE_MEDIA_PLAY, lang());
		check(
			media_name && media_name[0] != '\0',
			"SDL_SCANCODE_MEDIA_PLAY must resolve to a non-empty key name"
		);
		element->flags |= EL_JOYSTICK_KEY;
		std::strcpy(value, "Joy");
		iScrDisp->init_input_string(element);
		rebind_key(
			SDL_SCANCODE_MEDIA_PLAY,
			SDL_GetKeyFromScancode(SDL_SCANCODE_MEDIA_PLAY, SDL_KMOD_NONE, false)
		);
		check(
			(iScrDisp->flags & SD_INPUT_STRING) != 0,
			"EL_JOYSTICK_KEY accepted a keyboard scancode >= 256"
		);
		{
			SDL_Event ev{};
			ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
			ev.gbutton.which = 1;
			ev.gbutton.button = static_cast<Uint8>(SDL_GAMEPAD_BUTTON_SOUTH);
			ev.gbutton.down = true;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			iScrDisp->input_string_quant();
		}
		check(
			!(iScrDisp->flags & SD_INPUT_STRING) &&
				iScreenLastInput == (SDL_GAMEPAD_BUTTON_SOUTH | SDLK_GAMEPAD_BUTTON_MASK),
			"EL_JOYSTICK_KEY rejected a real gamepad button"
		);
		object.flags &= ~OBJ_REDRAW;
		iScrDisp->drwObjHeap->init_list();
		iHeapOffs = 0;
		object.remove_element(element);
		if (small_font)
			delete static_cast<iS_StringElement *>(element);
		else
			delete static_cast<iStringElement *>(element);
	}
	delete KeyBuf;
	KeyBuf = nullptr;
	iMemHeap = nullptr;
	iHeapSize = 0;
	free_dispatcher(false);
	XGR_Finit();
}

void cadence() {
	MainMenuRTO menu;
	FirstEscaveRTO first;
	EscaveRTO escave;
	for (const XRuntimeObject *object :
		std::array<const XRuntimeObject *, 3>{&menu, &first, &escave}) {
		check(object->Timer == 50 && object->PresentationsPerQuant == 3, "Wrong UI rates");
		xt::FrameCadence clock(0, object->Timer, object->PresentationsPerQuant);
		Uint64 now = 0;
		int ticks = 0;
		for (int frame = 1; frame <= 3600; ++frame) {
			now += frame % 7; // variable render + logic cost
			const auto sleep = clock.delay(now);
			check(sleep > 0, "UI failed to sleep");
			now += sleep;
			check(now == frame * 1000 / 60, "Presentation drifted");
			if (clock.advance(now)) {
				++ticks;
				check(now == ticks * 50, "Logic advanced off the 50 ms boundary");
			}
		}
		check(ticks == 1200 && now == 60000, "Wrong number of ticks per minute");
		check(!clock.advance(now + 35) && clock.delay(now + 35) == 15, "Replayed a missed frame");
		check(clock.advance(now + 51) && clock.delay(now + 51) == 15, "Oversleep caused drift");
		check(clock.advance(now + 120) && clock.delay(now + 120) == 13, "Slow frame shifted logic");
		check(clock.advance(now + 800) && clock.delay(now + 800) == 16, "Replayed stalled ticks");
		check(!clock.advance(now + 816) && clock.advance(now + 850), "Bad post-stall cadence");
	}
	check(
		GameQuantRTO(16).PresentationsPerQuant == 1 && LoadingRTO1().PresentationsPerQuant == 1 &&
			LoadingRTO2().PresentationsPerQuant == 1 && LoadingRTO3().PresentationsPerQuant == 1 &&
			PaletteTransformRTO().PresentationsPerQuant == 1 &&
			FirstEscaveOutRTO().PresentationsPerQuant == 1 &&
			EscaveOutRTO().PresentationsPerQuant == 1,
		"Game or transition opted into UI subframes"
	);
}

void check_escave_drag() {
	// The button was released before the logic tick. Apply just the held
	// portion of the drag to the escave's scrolling question menu.
	iBitmapElement background;
	background.SizeX = 400;
	actIntDispatcher escave;
	escave.flags = AS_ISCREEN;
	escave.qMenu = new fncMenuSet;
	auto &menu = *escave.qMenu;
	menu.flags = FMC_DATA_INIT;
	menu.ScreenX = menu.ScreenY = 0;
	menu.ScreenSizeX = menu.ScreenSizeY = 400;
	menu.data = &background;
	menu.redraw_data = new iBitmapElement;
	menu.redraw_data->SizeX = 1000;
	menu.PosX = -500;
	escave.iKeyQuant();
	check(menu.PosX == -100, "Escave drag lost the held movement or applied the released one");
}

void check_cursor_overlay(iScreen &screen) {
	// Repeated presentations, including tooltip changes, leave the UI intact.
	auto *overlay = XGR_Obj.get_2d_render_buffer();
	const auto size = XGR_MAXX * XGR_MAXY;
	std::fill_n(overlay, size, 42);
	auto *prompt = new XGR_MousePromptData(0, 0, 800, 600, XGR_FONT0_8x8);
	screen.promptData->AddElement(prompt);
	XGR_MouseSetPromptData(screen.promptData);
	for (const auto text : {"test", "a longer prompt", "short"}) {
		prompt->init_text(text);
		XGR_MouseObj.InitPrompt();
		XGR_Flip();
		check(XGR_MouseObj.flags & XGM_PROMPT_ACTIVE, "Missing tooltip");
		check(
			std::all_of(overlay, overlay + size, [](auto p) { return p == 42; }),
			"Presentation left cursor or tooltip pixels on the UI"
		);
	}
}

SDL_JoystickID attach_cursor_gamepad() {
	SDL_VirtualJoystickDesc desc{};
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	desc.name = "Vangers Cursor Test";
	// XGamepadInit opens the first controller, even on hosts with real hardware.
	desc.vendor_id = 0xF00D;
	desc.product_id = 0x0060;
	SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0xF00D/0x0060");
	const auto id = SDL_AttachVirtualJoystick(&desc);
	auto &settings = vangers::settings::settings_manager();
	settings.load();
	settings.get_mutable().input = vangers::settings::default_settings().input;
	check(
		id && XGamepadInit() && SDL_GetGamepadID(XGamepadHandle()) == id,
		"Cannot open virtual gamepad"
	);
	xtEventQuant(); // prime physical ownership
	return id;
}

void check_gamepad_cursor(const iScreenEvent *click) {
	const auto &events = iScrDisp->mouseEvents;
	const auto id = attach_cursor_gamepad();
	auto *stick = SDL_GetGamepadJoystick(XGamepadHandle());
	check(SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, true), "Cannot press");
	xtEventQuant();
	xtEventQuant();
	check(SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, false), "Cannot release");
	xtEventQuant();
	check(
		events.size() == 1 && events[0].code == iMOUSE_LEFT_PRESS_CODE &&
			!XGR_MouseObj.lBt.Pressed && KeyBuf->size == 1,
		"Gamepad edge was lost or doubled across subframes"
	);
	check(
		!iQuantSecond() && events.empty() && !KeyBuf->size && iScrDisp->ActiveEv == click,
		"Gamepad edge not consumed"
	);
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Gamepad click fired twice");

	// Record the physical order explicitly, independently of the final snapshot.
	auto edge = [&](SDL_GamepadButton button, bool down) {
		check(SDL_SetJoystickVirtualButton(stick, button, down), "Cannot change gamepad button");
		SDL_UpdateGamepads();
	};
	auto tap = [&](SDL_GamepadButton button) {
		edge(button, true);
		edge(button, false);
	};
	tap(SDL_GAMEPAD_BUTTON_SOUTH);
	xtEventQuant();
	check(
		events.size() == 1 && events.front().code == iMOUSE_LEFT_PRESS_CODE &&
			!XGR_MouseObj.lBt.Pressed,
		"Lost a complete gamepad tap between two polls"
	);
	check(!iQuantSecond() && events.empty() && !KeyBuf->size, "Tap was not consumed");
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Tap fired twice");

	// In cursor mode South produces a mouse press, not Return. A later
	// navigation key must not start its script ahead of that press.
	auto *down = new iScreenEvent;
	down->add_scancode(SDL_SCANCODE_DOWN);
	down->time = 2;
	iScrDisp->curScr->add_event(down);
	tap(SDL_GAMEPAD_BUTTON_SOUTH);
	xtEventQuant();
	edge(SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
	xtEventQuant();
	check(
		events.size() == 1 && events.front().code == iMOUSE_LEFT_PRESS_CODE && KeyBuf->size == 2,
		"Cursor confirmation was not queued before navigation"
	);
	check(!iQuantSecond() && iScrDisp->ActiveEv == click, "Navigation overtook the cursor click");
	edge(SDL_GAMEPAD_BUTTON_DPAD_DOWN, false);
	xtEventQuant();
	check(
		!iQuantSecond() && !iScrDisp->ActiveEv && events.empty() && !KeyBuf->size,
		"Cursor confirmation or navigation replayed"
	);

	XGamepadUseFocusNavigation();
	auto expect_button = [](SDL_GamepadButton button) {
		const auto *event = KeyBuf->get();
		check(
			event && event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
				event->gbutton.button == button,
			"Gamepad buttons out of order"
		);
	};
	auto expect_key = [](SDL_Scancode code) {
		const auto *event = KeyBuf->get();
		check(
			event && XGamepadGeneratedKeyEvent(*event) && event->key.scancode == code,
			"Generated key did not immediately follow its physical press"
		);
	};
	tap(SDL_GAMEPAD_BUTTON_SOUTH);
	tap(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
	xtEventQuant();
	expect_button(SDL_GAMEPAD_BUTTON_SOUTH);
	expect_key(SDL_SCANCODE_RETURN);
	expect_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN);

	// The polled Start is still held, but the later South tap is already up.
	edge(SDL_GAMEPAD_BUTTON_START, true);
	tap(SDL_GAMEPAD_BUTTON_SOUTH);
	xtEventQuant();
	expect_button(SDL_GAMEPAD_BUTTON_START);
	expect_key(SDL_SCANCODE_ESCAPE);
	expect_button(SDL_GAMEPAD_BUTTON_SOUTH);
	expect_key(SDL_SCANCODE_RETURN);
	xtEventQuant();
	check(!KeyBuf->size && events.empty(), "Held Start replayed or confirm clicked");
	edge(SDL_GAMEPAD_BUTTON_START, false);

	edge(SDL_GAMEPAD_BUTTON_SOUTH, true);
	tap(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
	xtEventQuant();
	expect_button(SDL_GAMEPAD_BUTTON_SOUTH);
	expect_key(SDL_SCANCODE_RETURN);
	expect_button(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
	xtEventQuant();
	check(!KeyBuf->size && events.empty(), "Held confirm replayed after navigation");
	edge(SDL_GAMEPAD_BUTTON_SOUTH, false);
	auto previous = SDL_GetTicks();
	xtEventQuant();
	auto previousEnd = SDL_GetTicks();
	check(!KeyBuf->size && events.empty(), "Gamepad tap was replayed on the next poll");
	check(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTX, 32767), "Cannot set stick");
	const int x = XGR_MouseObj.PosX;
	Uint64 minElapsed = 0, maxElapsed = 0;
	for (const auto delay : {16, 17, 17}) {
		const auto before = XGR_MouseObj.PosX;
		SDL_Delay(delay);
		const auto now = SDL_GetTicks();
		xtEventQuant();
		const auto end = SDL_GetTicks();
		// Bound the real sample time, including scheduler jitter and the 100 ms stall cap.
		minElapsed += std::min<Uint64>(now - previousEnd, 100);
		maxElapsed += std::min<Uint64>(end - previous, 100);
		previous = now;
		previousEnd = end;
		check(XGR_MouseObj.PosX > before, "Right stick did not move on an input-only frame");
	}
	const auto distance = XGR_MouseObj.PosX - x;
	check(
		distance >= int(minElapsed * 0.6) - 1 && distance <= int(maxElapsed * 0.6) + 1 &&
			events.size() == 3,
		"Stick motion did not integrate 600 pixels/s across subframes"
	);
	XGamepadCleanup();
	SDL_DetachVirtualJoystick(id);
}

void with_cursor(void (*run)(iScreen &)) {
	XMsgBuf = new XMessageBuffer;
	test::init_video();
	XGR_Obj.set_resolution(800, 600);
	XGR_Obj.set_is_scaled_renderer(true);
	iScreen screen;
	screen.curObj = nullptr;
	iScrDisp = new iScreenDispatcher;
	iScrDisp->curScr = &screen;
	iScreenActive = 1;
	KBD_init();
	MS_init();
	xtEventQuant();
	iKeyClear();

	run(screen);

	XGR_MouseSetPromptData(nullptr);
	iScreenActive = 0;
	delete KeyBuf;
	KeyBuf = nullptr;
	free_dispatcher(false);
	XGR_Finit();
	SDL_Quit();
	delete XMsgBuf;
	XMsgBuf = nullptr;
}

void motion(int x, int y = 100) {
	SDL_Event event{};
	event.type = SDL_EVENT_MOUSE_MOTION;
	event.motion.x = x;
	event.motion.y = y;
	check(SDL_PushEvent(&event), "Cannot queue motion");
}

void button(bool down, Uint8 which = SDL_BUTTON_LEFT) {
	SDL_Event event{};
	event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	event.button.button = which;
	check(SDL_PushEvent(&event), "Cannot queue button");
}

void cursor(iScreen &screen) {
	check_cursor_overlay(screen);

	auto *target = new iScreenObject;
	target->PosX = target->PosY = 90;
	target->SizeX = target->SizeY = 20;
	screen.objList->connect(target);
	auto *click = new iScreenEvent;
	click->add_scancode(iMOUSE_LEFT_PRESS_CODE);
	click->time = 2;
	target->add_event(click);
	motion(100);
	button(true);
	xtEventQuant();
	check(!(XGR_MouseObj.flags & XGM_PROMPT_ACTIVE), "Moving left a stale tooltip");
	motion(200);
	button(false);
	SDL_Event keyEvent{};
	keyEvent.type = SDL_EVENT_KEY_DOWN;
	keyEvent.key.scancode = SDL_SCANCODE_A;
	check(SDL_PushEvent(&keyEvent), "Cannot queue key");
	xtEventQuant();
	button(true);
	button(false);
	motion(300);
	keyEvent.type = SDL_EVENT_KEY_UP;
	check(SDL_PushEvent(&keyEvent), "Cannot queue key release");
	xtEventQuant();
	const auto &events = iScrDisp->mouseEvents;
	check(
		events.size() == 5 && events[1].x == 100 && events[2].left && events[3].x == 200 &&
			!events[4].left && events[4].x == 300,
		"Lost clicks, hover or drag state between ticks"
	);
	check(!iScrDisp->ActiveEv && KeyBuf->size == 1, "Input consumed before logic");
	check_escave_drag();
	check(
		!iQuantSecond() && iScrDisp->ActiveEv == click && click->cur_time == 1 &&
			click->mouseX == 100,
		"Motion retargeted a pending click"
	);
	check(
		events.empty() && !KeyBuf->size && !iQuantSecond() && !iScrDisp->ActiveEv,
		"Input replayed or script timer advanced twice"
	);

	auto *hover = new iScreenEvent;
	hover->add_scancode(iMOUSE_MOVE_CODE);
	hover->time = 2;
	target->add_event(hover);
	motion(100);
	xtEventQuant();
	xtEventQuant();
	check(!iQuantSecond() && iScrDisp->ActiveEv == hover, "The next poll lost a hover");
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Hover advanced more than once");

	auto *shortcut = new iScreenEvent;
	shortcut->add_scancode(SDL_SCANCODE_A);
	shortcut->time = 2;
	screen.add_event(shortcut);
	for (auto type : {SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP}) {
		keyEvent.type = type;
		check(SDL_PushEvent(&keyEvent), "Cannot queue key tap");
		xtEventQuant();
	}
	check(!iQuantSecond() && iScrDisp->ActiveEv == shortcut, "The next poll lost a key press");
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Key fired twice");

	check_gamepad_cursor(click);

	// Neither input queue has unconditional priority, even in the same poll.
	motion(100);
	for (bool keyFirst : {true, false}) {
		keyEvent.type = SDL_EVENT_KEY_DOWN;
		if (keyFirst)
			check(SDL_PushEvent(&keyEvent), "Cannot queue earlier shortcut");
		button(true);
		button(false);
		if (!keyFirst)
			check(SDL_PushEvent(&keyEvent), "Cannot queue later shortcut");
		keyEvent.type = SDL_EVENT_KEY_UP;
		check(SDL_PushEvent(&keyEvent), "Cannot queue shortcut release");
		xtEventQuant();
		check(
			!iQuantSecond() && iScrDisp->ActiveEv == (keyFirst ? shortcut : click),
			"Keyboard and mouse scripts started in the wrong order"
		);
		check(!iQuantSecond() && !iScrDisp->ActiveEv, "Ordered input was replayed");
	}
}

void hover(iScreen &screen) {
	auto row = [&](int y) {
		auto *target = new iScreenObject;
		target->PosX = 90;
		target->PosY = y;
		target->SizeX = target->SizeY = 20;
		screen.objList->connect(target);
		auto *event = new iScreenEvent;
		event->add_scancode(iMOUSE_MOVE_CODE);
		event->time = 2;
		target->add_event(event);
		return event;
	};
	row(90);
	auto *last = row(130);
	motion(100, 100);
	xtEventQuant();
	motion(100, 140);
	xtEventQuant();
	check(
		!iQuantSecond() && iScrDisp->ActiveEv == last, "Intermediate hover locked out the final row"
	);
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Hover replayed on the next tick");
	motion(100, 100);
	xtEventQuant();
	motion(100, 170);
	xtEventQuant();
	check(!iQuantSecond() && !iScrDisp->ActiveEv, "Hover fired after leaving the row");
}

void shop_click(iScreen &screen) {
	actIntDispatcher escave;
	aScrDisp = &escave;
	escave.flags = AS_ISCREEN | AS_ISCREEN_INV_MODE;
	escave.secondMatrix = nullptr;
	aciLocationInfo location;
	location.objList[ACI_MECHOS_AVI_ID] = nullptr;
	escave.curLocData = &location;
	XGR_MouseSetPromptData(screen.promptData);
	iEvLineID = ITEMS_LIST_MODE;
	auto *menu = new fncMenu;
	escave.add_imenu(menu);
	menu->type = SHOP_ITEMS_MENU_ID;
	menu->PosX = menu->PosY = 100;
	menu->SizeX = menu->SizeY = 40;
	menu->VItems = 2;
	auto add_row = [&](int id) {
		auto *item = new invItem;
		item->ID = id;
		escave.add_iitem(item);
		auto *row = new fncMenuItem;
		row->fnc_code = id;
		row->SizeY = 20;
		row->space = 0;
		menu->add_item(row);
	};
	add_row(1);
	add_row(2);
	menu->firstItem = static_cast<fncMenuItem *>(menu->items->first);
	auto *choose = new iScreenEvent;
	choose->add_scancode(iMOUSE_LEFT_PRESS_CODE);
	iScreenEventCommand command;
	command.EvType = EV_SEND2ACTINT;
	command.value = EV_CHOOSE_SHOP_ITEM - ACI_MAX_EVENT;
	choose->add_command(&command);
	screen.add_event(choose);

	auto queue_choice = [&] {
		iScrDisp->dispatch_input(false);
		escave.iKeyQuant();
		iScrDisp->mouseEvents.clear();
		iScrDisp->EventQuant();
		check(escave.events->size == 1, "Shop click was not deferred");
	};

	// The shop handles the command one tick after the iScreen script queued it.
	for (const int finalX : {110, 200}) {
		menu->flags |= FM_ACTIVE;
		menu->curItem = static_cast<fncMenuItem *>(menu->items->last);
		menu->curFunction = 2;
		iShopItem = escave.get_iitem(2);
		motion(110, 110);
		button(true);
		button(false);
		xtEventQuant();
		motion(finalX, 130);
		xtEventQuant();
		queue_choice();
		escave.EventQuant();
		check(
			iShopItem == escave.get_iitem(1) && !(menu->flags & FM_ACTIVE),
			"Moving to another item or outside the list retargeted a shop click"
		);
	}

	// Arrow actions are relative to the selected row at press time. Cross row 9
	// and return to Down, either before or after the script queues the command.
	for (int id = 3; id <= 12; ++id)
		add_row(id);
	menu->VItems = 10;
	menu->SizeY = 240;
	menu->down_obj->SizeY = 10;
	for (const bool queued : {false, true}) {
		menu->flags |= FM_ACTIVE;
		menu->firstItem = menu->get_fnc_item(1);
		menu->curItem = menu->get_fnc_item(10);
		menu->curFunction = 10;
		iShopItem = escave.get_iitem(10);
		menu->init_redraw();
		const int down = menu->PosY + menu->down_obj->PosY + 5;
		const int ninth = menu->PosY + menu->get_fnc_item(9)->PosY + 5;
		motion(110, down);
		button(true);
		button(false);
		xtEventQuant();
		if (queued)
			queue_choice();
		motion(110, ninth);
		xtEventQuant();
		motion(110, down);
		xtEventQuant();
		if (!queued)
			queue_choice();
		escave.iKeyQuant();
		iScrDisp->mouseEvents.clear();
		escave.EventQuant();
		check(
			menu->curFunction == 11 && iShopItem == escave.get_iitem(11) &&
				(menu->flags & FM_ACTIVE),
			"Post-click hover changed the shop Down arrow's starting row"
		);
	}
	choose->CommSeq->dconnect(&command);
	CurEvComm = nullptr;
	iShopItem = nullptr;
	aScrDisp = nullptr;
}

void sustained_music_drag(
	aciScreenDispatcher &pause,
	aciScreenEvent &drag,
	aciScreenScroller &slider
) {
	// Mirror pause.inc: the music setter is one script step after the scroller.
	drag.Stop();
	auto *set = new aciScreenEventCommand;
	set->code = ACS_EXT_EVENT;
	set->data[0] = ACS_SET_MUSIC_VOLUME;
	set->StartTimer = 1;
	drag.AddCommand(set);
	iScrollerElement volume;
	volume.maxValue = 100;
	iScreenOption current(iSCROLLER, 0, nullptr, "volume");
	iScreenOption maximum(iSCROLLER, 1, nullptr, "volume");
	current.objPtr = maximum.objPtr = &volume;
	std::array<iScreenOption *, iMAX_OPTION_ID> options{};
	options[iMUSIC_VOLUME_CUR] = &current;
	options[iMUSIC_VOLUME_MAX] = &maximum;
	iScrOpt = options.data();
	for (int tick = 1; tick <= 8; ++tick) {
		motion(slider.PosX + tick * 10);
		if (tick == 1)
			button(true);
		if (tick == 8)
			button(false);
		xtEventQuant();
		iScrDisp->dispatch_input(true);
		iScrDisp->mouseEvents.clear();
		pause.EventQuant();
		pause.FlushEvents();
		check(slider.CurValue == tick * 10, "Music slider stopped following the drag");
		if (tick == 1)
			check(volume.Value == 0, "Music setter ran ahead of the script");
		if (tick == 2)
			check(drag.CurTimer == 1, "Held drag restarted the pause script");
		if (tick >= 3)
			check(volume.Value == tick * 10, "Music setter starved during a sustained drag");
	}
	pause.EventQuant();
	check(
		!(drag.flags & ACS_EVENT_ACTIVE) && !pause.eventLine->size,
		"Released music slider kept its script running"
	);
	iScrOpt = nullptr;
	delete current.pLinks;
	delete maximum.pLinks;
}

void gamepad_pause_drag(aciScreenDispatcher &pause, aciScreenScroller &slider) {
	iPause = 1;
	const auto id = attach_cursor_gamepad();
	auto *stick = SDL_GetGamepadJoystick(XGamepadHandle());
	for (bool buffered : {false, true}) {
		check(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTX, 0), "Cannot center stick");
		motion(slider.PosX + 50);
		xtEventQuant();
		check(SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, true), "Cannot press");
		xtEventQuant();
		check(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTX, 20000), "Cannot drag");
		SDL_Delay(17);
		xtEventQuant();
		const int heldX = XGR_MouseObj.PosX + XGR_MouseObj.SpotX;
		check(XGR_MouseObj.lBt.Pressed && heldX > slider.PosX + 50, "Drag did not start");

		// The release may still be in SDL or already buffered by a blocking fade.
		check(
			SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, false), "Cannot release"
		);
		SDL_UpdateGamepads();
		if (buffered)
			xtClearMessageQueue();
		check(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTX, -20000), "Cannot move");
		SDL_Delay(17);
		xtEventQuant();
		check(
			!XGR_MouseObj.lBt.Pressed && XGR_MouseObj.PosX + XGR_MouseObj.SpotX < heldX,
			"Cursor did not move on the release frame"
		);
		iScrDisp->dispatch_input(true);
		pause.EventQuant();
		pause.FlushEvents();
		check(
			slider.CurValue == heldX - slider.PosX, "Stick motion after release dragged the slider"
		);
		iKeyClear();
	}
	XGamepadCleanup();
	SDL_DetachVirtualJoystick(id);
	iPause = 0;
}

void pause_drag(iScreen &) {
	actIntDispatcher escave;
	aScrDisp = &escave;
	escave.flags = AS_ISCREEN;
	aciScreenDispatcher pause;
	acsScrD = &pause;
	aciScreen screen;
	pause.curScr = &screen;
	auto *slider = new aciScreenScroller;
	slider->ID = ACS_MUSIC_VOLUME;
	slider->PosX = 100;
	slider->PosY = 90;
	slider->SizeY = 20;
	slider->SizeX = slider->MaxValue = 100;
	screen.AddObject(slider);
	auto *drag = new aciScreenEvent;
	drag->MaxTimer = 2;
	drag->AddKey(iMOUSE_LEFT_PRESS_CODE);
	drag->AddKey(iMOUSE_LEFT_MOVE);
	drag->AddKey(iMOUSE_RIGHT_PRESS_CODE);
	drag->AddKey(iMOUSE_RIGHT_MOVE);
	slider->AddEvent(drag);
	auto *change = new aciScreenEventCommand;
	change->code = ACS_CHANGE_SCROLLER;
	change->data[0] = slider->ID;
	drag->AddCommand(change);

	for (const auto which : {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT}) {
		motion(110);
		button(true, which);
		xtEventQuant();
		motion(140);
		motion(180);
		button(false, which);
		xtEventQuant();
		motion(120);
		xtEventQuant();
		iScrDisp->dispatch_input(true);
		iScrDisp->mouseEvents.clear();
		pause.EventQuant();
		check(pause.eventLine->size == 1, "A quick drag should queue one slider change");
		pause.FlushEvents();
		check(slider->CurValue == 80, "Pause slider lost the last held position");
	}
	gamepad_pause_drag(pause, *slider);
	sustained_music_drag(pause, *drag, *slider);
	acsScrD = nullptr;
	aScrDisp = nullptr;
}

void pickup_preview(iScreen &screen) {
	actIntDispatcher escave;
	aScrDisp = &escave;
	escave.flags = AS_ISCREEN | AS_ISCREEN_INV_MODE;
	escave.secondMatrix = nullptr;
	XGR_MouseSetPromptData(screen.promptData);
	iScreenOffs = 800;
	invMatrix matrix(2, 1);
	escave.curMatrix = &matrix;
	matrix.ScreenX = matrix.ScreenY = 100;
	matrix.ScreenSizeX = 2 * aCellSize;
	matrix.ScreenSizeY = aCellSize;
	matrix.matrix[0]->type = matrix.matrix[1]->type = AS_ITEM_CELL;
	auto *item = new invItem;
	item->ShapeLen = 1;
	item->ShapeX = new int[1]{};
	item->ShapeY = new int[1]{};
	item->ScreenSizeX = item->ScreenSizeY = 1;
	item->frame = new char[1]{};
	item->flags |= AS_ITEM_DATA_LOADED;
	check(matrix.put_item(0, 0, item), "Cannot populate the inventory");
	motion(105, 105);
	button(true);
	button(false);
	xtEventQuant();
	motion(105 + aCellSize, 105);
	xtEventQuant();
	escave.iKeyQuant();
	check(escave.curItem == item && (escave.flags & AS_INV_MOVE_ITEM), "Missed inventory pickup");
	check(
		!(matrix.matrix[0]->flags & AS_IN_SHADOW) && (matrix.matrix[1]->flags & AS_IN_SHADOW),
		"Placement preview remained on the pickup cell"
	);
	MS_init();
	delete item;
	aScrDisp = nullptr;
}

void shadow_damage() {
	test::init_video();
	XGR_Obj.set_resolution(I_RES_X, I_RES_Y);
	auto *screen = XGR_Obj.get_active_render_buffer();
	const size_t screen_size = size_t(XGR_MAXX) * XGR_MAXY;
	std::vector<unsigned char> heights(H_SIZE * 2), colours(H_SIZE);
	auto *height_row = heights.data();
	auto *colour_row = colours.data();
	ivrtMap map;
	map.lineT = &height_row;
	map.lineTcolor = &colour_row;
	ivMap = &map;
	iYSetup(); // One map row in this isolated fixture.
	iRenderPrepare();
	for (const auto [x, offset] :
		{std::pair{100, 0}, std::pair{4, 0}, std::pair{4, int(H_SIZE) - I_RES_X}}) {
		std::fill(heights.begin(), heights.end(), 0);
		std::fill_n(heights.begin(), H_SIZE, 100);
		heights[x] = heights[x + 1] = 230;
		std::fill(colours.begin(), colours.end(), 7);
		std::fill(screen, screen + screen_size, 99);
		iScreenOffs = offset;
		iregRender(x, 0, x + 10, 0);
		check(
			std::all_of(screen, screen + screen_size, [](auto n) { return n == 99; }),
			"Map-only rendering unexpectedly copied pixels"
		);
		std::fill(colours.begin(), colours.end(), 7);
		iregRenderToScreen(x, 0, x + 10, 0);
		bool copied_shadow = false;
		for (int i = 0; i < I_RES_X; ++i) {
			const int map_x = i + offset;
			const bool relit = colours[map_x] == 0;
			check(screen[i] == (relit ? 0 : 99), "Did not copy exactly the relit scanline span");
			if (relit && (map_x < x || map_x > x + 11))
				copied_shadow = true;
		}
		check(copied_shadow, "Fixture did not exercise a shadow outside the object");
		check(
			std::all_of(screen + I_RES_X, screen + screen_size, [](auto n) { return n == 99; }),
			"Shadow copy overran the framebuffer"
		);
	}
	XGR_Finit();
	ivMap = nullptr;
	iScreenOffs = 0;
}

void menu_fallback_weight() {
	using vangers::actint::FontFamily;
	for (auto family : {FontFamily::Menu, FontFamily::Display}) {
		vangers::iscreen::ReliefFont face(*HFntTable[0], family);
		for (auto cp : {U'A', U'Ж', U'設', U'オ', U'語'}) {
			const auto &glyph = face.glyph(cp);
			const int w = glyph.bounds.w, h = glyph.bounds.h;
			// Compare against the same outline with the role's ordinary profile.
			vangers::iscreen::ReliefGlyph normal;
			normal.decorative = family == FontFamily::Menu;
			normal.outline = glyph.outline;
			const auto &actual = glyph.heights(w, h);
			const auto &reference = normal.heights(w, h);
			if (family == FontFamily::Menu && (cp == U'オ' || cp == U'語')) {
				const auto ink = [](const auto &heights) {
					return std::count_if(heights.begin(), heights.end(), [](auto v) {
						return v > HFONT_NULL_LEVEL;
					});
				};
				check(ink(actual) > ink(reference), "Menu fallback was not strengthened");
				check(glyph.advance == 42, "Menu fallback changed the cell width");
			} else {
				check(actual == reference, "Extra weight leaked into primary or Display relief");
			}
		}
	}
}

void relief(bool ttf, bool procedural = false) {
	font_fixture();
	iNumFonts = 3;
	init_hfonts();
	vangers::settings::settings_manager().get_mutable().video.ttf_text = ttf;
	std::vector<char> heap(1 << 20);
	iMemHeap = heap.data();
	iHeapSize = heap.size();
	iHeapOffs = 0;
	const int w = 240, h = 64;
	std::vector<unsigned char> heights(w * h, 128), scaled(w * h), blurred;
	std::string label = procedural ? "語が" : "Есть Ёж";
	iPutStr2buf(
		0, 0, 0, w, h, reinterpret_cast<unsigned char *>(label.data()), heights.data(), 0, 256, 5
	);
	check(
		std::any_of(heights.begin(), heights.end(), [](auto n) { return n > 128; }),
		"Relief has no raised height"
	);
	if (!ttf) {
		check(
			std::any_of(heights.begin(), heights.end(), [](auto n) { return n < 128; }),
			"Relief lost negative source height"
		);
	} else {
		check(
			std::all_of(
				heights.begin(), heights.end(), [](auto n) { return n >= 128 && n <= 170; }
			),
			"Procedural relief has invalid heights"
		);
		if (procedural)
			for (auto family :
				{vangers::actint::FontFamily::Menu, vangers::actint::FontFamily::Display}) {
				vangers::iscreen::ReliefFont face(*HFntTable[0], family);
				bool rejected_nul = false;
				try {
					face.width(std::string_view("a\0b", 3), 0);
				} catch (const std::invalid_argument &) {
					rejected_nul = true;
				}
				check(rejected_nul, "Relief width accepted an embedded NUL");
				for (char32_t cp : {U'A', U'Ж', U'Ё', U'ä', U'語', U'が', char32_t(0xe000)}) {
					// The TTF path must work even when legacy glyph height storage is absent.
					auto &legacy = *HFntTable[0]->data[vangers::settings::unicode_to_cp866(cp)];
					auto *saved = legacy.HeightMap;
					legacy.HeightMap = nullptr;
					auto glyph = face.glyph(cp);
					legacy.HeightMap = saved;
					check(glyph.source.empty(), "Text retained legacy heights");
					const auto uncached = glyph;
					check(
						glyph.heights(0, 50).empty() && glyph.heights(26, -1).empty(),
						"Invalid dimensions were accepted"
					);
					for (auto size :
						{std::pair{1, 1}, std::pair{7, 9}, std::pair{26, 50}, std::pair{52, 100}}) {
						const auto baseline = glyph.heights(size.first, size.second);
						check(
							baseline.size() == size_t(size.first * size.second),
							"Bad procedural output size"
						);
						check(
							std::all_of(
								baseline.begin(),
								baseline.end(),
								[](auto n) { return n >= 128 && n <= 170; }
							),
							"Invalid generated height"
						);
						check(
							glyph.heights(size.first, size.second) == baseline,
							"Cached relief changes between frames"
						);
						auto regenerated = uncached;
						regenerated.source.assign(100, 0);
						check(
							regenerated.heights(size.first, size.second) == baseline,
							"Procedural relief depends on old bitmap heights"
						);
					}
				}
			}
	}
	if (procedural) {
		menu_fallback_weight();
		struct MaskImage: vangers::text::Image {
			bool filled;
			mutable int calls = 0;
			explicit MaskImage(bool value): filled(value) {}
			vangers::text::Raster rasterize(int width, int height) const override {
				++calls;
				vangers::text::Raster r{
					width, height, std::vector<vangers::text::Pixel>(size_t(width) * height)};
				for (auto &pixel : r.pixels)
					pixel.alpha = filled ? 255 : 0;
				return r;
			}
		};
		vangers::iscreen::ReliefGlyph square;
		square.decorative = true;
		auto image = std::make_shared<MaskImage>(true);
		square.outline = image;
		const auto &raised = square.heights(32, 32);
		const auto *pixels = raised.data();
		for (int i = 0; i < 100; ++i) {
			check(&square.heights(32, 32) == &raised, "Cache hit returned a copy");
			check(square.heights(32, 32).data() == pixels, "Cache hit reallocated heights");
		}
		check(image->calls == 1, "Cache hit rerasterized the outline");
		square.heights(16, 16);
		check(
			&square.heights(32, 32) == &raised && raised.data() == pixels,
			"Another cached size invalidated a height reference"
		);
		check(image->calls == 2, "Size-specific cache missed unexpectedly");
		check(raised[16 * 32 + 16] > raised[16 * 32] + 5, "Solid glyph has no edge bevel");
		vangers::iscreen::ReliefGlyph transparent;
		transparent.outline = std::make_shared<MaskImage>(false);
		const auto empty = transparent.heights(32, 32);
		check(
			std::all_of(empty.begin(), empty.end(), [](auto n) { return n == 128; }),
			"Grain escaped the glyph contour"
		);
	}
	for (int scale : {256, 128, 0, -128, -256}) {
		scale_buf(w, h, scale, heights.data(), scaled.data());
		for (size_t i = 0; i < scaled.size(); ++i)
			check(
				scaled[i] == 128 + ((int(heights[i]) - 128) * scale >> 8),
				"Signed click depth changed"
			);
		blurred = scaled;
		smooth_buf(w, h, blurred.data(), 3);
		if (scale == 0)
			check(
				std::all_of(blurred.begin(), blurred.end(), [](auto n) { return n == 128; }),
				"Zero click scale left relief behind"
			);
		else
			check(blurred != scaled, "Click smoothing did not operate on heights");
	}
	iScreenObject object;
	object.HeightScaleDelta = -64;
	for (int i = 0; i < 8; ++i)
		object.ScaleQuant();
	check(object.curHeightScale == -256, "Click quantization cannot invert relief");
	object.ScaleQuant();
	check(object.curHeightScale == -256, "Negative scale clamp changed");
	object.HeightScaleDelta = 64;
	for (int i = 0; i < 8; ++i)
		object.ScaleQuant();
	check(object.curHeightScale == 256, "Release did not restore relief");
	if (ttf) {
		vangers::iscreen::ReliefFont face(*HFntTable[0], vangers::actint::FontFamily::Display);
		vangers::actint::TtfFont outline(vangers::actint::FontFamily::Display);
		vangers::actint::FontStyle style;
		style.cell_width = 26;
		style.cell_height = 50;
		style.spacing = style.line_spacing = 0;
		style.highlight_numbers = false;
		// U+E000 exists in the TTF but not CP866; it must not borrow '?' metrics
		// or its signed source profile. This also covers future added alphabets.
		const auto &new_glyph = face.glyph(0xe000);
		check(
			new_glyph.advance == outline.layout("\xee\x80\x80", style).width,
			"New Unicode glyph inherited legacy '?' advance"
		);
		const auto new_heights = new_glyph.heights(new_glyph.bounds.w, new_glyph.bounds.h);
		check(
			std::any_of(new_heights.begin(), new_heights.end(), [](auto n) { return n > 128; }) &&
				std::none_of(
					new_heights.begin(), new_heights.end(), [](auto n) { return n < 128; }
				),
			"New Unicode glyph inherited legacy '?' relief instead of a generic profile"
		);
		std::vector<unsigned char> menu(w * h, 128), icon(w * h, 128), bitmap(w * h, 128);
		std::string capitals = "КПHj";
		iPutStr2buf(
			5,
			5,
			1,
			w,
			h,
			reinterpret_cast<unsigned char *>(capitals.data()),
			menu.data(),
			0,
			256,
			5
		);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
				if (y < 5 || y >= 55 || x < 5)
					check(
						menu[size_t(y) * w + x] == 128,
						"Menu outline escaped its restored height cell"
					);
		// Exercise the element draw path, not just scale_buf: flattening a
		// negative scale here used to put recessed letters above the terrain.
		check(*std::max_element(menu.begin(), menu.end()) > HFONT_NULL_LEVEL, "Empty Menu");
		ivrtMap map;
		std::vector<unsigned char> terrain(h * H2_SIZE, 0);
		std::array<unsigned char *, h> rows;
		for (int y = 0; y < h; ++y)
			rows[y] = terrain.data() + y * H2_SIZE;
		map.lineT = rows.data();
		iStringElement button;
		button.init_string(capitals.c_str());
		button.font = vangers::iscreen::menu_font_index;
		button.terrainNum = 2;
		button.null_level = 150;
		const auto saved_mask = iclip_mask_y;
		iclip_mask_y = h - 1;
		ivMap = &map;
		button.redraw(5, 5, I_UNSELECT_SCALE, 0, 0);
		iclip_mask_y = saved_mask;
		ivMap = nullptr;
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x) {
				const int depth = menu[y * w + x] - HFONT_NULL_LEVEL;
				check(
					rows[y][x] == (depth ? button.null_level - depth : 0),
					"Wrong recessed Menu height"
				);
			}

		iPutStr2buf(
			5, 5, 2, w, h, reinterpret_cast<unsigned char *>(label.data()), icon.data(), 0, 256, 5
		);
		vangers::settings::settings_manager().get_mutable().video.ttf_text = false;
		iPutStr2buf(
			5, 5, 2, w, h, reinterpret_cast<unsigned char *>(label.data()), bitmap.data(), 0, 256, 5
		);
		check(icon == bitmap, "Height icon cells must remain byte-exact in TTF mode");
		vangers::settings::settings_manager().get_mutable().video.ttf_text = true;
	}
	// Replay the actual button command schedule (buttons.inc), not a new tween.
	iScrDisp = new iScreenDispatcher;
	object.curHeightScale = 256;
	object.SmoothLevel = 0;
	iScreenEvent event;
	event.cur_time = 0;
	event.time = 14;
	const auto command = [&](int type, int start, int value) {
		auto *c = new iScreenEventCommand;
		c->EvType = type;
		c->obj = &object;
		c->start_time = start;
		c->time = 7;
		c->value = value;
		event.CommSeq->connect(c);
	};
	command(EV_SCALE_OBJECT, 0, 0);
	command(EV_SMOOTH_OBJECT, 0, 4);
	command(EV_SCALE_OBJECT, 7, 256);
	command(EV_SMOOTH_OBJECT, 7, 0);
	const std::array<int, 14> depth{220, 184, 148, 112, 76, 40, 4, 40, 76, 112, 148, 184, 220, 256};
	const std::array<int, 14> smooth{1, 2, 3, 4, 4, 4, 4, 3, 2, 1, 0, 0, 0, 0};
	for (int frame = 0; frame < 14; ++frame) {
		iScrDisp->ProcessEvent(&event);
		check(
			object.curHeightScale == depth[frame],
			"Original seven-tick press/release timing changed"
		);
		check(object.SmoothLevel == smooth[frame], "Original click blur timing changed");
	}
	free_dispatcher(false);
	free_hfonts();
	iMemHeap = nullptr;
	iHeapSize = 0;
}
} // namespace

int main(int argc, char **argv) {
	try {
		if (argc == 2 && std::string(argv[1]) == "--description") {
			using namespace vangers::localization;
			iAVIElement video;
			video.change_description(description_key(DescriptionKind::Item, 1).data());
			video.init_size();
			check(
				video.description && !video.data && video.SizeX == 340 && video.SizeY == 255,
				"Description tried to open an AVI or changed the panel"
			);
			const auto first = video.description->pixels();
			// Selection updates the pending key before the shop loader runs.
			video.description_key = description_key(DescriptionKind::Item, 27).data();
			video.change_description(video.description_key);
			check(first != video.description->pixels(), "New selection retained old cached text");
			video.free();
			check(!video.description && !video.data, "Freed description retained its surface");
			video.load();
			check(video.description && !video.data, "Reopened shop lost description mode");
			iAVIElement copy;
			video.copy(&copy);
			copy.load();
			check(
				copy.description && copy.description->pixels() == video.description->pixels(),
				"Copied screen element lost its description"
			);
			video.change_description(description_key(DescriptionKind::Item, 20).data());
			check(
				std::all_of(
					video.description->pixels().begin(),
					video.description->pixels().end(),
					[](uint32_t p) { return p == 0xFF000000u; }
				),
				"Missing source invented a description"
			);
			return 0;
		}
		if ((argc == 5 || argc == 6) && std::string(argv[1]) == "--parse")
			parse(
				argv[2],
				argv[3],
				std::string(argv[4]) == "unicode",
				argc == 6,
				std::string(argv[4]) == "keyed"
			);
		else if (argc == 3 && std::string(argv[1]) == "--flow")
			flow(std::string(argv[2]) == "ttf");
		else if (argc == 3 && std::string(argv[1]) == "--relief")
			relief(std::string(argv[2]) != "bitmap", std::string(argv[2]) == "procedural");
		else if (argc == 2 && std::string(argv[1]) == "--shadow")
			shadow_damage();
		else if (argc == 2 && std::string(argv[1]) == "--input")
			input();
		else if (argc == 2 && std::string(argv[1]) == "--cadence")
			cadence();
		else if (argc == 2 && std::string(argv[1]) == "--cursor")
			with_cursor(cursor);
		else if (argc == 2 && std::string(argv[1]) == "--hover")
			with_cursor(hover);
		else if (argc == 2 && std::string(argv[1]) == "--shop-click")
			with_cursor(shop_click);
		else if (argc == 2 && std::string(argv[1]) == "--pause-drag")
			with_cursor(pause_drag);
		else if (argc == 2 && std::string(argv[1]) == "--pickup-preview")
			with_cursor(pickup_preview);
		else
			throw std::runtime_error("Unknown invocation");
		return 0;
	} catch (const std::exception &e) {
		std::cerr << e.what() << '\n';
		return 2;
	}
}
