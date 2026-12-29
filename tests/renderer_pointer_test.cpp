#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "render_fixture.h"
#include "settings/settings.h"
#include "xgamepad.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <string>

using test::check;

int xtDispatchMessage(SDL_Event *);
void xtSysFinit();
void set_mouse();
void aMS_init();
extern actIntDispatcher *aScrDisp;
extern int iMouseX, iMouseY, iScreenActive;

namespace {
void check_layout(int w, int h, float inset, float rendered_width) {
	const XGR_RenderLayout menu{w, h, true};
	check(
		menu.src.x == 0 && menu.src.y == 0 && menu.src.w == 800 && menu.src.h == 600 &&
			menu.dst.x == inset && menu.dst.y == 0 && menu.dst.w == rendered_width &&
			menu.dst.h == h,
		"Wrong menu source, inset or destination size"
	);
	const auto center = menu.to_render(400, 300);
	check(
		std::abs(center.x - w / 2.f) < 0.001f && std::abs(center.y - h / 2.f) < 0.001f,
		"Menu center missed scene center"
	);
	for (int y = 0; y < 600; ++y) {
		for (int x = 0; x < 800; ++x) {
			const auto p = menu.to_render(x, y);
			const auto q = menu.to_buffer(p.x, p.y);
			check(q.x == x && q.y == y, "Scaled pointer failed to round-trip");
		}
	}
	const auto left = menu.to_buffer(0, h / 2.f);
	const auto right = menu.to_buffer(w - 1, h / 2.f);
	check(
		left.x == 0 && right.x == 799 && left.y == 300 && right.y == 300,
		"Sidebars did not clamp to the menu edges"
	);
	const auto outside = menu.to_buffer(inset - 1, h + 10);
	check(outside.x == 0 && outside.y == 599, "Letterbox input escaped the menu");

	const XGR_RenderLayout world{w, h, false};
	const auto edge = world.to_buffer(w - 1, h - 1);
	check(
		world.src.w == w && world.src.h == h && world.dst.x == 0 && world.dst.y == 0 &&
			world.dst.w == w && world.dst.h == h && edge.x == w - 1 && edge.y == h - 1,
		"Unscaled gameplay lost part of its logical canvas"
	);
}

SDL_Point hotspot() {
	return {XGR_MouseObj.PosX + XGR_MouseObj.SpotX, XGR_MouseObj.PosY + XGR_MouseObj.SpotY};
}

bool at(int x, int y) {
	const auto p = hotspot();
	return p.x == x && p.y == y;
}

std::string calls;
SDL_Point target;

void record(char action, int x, int y) {
	check(at(x, y) && x == target.x && y == target.y, "Callback received a stale hotspot");
	calls += action;
}

// A 1280 x 800 scene letterboxed in a 960 x 960 window, with the menu
// inset a further 107 scene pixels. Feed window coordinates to real handlers.
void send(
	SDL_EventType type,
	SDL_MouseID which,
	float x,
	float y,
	SDL_Point expected,
	const char *order,
	Uint8 button = SDL_BUTTON_LEFT
) {
	SDL_Event event{};
	event.type = type;
	const auto id = SDL_GetWindowID(XGR_Obj.get_window());
	if (type == SDL_EVENT_MOUSE_MOTION) {
		event.motion.windowID = id;
		event.motion.which = which;
		event.motion.x = x;
		event.motion.y = y;
	} else {
		event.button.windowID = id;
		event.button.which = which;
		event.button.button = button;
		event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
		event.button.x = x;
		event.button.y = y;
	}
	target = expected;
	calls.clear();
	xtDispatchMessage(&event);
	check(calls == order && at(expected.x, expected.y), "Wrong callback order or final position");
}

void check_events() {
	XGR_Obj.set_resolution(1280, 800);
	set_mouse();
	check(at(640, 400) && iMouseX == 640 && iMouseY == 400, "Wrong initial world cursor");
	XGR_Obj.set_is_scaled_renderer(true);
	set_mouse();
	check(at(400, 300) && iMouseX == 400 && iMouseY == 300, "Wrong initial menu cursor");
	XGR_MouseSetSpot(4, 3);
	check(SDL_SetWindowSize(XGR_Obj.get_window(), 960, 960), "Resize failed");
	SDL_PumpEvents();
	XGR_Flip();

	XGR_MouseSetMoveHandler([](int, int x, int y) { record('M', x, y); });
	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, [](int, int x, int y) { record('D', x, y); });
	XGR_MouseSetUnPressHandler(XGM_LEFT_BUTTON, [](int, int x, int y) { record('U', x, y); });

