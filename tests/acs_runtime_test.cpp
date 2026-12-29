#include "global.h"

#include "actint/aci_scr.h"
#include "actint/raster_text.h"
#include "iscreen/hfont.h"
#include "iscreen/i_chat.h"
#include "iscreen/ikeys.h"
#include "iscreen/ime.h"
#include "localization/catalog.h"
#include "render_fixture.h"
#include "saves/text.h"
#include "settings/settings.h"
#include "settings/text_encoding.h"
#include "test_check.h"
#include "text/utf8.h"
#include "xgamepad.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>

using test::check;

void acsParseScript(const char *, const char *);
int xtDispatchMessage(SDL_Event *);
void xtSysFinit();
void acsLoadFonts();
void acsFreeFonts();
void acsCompressData(char *);
void acsDecompressData(char *);
void acsPrepareSlotName(int, int);
void acsPrepareSlotNameInput(int, int);
void acsProcessKeyBuf();
void iChatKeyQuant(SDL_Event *);
extern int iChatON;
extern int iChatExit;
extern int iScreenChat;
extern int Pause;
extern XList *iChatButtons;
extern iChatHistoryScreen *iChatHistory;
extern iChatInputField *iChatInput;
void LoadingMessage(int);
extern sqFont sysfont;
void aciPutSpr32(int, int, int, int, void *, int, int);
int acsStrLen(int, unsigned char *, int);
extern HFont **acsFntTable;

namespace {
void cleanup() {
	while (acsScrD->scrList->fPtr) {
		auto *screen = static_cast<aciScreen *>(acsScrD->scrList->fPtr);
		acsScrD->scrList->RemoveElement(screen);
		delete screen;
	}
	delete acsScrD;
	acsScrD = nullptr;
}
void parse(const char *source, const char *binary, bool utf8, bool keyed = false) {
	acsParseScript(source, binary);
	acsScrD->curScr = acsScrD->GetScreen(1);
	auto *field = static_cast<aciScreenInputField *>(acsScrD->GetObject(2));
	check(
		field && std::string(field->string) == (keyed	  ? "NEW GAME"
												   : utf8 ? "Ёж 日本 😀"
														  : "Ёж"),
		"ACS source/SCB lost text"
	);
	check(
		field->MaxStrLen == 20 && (field->flags & ACS_ISCREEN_FONT),
		"ACS opcode compatibility changed"
	);
	cleanup();
}
void fonts() {
	for (int f = 0; f < 2; ++f) {
		const int w = f ? 16 : 20, h = f ? 31 : 39;
		test::write_height_font(
			"resource/actint/640x480/hfonts/font0" + std::to_string(f) + ".fnc",
			w,
			h,
			[w, h](int x, int y) {
				if (x <= 2 || x >= w - 2 || y <= 4 || y >= h - 4)
					return 0;
				return x == 3 ? 1 : 10 + x;
			}
		);
	}
}
void ime_rendering(aciScreenInputField &field) {
	XGR_Obj.set_resolution(1280, 720);
	XGR_Obj.set_is_scaled_renderer(true);
	static unsigned char blank = 0;
	XGR_MouseObj.SetCursor(1, 1, 1, &blank);
	field.font = 0;
	field.set_string("Ё_");
	field.flags |= ACS_ACTIVE_STRING;
	acsScrD->activeInput = &field;
	vangers::ime::start();
	SDL_Event event{};
	event.type = SDL_EVENT_TEXT_EDITING;
	event.edit.text = "にほん";
	event.edit.start = 1;
	event.edit.length = 2;
	acsScrD->InputQuant(&event);
	field.redraw();
	const auto &cursor = XGR_Obj.textCursor;
	// One committed cell, then three reading cells; select the last two.
	const int cell = 21, left = field.PosX + (field.SizeX - 4 * cell) / 2;
	check(
		std::string(field.string) == "Ё_" && cursor.span.x == left + cell &&
			cursor.span.w == 3 * cell && cursor.caret == cell && cursor.selection == 2 * cell,
		"ACS composition did not use the centered UTF-8 run"
	);
	auto *buffer = XGR_Obj.get_active_render_buffer();
	check(
		std::any_of(
			field.textBackground.changes.begin(),
			field.textBackground.changes.end(),
			[&](auto c) { return int(c.offset % XGR_MAXX) > left + 2 * cell && buffer[c.offset]; }
		),
		"ACS did not paint the reading"
	);
	for (int size : {1280, 960}) {
		auto *window = XGR_Obj.get_window();
		check(SDL_SetWindowSize(window, size, size), "Resize failed");
		SDL_PumpEvents();
		XGR_Obj.flip();
		SDL_Rect area{};
		const double scale = size / 1280.0;
		check(
			SDL_GetTextInputArea(window, &area, nullptr) &&
				std::abs(area.x - (160 + (left + 2 * cell) * 1.2) * scale) <= 1 &&
				std::abs(area.y - (280 + field.PosY * 1.2) * scale) <= 1 &&
				std::abs(area.h - 39 * 1.2 * scale) <= 1,
			"IME popup anchor missed inset, letterbox or resize"
		);
	}
	event.edit.text = "ひらがなのながいよみかたがはみだしてもへいき";
	event.edit.start = -1;
	acsScrD->InputQuant(&event);
	field.redraw();
	check(
		cursor.span.w > 0 && cursor.span.w <= field.SizeX && cursor.caret == cursor.span.w,
		"Overlong preedit did not scroll to the caret"
	);
	acsScrD->DoneInput();
	check(
		std::string(field.string) == "Ё" && !cursor.span.h && !vangers::ime::composing(),
		"Closing the field committed a preview or left it on screen"
	);
	XGR_Obj.set_is_scaled_renderer(false);
}

void rendering(bool ttf) {
	test::init_video();
	fonts();
	vangers::settings::settings_manager().get_mutable().video.ttf_text = ttf;
	acsLoadFonts();
	acsScrD = new aciScreenDispatcher;
	aciScreenInputField field;
	field.MaxStrLen = 20;
	field.alloc_str();
	field.set_string("Ёж");
	field.PosX = 30;
	field.PosY = 40;
	field.SizeX = 300;
	field.SizeY = 50;
	field.flags = ACS_ALIGN_CENTER | ACS_ISCREEN_FONT;
	field.Color = 48 | (1 << 8);
	field.Space = 1;
	for (int f = 0; f < 2; ++f) {
		field.font = f;
		XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 0, 0, XGR_FILLED);
		field.redraw();
		auto *buffer = XGR_Obj.get_active_render_buffer();
		if (ttf) {
			for (const auto *label : {"Свободно", "iiiiiiii", " A_Ё日😀$!"})
				check(
					acsStrLen(f, (unsigned char *)label, field.Space) ==
						8 * (acsFntTable[f]->SizeX + field.Space),
					"ACS native layout lost fixed cell pitch"
				);
			const auto capture = [&] {
				return std::vector<uint8_t>(buffer, buffer + XGR_MAXX * XGR_MAXY);
			};
			const auto pixels = capture();
			check(
				std::find(pixels.begin(), pixels.end(), 63) != pixels.end(),
				"ACS palette ramp changed"
			);

			// Centering must not follow the different space/underscore advances.
			field.flags |= ACS_ACTIVE_STRING;
			field.set_string("Ёж_");
			XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 0, 0, XGR_FILLED);
			field.redraw();
			const auto visible = capture();
			field.string[std::strlen(field.string) - 1] = ' ';
			XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 0, 0, XGR_FILLED);
			field.redraw();
			const auto hidden = capture();
			for (size_t i = 0; i < hidden.size(); ++i)
				if (hidden[i])
					check(visible[i] == hidden[i], "Cursor blink moved centered text");
			field.flags &= ~ACS_ACTIVE_STRING;