	send(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_TOUCH_MOUSEID, 679.875f, 630, {600, 450}, "MD");
	check(
		XGR_MouseObj.lBt.Pressed && XGR_MouseObj.MovementX == 200 && XGR_MouseObj.MovementY == 150,
		"Tap did not move relative to the previous hotspot"
	);
	send(SDL_EVENT_MOUSE_BUTTON_UP, SDL_TOUCH_MOUSEID, 280.125f, 330, {200, 150}, "MU");
	check(!XGR_MouseObj.lBt.Pressed, "Touch release left the button down");
	send(SDL_EVENT_MOUSE_MOTION, SDL_TOUCH_MOUSEID, 480, 480, {400, 300}, "M");
	send(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_TOUCH_MOUSEID, 480, 480, {400, 300}, "D");
	send(SDL_EVENT_MOUSE_BUTTON_UP, SDL_TOUCH_MOUSEID, 480, 480, {400, 300}, "U");
	// Scene x=107.625 must not be rounded before undoing the inset and scale.
	send(SDL_EVENT_MOUSE_MOTION, 1, 80.71875f, 180.46875f, {0, 0}, "M");
	// Scene x=1171.5 hits the last column using 1066/800, but not 800/600.
	send(SDL_EVENT_MOUSE_MOTION, 1, 878.625f, 778.875f, {799, 599}, "M");
	send(SDL_EVENT_MOUSE_MOTION, 1, 0, 480, {0, 300}, "M");
	send(SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 959, 900, {799, 599}, "MD");
	send(SDL_EVENT_MOUSE_BUTTON_UP, 1, 0, 50, {0, 0}, "MU");

	XGR_Obj.set_is_scaled_renderer(false);
	XGR_Flip();
	send(SDL_EVENT_MOUSE_MOTION, 1, 900, 750, {1200, 760}, "M");
	XGR_MouseSetMoveHandler(nullptr);
	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, nullptr);
	XGR_MouseSetUnPressHandler(XGM_LEFT_BUTTON, nullptr);
	XGR_Obj.set_is_scaled_renderer(true);
	check(at(799, 599), "Stationary cursor escaped the menu after switching modes");
}

void check_inventory() {
	XGR_Obj.set_is_scaled_renderer(true);
	XGR_Flip();
	actIntDispatcher dispatcher;
	aScrDisp = &dispatcher;
	aMS_init();
	dispatcher.flags = AS_ISCREEN | AS_ISCREEN_INV_MODE;
	dispatcher.secondMatrix = nullptr;
	auto *prompt = new XGR_MousePromptData;
	prompt->ID = ACI_NO_CASH_PROMPT2;
	dispatcher.invPrompt->AddElement(prompt);
	XGR_MouseSetPromptData(dispatcher.invPrompt);

	// Two 20-pixel cells at menu x=600 and x=620, with the escave scrolled.
	iScreenOffs = 820;
	invMatrix matrix(2, 1);
	dispatcher.curMatrix = &matrix;
	matrix.ScreenX = 610;
	matrix.ScreenY = 440;
	matrix.ScreenSizeX = 40;
	matrix.ScreenSizeY = 15;
	matrix.matrix[0]->type = matrix.matrix[1]->type = AS_ITEM_CELL;
	auto *item = new invItem;
	item->ShapeLen = 1;
	item->ShapeX = new int[1]{};
	item->ShapeY = new int[1]{};
	item->ScreenSizeX = item->ScreenSizeY = 1;
	char sprite = 1;
	item->frame = &sprite;
	check(matrix.put_item(0, 0, item), "Could not populate inventory");

	// A pickup, held motion and release all reach the inventory in one UI tick.
	send(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_TOUCH_MOUSEID, 679.875f, 630, {600, 450}, "");
	send(SDL_EVENT_MOUSE_MOTION, SDL_TOUCH_MOUSEID, 700, 630, {620, 450}, "");
	send(SDL_EVENT_MOUSE_BUTTON_UP, SDL_TOUCH_MOUSEID, 700, 630, {620, 450}, "");
	dispatcher.iKeyQuant();
	check(
		dispatcher.curItem == item && !(matrix.matrix[0]->flags & AS_IN_SHADOW) &&
			(matrix.matrix[1]->flags & AS_IN_SHADOW),
		"Placement preview did not follow the live cursor after pickup"
	);
	send(SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 679.875f, 630, {600, 450}, "", SDL_BUTTON_RIGHT);
	send(SDL_EVENT_MOUSE_BUTTON_UP, 1, 679.875f, 630, {600, 450}, "", SDL_BUTTON_RIGHT);
	dispatcher.iKeyQuant();
	check(matrix.get_item(0, 0) == item, "Could not return item to the first cell");

	// Button coordinates alone can also move the cursor outside the matrix.
	send(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_TOUCH_MOUSEID, 679.875f, 630, {600, 450}, "");
	send(SDL_EVENT_MOUSE_BUTTON_UP, SDL_TOUCH_MOUSEID, 280.125f, 330, {200, 150}, "");
	dispatcher.iKeyQuant();
	check(
		(dispatcher.flags & AS_INV_MOVE_ITEM) && dispatcher.curItem == item,
		"Inventory picked at the release instead of the press"
	);
	check(at(200, 150) && iMouseX == 200 && iMouseY == 150, "Press displaced the live cursor");
	check(
		!(matrix.matrix[0]->flags & AS_IN_SHADOW), "Placement preview remained outside inventory"
	);

	send(SDL_EVENT_MOUSE_BUTTON_DOWN, 1, 700, 630, {620, 450}, "", SDL_BUTTON_RIGHT);
	send(SDL_EVENT_MOUSE_BUTTON_UP, 1, 280.125f, 330, {200, 150}, "", SDL_BUTTON_RIGHT);
	dispatcher.iKeyQuant();
	check(
		!(dispatcher.flags & AS_INV_MOVE_ITEM) && matrix.get_item(1, 0) == item,
		"Inventory placed at the release instead of the right press"
	);
	iScreenOffs = 0;
	aScrDisp = nullptr;
	set_mouse();
}