			field.set_string("\1");
			XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 0, 0, XGR_FILLED);
			field.redraw();
			const auto icon_pixels = capture();
			check(
				std::none_of(
					icon_pixels.begin(), icon_pixels.end(), [](auto p) { return p == 48; }
				),
				"ACS icon zero palette level must stay transparent"
			);
			field.set_string("日本😀");
			field.redraw();
			check(std::string(field.string) == "日本😀", "Missing glyph fallback mutated storage");
			field.set_string("Ёж");
		} else {
			const std::vector<unsigned char> actual(buffer, buffer + XGR_MAXX * XGR_MAXY);
			XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 0, 0, XGR_FILLED);
			const auto encoded = vangers::settings::utf8_to_cp866(field.string);
			int width = 0;
			for (unsigned char c : encoded) {
				const auto *g = acsFntTable[f]->data[c];
				width += g->SizeX - g->LeftOffs - g->RightOffs + field.Space;
			}
			check(
				acsStrLen(f, (unsigned char *)field.string, field.Space) == width,
				"Bitmap width changed"
			);
			int x = field.PosX + (field.SizeX - width) / 2;
			for (unsigned char c : encoded) {
				auto *g = acsFntTable[f]->data[c];
				aciPutSpr32(x - g->LeftOffs, field.PosY, g->SizeX, g->SizeY, g->HeightMap, 48, 1);
				x += g->SizeX - g->LeftOffs - g->RightOffs + field.Space;
			}
			check(
				std::equal(actual.begin(), actual.end(), buffer),
				"Bitmap redraw is not pixel-identical"
			);
		}
	}
	if (ttf) {
		ime_rendering(field);
		// A real ACS field restores only its BMO rectangle, not the whole screen.
		// Restore overhanging ink even outside the field.
		// Palette zero is transparent in ACS object restoration.
		XGR_Rectangle(0, 0, XGR_MAXX, XGR_MAXY, 7, 7, XGR_FILLED);
		field.PosX = 200;
		field.SizeX = 120;
		field.SizeY = 40;
		aciScreenResourceBMO background;
		background.flags = ACS_BUILD_RESOURCE;
		background.OffsX = field.PosX;
		background.OffsY = field.PosY;
		background.SizeX = field.SizeX;
		background.SizeY = field.SizeY;
		background.load();
		field.resPtr = &background;
		auto *buffer = XGR_Obj.get_active_render_buffer();
		for (int frame = 0; frame < 128; ++frame) {
			acsScrD->flushLine->clear();
			field.font = frame % 2;
			field.Color = (frame % 3 + 3) * 16 | (1 << 8);
			field.set_string(frame % 2 ? "ШШШШШШШШШШШШШШШШШШШ_" : "Ёж_");
			const int mode = (frame / 2) % 2 ? XGR_CLIP_ALL : XGR_CLIP_PUTSPR;
			const SDL_Rect parent{
				field.PosX + 10, field.PosY + 5, field.SizeX - 20, field.SizeY - 10};
			XGR_SetClip(parent.x, parent.y, parent.x + parent.w, parent.y + parent.h);
			XGR_SetClipMode(mode);
			field.redraw();
			check(!field.textBackground.changes.empty(), "BMO field produced no TTF text");
			check(
				XGR_Obj.ClipMode == mode && XGR_Obj.clipLeft == parent.x &&
					XGR_Obj.clipTop == parent.y && XGR_Obj.clipRight == parent.x + parent.w &&
					XGR_Obj.clipBottom == parent.y + parent.h,
				"Field changed caller's clipping state"
			);
			if (frame < 4) {
				const SDL_Rect clip =
					mode == XGR_CLIP_ALL ? parent : SDL_Rect{0, 0, XGR_MAXX, XGR_MAXY};
				bool visible = false, overhang = false;
				for (int y = 0; y < XGR_MAXY; ++y)
					for (int x = 0; x < XGR_MAXX; ++x) {
						if (buffer[size_t(y) * XGR_MAXX + x] == 7)
							continue;
						visible = true;
						overhang |= x < field.PosX || x >= (field.PosX + field.SizeX);
						check(
							x >= clip.x && y >= clip.y && x < (clip.x + clip.w) &&
								y < (clip.y + clip.h),
							"TTF text escaped the parent clip"
						);
					}
				check(visible, "Parent clip removed all text");
				if (frame == 1)
					check(overhang, "Field rectangle clipped overhanging letters");
			}
			field.set_string("");
			field.redraw();
			check(
				std::all_of(buffer, buffer + XGR_MAXX * XGR_MAXY, [](uint8_t p) { return p == 7; }),
				"BMO restore retained stale ink outside field"
			);
		}
		field.set_string("Ёж");
		field.redraw();
		// A sprite written after this field must survive its next refresh.
		check(!field.textBackground.changes.empty(), "Missing ACS field ink");
		const auto index = field.textBackground.changes.front().offset;
		buffer[index] = 0;
		field.resPtr = nullptr;
		field.set_string("");
		field.redraw();
		check(!buffer[index], "Field erased newer foreground art");
		background.free();
	}
	delete acsScrD;
	acsScrD = nullptr;
	acsFreeFonts();
	XGR_Finit();
	SDL_Quit();
}
void save_format() {
	const std::string name = "Ёж日本😀", description = "Место日, 1:00:00";
	const auto &n = name;
	const auto &d = description;
	const std::string payload(90000, 'G');
	char filename[] = "save-cycle.dat";
	XStream file(filename, XS_OUT);
	file < vangers::saves::text_header(n, d);
	file.write(n.data(), n.size());
	file.write(d.data(), d.size());
	file.write(payload.data(), payload.size());
	file.close();
	for (int cycle = 0; cycle < 2; ++cycle) {
		acsCompressData(filename);
		auto text = vangers::saves::read_text(filename);
		check(
			text && text->name == name && text->description == description,
			"Production compression lost Unicode"
		);
		acsDecompressData(filename);
		text = vangers::saves::read_text(filename);
		check(text && text->name == name, "Production decompression lost Unicode");
		file.open(filename, XS_IN);
		int header;
		file > header;
		// Compression flag changes must preserve the encoding flag and payload offsets.
		file.seek(4 + (header & 255) + ((header >> 16) & 255), XS_BEG);
		std::string restored(payload.size(), '\0');
		file.read(restored.data(), restored.size());
		file.close();
		check(restored == payload, "Legacy gameplay payload changed");
	}
}
void loading(bool ttf) {
	test::init_video();
	vangers::localization::request_locale("ja");
	vangers::settings::settings_manager().get_mutable().video.ttf_text = ttf;
	// The startup screen precedes the actint font loaders.
	std::array<unsigned char, 16> cell{};
	cell.fill(255);
	std::array<void *, 256> glyphs;
	glyphs.fill(cell.data());
	sysfont = {256, 0, 255, 8, 16, glyphs.data()};
	LoadingMessage(1);
	auto *buffer = XGR_Obj.get_active_render_buffer();
	if (ttf) {
		const auto capture = [&] {
			return std::vector<uint8_t>(buffer, buffer + XGR_MAXX * XGR_MAXY);
		};
		const auto pixels = capture();
		const auto same_message = [&](const auto &other) {
			return std::equal(
				pixels.end() - 18 * XGR_MAXX, pixels.end(), other.end() - 18 * XGR_MAXX
			);
		};
		LoadingMessage(0);
		check(same_message(capture()), "Repeated loading draws accumulated coverage");
		XGR_Fill(0);
		check(
			std::none_of(buffer, buffer + XGR_MAXX * XGR_MAXY, [](auto p) { return p; }),
			"Loading text survived a screen clear"
		);
		const char *label = vangers::localization::text("service.loading");
		aOutSystemTextUtf8(8, XGR_MAXY - 20, sysfont, label, 255);
		check(same_message(capture()), "Loading message did not use the original UTF-8");
		XGR_Fill(0);
		const auto lost = vangers::settings::cp866_to_utf8(vangers::settings::utf8_to_cp866(label));
		aOutSystemTextUtf8(8, XGR_MAXY - 20, sysfont, lost.c_str(), 255);
		check(!same_message(capture()), "Japanese loading rendered as question marks");
	} else {
		check(buffer[(XGR_MAXY - 20) * XGR_MAXX + 9] == 255, "Lost bitmap loading line");
	}
	sysfont = {};
	XGR_Finit();
	SDL_Quit();
}

void ime_events(aciScreenInputField *field) {
	// Feed both real queues, including Return and the commit in a single pump.
	XMsgBuf = new XMessageBuffer;
	KBD_init();
	field->MaxStrLen = 2;
	acsScrD->PrepareInput(field->ID);
	SDL_Event edit{};
	edit.type = SDL_EVENT_TEXT_EDITING;
	char reading[] = "にほん";
	edit.edit.text = reading;
	edit.edit.start = 3;
	SDL_Event enter{};
	enter.type = SDL_EVENT_KEY_DOWN;
	enter.key.key = SDLK_RETURN;
	enter.key.scancode = SDL_SCANCODE_RETURN;
	SDL_Event commit{};
	commit.type = SDL_EVENT_TEXT_INPUT;
	commit.text.text = "日本語";
	check(
		SDL_PushEvent(&edit) && SDL_PushEvent(&enter) && SDL_PushEvent(&commit), "SDL push failed"
	);
	xtClearMessageQueue();
	reading[0] = 0;
	SDL_Event event;
	while (XMsgBuf->get(&event))
		xtDispatchMessage(&event);
	check(KeyBuf->size == 3, "Missing text/key events");
	// Reuse the first platform slot before the game consumes its own copy.
	XMsgBuf->clear();
	edit.edit.text = "や";
	XMsgBuf->put(&edit);
	auto *stored = KeyBuf->get();
	check(
		stored->type == SDL_EVENT_TEXT_EDITING && std::string(stored->edit.text) == "にほん",
		"Deferred composition was reordered or lost its storage"
	);
	acsScrD->KeyTrap(0, stored);
	acsScrD->KeyTrap(0, KeyBuf->get());
	check(
		acsScrD->activeInput == field && std::string(field->string) == "_",
		"Conversion Return finished a save or changed the name"
	);
	acsScrD->KeyTrap(0, KeyBuf->get());
	check(
		std::string(field->string) == "日本_" && !vangers::ime::composing(),
		"Committed kanji did not use the normal save limit"
	);
	acsScrD->InputQuant(&enter);
	check(!acsScrD->activeInput && std::string(field->string) == "日本", "Save did not finish");

	acsScrD->PrepareInput(field->ID);
	SDL_Event lost{};
	lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
	lost.window.windowID = SDL_GetWindowID(XGR_Obj.get_window());
	check(SDL_PushEvent(&lost), "Could not enqueue focus loss");
	xtClearMessageQueue();
	while (XMsgBuf->get(&event))
		xtDispatchMessage(&event);
	while (KeyBuf->size)
		acsScrD->KeyTrap(0, KeyBuf->get());
	check(
		acsScrD->activeInput == field && !vangers::ime::composing() &&
			std::string(field->string) == "日本_",
		"Losing focus left a stale reading or changed the saved name"
	);
	acsScrD->CancelInput();
	set_key_handlers(nullptr, nullptr);
	delete KeyBuf;
	KeyBuf = nullptr;
	delete XMsgBuf;
	XMsgBuf = nullptr;
}