void check_cursor_edges() {
	XGR_Obj.set_is_scaled_renderer(false);
	XGR_MouseSetPos(XGR_MAXX - 1, XGR_MAXY - 1);
	XGR_MouseSetSpot(0, 0);
	static std::array<unsigned char, 8 * 6> sprite;
	sprite.fill(1);
	sprite[3 * 8 + 4] = 2;
	XGR_MouseSetCursor(8, 6, 1, sprite.data());
	check(at(XGR_MAXX - 1, XGR_MAXY - 1), "Changing the sprite moved the hotspot offscreen");
	XGR_Obj.set_2d_render_buffer();
	auto *pixels = XGR_Obj.get_2d_render_buffer();
	std::fill_n(pixels, XGR_MAXX * XGR_MAXY, 7);
	for (int x : {0, XGR_MAXX - 1}) {
		for (int y : {0, XGR_MAXY - 1}) {
			XGR_MouseSetPos(x, y);
			XGR_MouseGetFon();
			XGR_MousePutFrame();
			check(pixels[y * XGR_MAXX + x] == 2, "Clipping shifted the cursor hotspot");
			XGR_MousePutFon();
			check(
				std::all_of(pixels, pixels + XGR_MAXX * XGR_MAXY, [](auto p) { return p == 7; }),
				"Clipped cursor left pixels behind"
			);
		}
	}
	XGR_Obj.set_default_render_buffer();
}

void check_gamepad() {
	// Only the virtual gamepad should be eligible if a physical pad is attached.
	SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1234/0x5678");
	SDL_VirtualJoystickDesc desc{};
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.vendor_id = 0x1234;
	desc.product_id = 0x5678;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	desc.name = "Vangers pointer test";
	const auto id = SDL_AttachVirtualJoystick(&desc);
	check(
		id && XGamepadInit() && SDL_GetGamepadID(XGamepadHandle()) == id,
		"Cannot open virtual gamepad"
	);
	auto &settings = vangers::settings::settings_manager();
	settings.load();
	settings.get_mutable() = vangers::settings::default_settings();
	settings.get_mutable().input.controller.enabled = true;
	iScreenActive = 1;
	xtSysQuant();
	auto *stick = SDL_GetGamepadJoystick(XGamepadHandle());
	check(
		SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTX, 32767) &&
			SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTY, 32767),
		"Could not move virtual stick"
	);
	for (bool scaled : {true, false}) {
		XGR_Obj.set_is_scaled_renderer(scaled);
		const int right = scaled ? 799 : 1279;
		const int bottom = scaled ? 599 : 799;
		// Saturate the 100 ms cap. A fractional pixel can carry into the next
		// tick under fast-math, but the clamped axis must hit the exact edge.
		const int step = scaled ? 60 : 96;
		XGR_MouseSetPos(right - 5, 100);
		SDL_Delay(105);
		xtSysQuant();
		const auto vertical = hotspot();
		check(
			vertical.x == right && std::abs(vertical.y - (100 + step)) <= 1,
			"Gamepad missed right edge or used wrong vertical speed"
		);
		XGR_MouseSetPos(100, bottom - 5);
		SDL_Delay(105);
		xtSysQuant();
		const auto horizontal = hotspot();
		check(
			horizontal.y == bottom && std::abs(horizontal.x - (100 + step)) <= 1,
			"Gamepad missed bottom edge or used wrong horizontal speed"
		);
	}
	XGamepadCleanup();
	SDL_DetachVirtualJoystick(id);
}
} // namespace

int main() {
	try {
		check_layout(1280, 800, 107, 1066);
		check_layout(1920, 1080, 240, 1440);
		check_layout(2560, 1080, 560, 1440);
		check_layout(800, 600, 0, 800);
		check_layout(1024, 768, 0, 1024);
		check_layout(1280, 721, 159.5f, 961);
		test::init_video();
		check_events();
		check_gamepad();
		check_inventory();
		check_cursor_edges();
		XGR_Finit();
		xtSysFinit();
		SDL_Quit();
		return 0;
	} catch (const std::exception &e) {
		std::cerr << e.what() << '\n';
		return 1;
	}
}