void runtime() {
	test::init_video();
	acsScrD = new aciScreenDispatcher;
	auto *screen = new aciScreen;
	screen->ID = 1;
	acsScrD->AddScreen(screen);
	acsScrD->curScr = screen;
	auto *field = new aciScreenInputField;
	field->ID = 2;
	field->MaxStrLen = 20;
	field->alloc_str();
	screen->AddObject(field);
	ime_events(field);
	const auto text = [&](const char *value) {
		SDL_Event e{};
		e.type = SDL_EVENT_TEXT_INPUT;
		e.text.text = value;
		acsScrD->InputQuant(&e);
	};
	const auto key = [&](SDL_Keycode value) {
		SDL_Event e{};
		e.type = SDL_EVENT_KEY_DOWN;
		e.key.key = value;
		acsScrD->InputQuant(&e);
	};
	for (int maximum : {0, 1, 20, 511}) {
		field->MaxStrLen = maximum;
		field->alloc_str();
		std::string full;
		for (int n = 0; n < maximum; ++n)
			full += "😀";
		field->set_string(full.c_str());
		acsScrD->PrepareInput(2);
		text("Ё日😀");
		check(std::string(field->string) == full + "_", "Input overflow/cursor corruption");
		key(SDLK_BACKSPACE);
		std::string less = full;
		vangers::text::pop_back(less);
		check(std::string(field->string) == less + "_", "Backspace split a scalar");
		key(SDLK_ESCAPE);
		check(std::string(field->string) == full && !acsScrD->activeInput, "Cancel lost backup");
		acsScrD->PrepareInput(2);
		field->string[std::strlen(field->string) - 1] = ' ';
		key(SDLK_RETURN);
		check(
			std::string(field->string) == full && !acsScrD->activeInput,
			"Blink/commit changed input"
		);
	}
	field->MaxStrLen = 20;
	field->alloc_str();
	acsScrD->PrepareInput(2);
	text("Ёж 日本 😀");
	text("\xff");
	text("\n\t");
	key(SDLK_RETURN);
	check(std::string(field->string) == "Ёж 日本 😀", "Complete SDL event/validation failed");
	field->set_string(field->string + 2);
	check(std::string(field->string) == "ж 日本 😀", "Aliased set_string failed");
	vangers::localization::request_locale("ru");
	field->set_state(1);
	check(field->get_state() == 1 && std::string(field->string) == "Вкл.", "Toggle is not UTF-8");
	field->change_state();
	check(field->get_state() == 0 && std::string(field->string) == "Выкл.", "Toggle failed");
	vangers::localization::request_locale("collision");
	field->set_state(1);
	check(
		field->get_state() && std::string(field->string) == "同じ",
		"A translation collision disabled the switch"
	);
	field->change_state();
	check(!field->get_state(), "A translation collision prevented toggling");
	field->MaxStrLen = 1;
	field->set_state(0);
	check(!field->get_state() && std::string(field->string) == "同", "Truncated OFF changed state");
	field->MaxStrLen = 20;

	constexpr auto empty = "空き枠";
	constexpr auto unnamed = "無題";
	std::filesystem::create_directories("savegame");
	const auto edit = [&](int slot) {
		acsPrepareSlotName(2, slot);
		acsPrepareSlotNameInput(2, slot);
		acsScrD->PrepareInput(2);
	};
	acsPrepareSlotName(2, 9000);
	acsPrepareSlotNameInput(2, 9000);
	check(
		std::string(field->string) == empty, "Selecting a slot cleared it before the input event"
	);
	// Selection and ACS_INPUT_STRING are separate events. Another slot may win the race.
	auto *other = new aciScreenInputField;
	other->ID = 3;
	other->MaxStrLen = 20;
	other->alloc_str();
	other->set_string("二");
	screen->AddObject(other);
	acsPrepareSlotNameInput(3, 9002);
	acsScrD->PrepareInput(3);
	key(SDLK_ESCAPE);
	check(std::string(other->string) == "二", "Cancel used the previous slot's backup");
	acsPrepareSlotNameInput(2, 9000);
	acsScrD->PrepareInput(2);
	check(std::string(field->string) == "_", "Empty slot label became user input");
	text("編集");
	key(SDLK_ESCAPE);
	check(std::string(field->string) == empty, "Cancel lost empty slot label");
	for (const char *blank : {"", "   "}) {
		acsScrD->PrepareInput(2);
		text(blank);
		key(SDLK_RETURN);
		check(std::string(field->string) == empty, "Blank edit lost slot label");
	}
	acsScrD->PrepareInput(2);
	text("編集");
	key(SDLK_RETURN);
	acsScrD->PrepareInput(2);
	check(std::string(field->string) == "編集_", "Reopening cleared an edited slot");
	key(SDLK_ESCAPE);
	for (const std::string name : {empty, unnamed, ""}) {
		XStream file("savegame/save9001.dat", XS_OUT);
		file < vangers::saves::text_header(name, "");
		file.write(name.data(), name.size());
		file.close();
		edit(9001);
		check(std::string(field->string) == name + "_", "Save title mistaken for a placeholder");
		key(SDLK_ESCAPE);
		check(
			std::string(field->string) == (name.empty() ? unnamed : name),
			"Cancel restored the wrong save title"
		);
	}
	{
		// Verify gamepad-only exit/confirm with active IME in ACS save editor and chat.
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

		KeyBuffer *prev_keybuf = KeyBuf;
		KeyBuf = new KeyBuffer;
		struct KeyBufGuard {
			KeyBuffer *prev;
			~KeyBufGuard() {
				delete KeyBuf;
				KeyBuf = prev;
			}
		} keybuf_guard{prev_keybuf};

		const auto push_pad = [&](SDL_GamepadButton button, SDL_JoystickID which) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
			ev.gbutton.which = which;
			ev.gbutton.button = static_cast<Uint8>(button);
			ev.gbutton.down = true;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			acsProcessKeyBuf();
		};
		const auto push_edit = [&](const char *preedit) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_TEXT_EDITING;
			ev.edit.text = preedit;
			KeyBuf->put(&ev, CUR_KEY_PRESSED);
			acsProcessKeyBuf();
		};

		field->placeholder = false;
		field->set_string("Saved");
		acsScrD->QuantCode = 0;
		acsScrD->PrepareInput(2);
		text("Edit");
		push_edit("にほん");
		check(vangers::ime::composing(), "ACS IME composition did not start");

		// Events from an inactive controller must be ignored.
		const SDL_JoystickID inactive_id = gamepad_id + 1;
		push_pad(SDL_GAMEPAD_BUTTON_EAST, inactive_id);
		check(
			acsScrD->activeInput == field && vangers::ime::composing() && !acsScrD->QuantCode,
			"Inactive controller cancelled ACS input"
		);

		// Virtual stick button must be ignored during active input.
		push_pad(SDL_GAMEPAD_BUTTON_EAST, synthetic_id);
		check(
			acsScrD->activeInput == field && vangers::ime::composing() && !acsScrD->QuantCode,
			"Synthetic gamepad button cancelled ACS input"
		);

		// Confirm must not commit half-composed IME text.
		push_pad(SDL_GAMEPAD_BUTTON_SOUTH, gamepad_id);
		check(
			acsScrD->activeInput == field && vangers::ime::composing() && !acsScrD->QuantCode,
			"Gamepad confirm committed active IME preedit in ACS"
		);

		// Cancel (menu_cancel) exits active input even during IME preedit, keeping screen open.
		push_pad(SDL_GAMEPAD_BUTTON_EAST, gamepad_id);
		check(
			!acsScrD->activeInput && !vangers::ime::composing() &&
				std::string(field->string) == "Saved" && !acsScrD->QuantCode,
			"First gamepad cancel did not cancel ACS input cleanly"
		);

		// Inactive controller must not close pause/save screen either.
		push_pad(SDL_GAMEPAD_BUTTON_EAST, inactive_id);
		check(!acsScrD->QuantCode, "Inactive controller closed ACS screen");

		// Second cancel (now with no active input) closes pause/save screen.
		push_pad(SDL_GAMEPAD_BUTTON_EAST, gamepad_id);
		check(acsScrD->QuantCode == 1, "Second gamepad cancel did not close ACS screen");

		// Rollover check with real SDL virtual button state + xtSysQuant:
		// holding South across DoneInput must not emit a phantom LMB press on the next frame,
		// and holding Start across CancelInput must not push a phantom Escape on the next frame.
		SDL_Joystick *virtual_joy = SDL_GetGamepadJoystick(XGamepadHandle());
		check(virtual_joy != nullptr, "Failed to get virtual joystick handle");
		const int prev_pause = Pause;
		Pause = 1;
		XGR_MouseShow();
		xtSysQuant(); // prime ownership idle state
		static int left_press_count = 0;
		left_press_count = 0;
		const auto prev_press_handler = XGR_MouseObj.lBt.Press;
		XGR_MouseObj.SetPressHandler(XGM_LEFT_BUTTON, [](int, int, int) { ++left_press_count; });
		struct RolloverGuard {
			int prev_pause_val;
			void (*prev_handler)(int, int, int);
			~RolloverGuard() {
				XGR_MouseObj.SetPressHandler(XGM_LEFT_BUTTON, prev_handler);
				Pause = prev_pause_val;
			}
		} rollover_guard{prev_pause, prev_press_handler};

		acsScrD->QuantCode = 0;
		acsScrD->PrepareInput(2);
		text("Temp");
		SDL_Event drained{};
		while (SDL_PollEvent(&drained)) {
		}
		// Between-quant Start cancel: button arrives via SDL_PollEvent -> xtDispatchMessage
		// WITHOUT running xtSysQuant() before CancelInput() stops SDL text input.
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_START, true);
		SDL_UpdateGamepads();
		while (SDL_PollEvent(&drained)) {
			xtDispatchMessage(&drained);
		}
		push_pad(SDL_GAMEPAD_BUTTON_START, gamepad_id);
		check(
			!acsScrD->activeInput && std::string(field->string) == "Saved" && !acsScrD->QuantCode,
			"Gamepad pause did not cancel ACS input cleanly"
		);
		while (SDL_PollEvent(&drained)) {
		}
		xtSysQuant();
		bool phantom_escape = false;
		while (SDL_PollEvent(&drained)) {
			if (drained.type == SDL_EVENT_KEY_DOWN && drained.key.scancode == SDL_SCANCODE_ESCAPE &&
				XGamepadGeneratedKeyEvent(drained)) {
				phantom_escape = true;
			}
		}
		check(!phantom_escape, "Holding Start across CancelInput emitted a phantom Escape");
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_START, false);
		xtSysQuant();

		// Between-quant South confirm: button arrives via SDL_PollEvent -> xtDispatchMessage
		// WITHOUT running xtSysQuant() before DoneInput() stops SDL text input.
		acsScrD->PrepareInput(2);
		text("New");
		while (SDL_PollEvent(&drained)) {
		}
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_SOUTH, true);
		SDL_UpdateGamepads();
		while (SDL_PollEvent(&drained)) {
			xtDispatchMessage(&drained);
		}
		push_pad(SDL_GAMEPAD_BUTTON_SOUTH, gamepad_id);
		check(
			!acsScrD->activeInput && std::string(field->string) == "SavedNew" &&
				!acsScrD->QuantCode,
			"Gamepad confirm did not commit ACS input"
		);
		xtSysQuant(); // still holding South after DoneInput stopped text input
		check(left_press_count == 0, "Holding South across DoneInput emitted a phantom LMB press");
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_SOUTH, false);
		xtSysQuant();

		// In-game chat: gamepad cancel, pause, and chat button must exit even with active IME.
		XList chat_buttons;
		iChatHistoryScreen chat_history;
		iChatInputField chat_input;
		struct ChatGuard {
			int prev_on = iChatON;
			int prev_exit = iChatExit;
			int prev_screen_chat = iScreenChat;
			XList *prev_buttons = iChatButtons;
			iChatHistoryScreen *prev_history = iChatHistory;
			iChatInputField *prev_input = iChatInput;
			~ChatGuard() {
				vangers::ime::stop();
				iChatON = prev_on;
				iChatExit = prev_exit;
				iScreenChat = prev_screen_chat;
				iChatButtons = prev_buttons;
				iChatHistory = prev_history;
				iChatInput = prev_input;
			}
		} chat_guard;
		iChatButtons = &chat_buttons;
		iChatHistory = &chat_history;
		iChatInput = &chat_input;
		iScreenChat = 0;
		iChatON = 1;
		iChatExit = 0;
		vangers::ime::start();
		SDL_Event ime_ev{};
		ime_ev.type = SDL_EVENT_TEXT_EDITING;
		ime_ev.edit.text = "にほん";
		iChatKeyQuant(&ime_ev);
		check(vangers::ime::composing(), "Chat IME composition did not start");

		const auto send_chat_pad = [&](SDL_GamepadButton button, SDL_JoystickID which) {
			SDL_Event ev{};
			ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
			ev.gbutton.which = which;
			ev.gbutton.button = static_cast<Uint8>(button);
			ev.gbutton.down = true;
			iChatKeyQuant(&ev);
		};
		send_chat_pad(SDL_GAMEPAD_BUTTON_NORTH, gamepad_id);
		check(!iChatExit, "Unrelated gamepad button closed chat");
		send_chat_pad(SDL_GAMEPAD_BUTTON_EAST, inactive_id);
		check(!iChatExit, "Inactive controller closed chat");
		send_chat_pad(SDL_GAMEPAD_BUTTON_EAST, synthetic_id);
		check(!iChatExit, "Synthetic gamepad button closed chat");
		send_chat_pad(SDL_GAMEPAD_BUTTON_EAST, gamepad_id);
		check(iChatExit == 1, "Gamepad menu_cancel did not exit chat during IME");

		iChatExit = 0;
		send_chat_pad(SDL_GAMEPAD_BUTTON_START, gamepad_id);
		check(iChatExit == 1, "Gamepad pause did not exit chat");

		iChatExit = 0;
		send_chat_pad(SDL_GAMEPAD_BUTTON_TOUCHPAD, gamepad_id);
		check(iChatExit == 1, "Gamepad chat button did not exit chat");

		// Exiting in-game chat while holding East (menu_cancel / handbrake), Start (pause), or
		// partially pulling a trigger must keep those inputs UI-owned and suppressed until
		// physically released — even if the events arrive between xtSysQuant() calls.
		// Note: SDL3 virtual joystick axes map [-32768, 32767] onto gamepad triggers [0, 32767].
		Pause = 0;
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
		xtSysQuant();
		while (SDL_PollEvent(&drained)) {
		}

		iChatExit = 0;
		iChatON = 1;
		iScreenChat = 0;
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_EAST, true);
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_START, true);
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -10000);
		SDL_UpdateGamepads();
		// Dispatch SDL gamepad events to XGamepad's message handler WITHOUT running xtSysQuant()
		// before closing chat.
		while (SDL_PollEvent(&drained)) {
			xtDispatchMessage(&drained);
		}
		send_chat_pad(SDL_GAMEPAD_BUTTON_START, gamepad_id);
		check(iChatExit == 1, "Start did not close in-game chat");
		iChatON = 0;
		vangers::ime::stop();
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
		xtSysQuant(); // still holding East/Start and pushing trigger past threshold after exit
		phantom_escape = false;
		while (SDL_PollEvent(&drained)) {
			if (drained.type == SDL_EVENT_KEY_DOWN && drained.key.scancode == SDL_SCANCODE_ESCAPE &&
				XGamepadGeneratedKeyEvent(drained)) {
				phantom_escape = true;
			}
		}
		check(
			!phantom_escape,
			"Holding Start across between-quant in-game chat exit emitted a phantom Escape"
		);
		check(
			!XGamepadActionPressed("handbrake") && !XGamepadButtonPressed(SDL_GAMEPAD_BUTTON_EAST),
			"Held East leaked into gameplay handbrake after exiting in-game chat"
		);
		check(
			XGamepadAxisValue("throttle_forward") == 0.0f,
			"Trigger partially pulled during in-game chat leaked into gameplay throttle after exit"
		);
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_EAST, false);
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_START, false);
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
		xtSysQuant();
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_EAST, true);
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
		xtSysQuant();
		check(
			XGamepadActionPressed("handbrake") && XGamepadButtonPressed(SDL_GAMEPAD_BUTTON_EAST) &&
				XGamepadAxisValue("throttle_forward") > 0.9f,
			"Releasing and re-pressing inputs after chat exit did not restore gameplay control"
		);
		SDL_SetJoystickVirtualButton(virtual_joy, SDL_GAMEPAD_BUTTON_EAST, false);
		SDL_SetJoystickVirtualAxis(virtual_joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
		xtSysQuant();
	}
	cleanup();
	XGR_Finit();
	xtSysFinit();
	SDL_Quit();
}
} // namespace
int main(int argc, char **argv) {
	try {
		if (argc == 5 && std::string(argv[1]) == "--parse")
			parse(
				argv[2], argv[3], std::string(argv[4]) == "unicode", std::string(argv[4]) == "keyed"
			);
		else if (argc == 3 && std::string(argv[1]) == "--render")
			rendering(std::string(argv[2]) == "ttf");
		else if (argc == 3 && std::string(argv[1]) == "--loading")
			loading(std::string(argv[2]) == "ttf");
		else if (argc == 2 && std::string(argv[1]) == "--save")
			save_format();
		else if (argc == 2 && std::string(argv[1]) == "--runtime")
			runtime();
		else
			throw std::runtime_error("Unknown invocation");
		return 0;
	} catch (const std::exception &e) {
		std::cerr << e.what() << '\n';
		return 2;
	}
}
