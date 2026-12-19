#define _ROAD_
#include "zmod_client.h"

#include "global.h"
#include "lang.h"

#define SCREENSHOT

#define ISCREEN
// #define ACTINT
#define SHOW_LOGOS
#define SHOW_IMAGES

#ifdef QUICK_LOAD
#	undef ISCREEN
#	undef SHOW_IMAGES
#	undef SHOW_LOGOS
#endif

#include "_xsound.h"
#include "avi.h"

#define DEFINE_GAME_RTO_TIMERS
#include "runtime.h"

#include "backg.h"
#include "sqexp.h"

#include "core/session_rules.h"
#include "iscreen/settings_adapter.h"
#include "network.h"
#include "legacy/legacy_state.h"
#include "settings/settings.h"
#include "xgamepad.h"

#include "3d/3d_math.h"
#include "3d/3dgraph.h"
#include "3d/3dobject.h"
#include "3d/parser.h"

#include "actint/item_api.h"
#include "units/uvsapi.h"

void reconfigure_runtime_fps_scaled_state(double old_coeff, double new_coeff);

#include "terra/render.h"
#include "terra/vmap.h"
#include "terra/world.h"

#include "particle/df.h"
#include "particle/light.h"
#include "particle/particle.h"
#include "particle/partmap.h"

#include "uvs/diagen.h"
#include "uvs/screen.h"
#include "uvs/univang.h"

#ifdef VANGERS_UI_CONTENT_IR
extern int __internal_argc;
extern char **__internal_argv;
int RunUiContentIr(int argc, char **argv);
#endif
#ifdef VANGERS_SCRIPTING
#	include "ui/ui_renderer.h"
#	include "ui/actint_bitmap_source.h"
#	include "ui/actint_button_source.h"
#	include "ui/actint_counter_source.h"
#	include "ui/actint_indicator_source.h"
#	include "ui/actint_item_source.h"
#	include "ui/actint_location_source.h"
#	include "ui/actint_matrix_source.h"
#	include "ui/actint_menu_source.h"
#	include "ui/actint_panel_source.h"
#	include "ui/actint_prm_source.h"
#	include "ui/actint_surface_source.h"
#	include "ui/actint_world_source.h"
#	include "ui/ml_source.h"
#	include "ui/screen_capture.h"
#	include "ui/ui_test.h"
#	include "actint/acsconst.h"
#	include "actint/aci_evnt.h"
#	include "uvs/live_bridge.h"
#	include "script/live_session.h"
#endif

#include "dast/poly3d.h"

#include "terra/cpuid.h"
#include "units/effect.h"
#include "units/hobj.h"
#include "units/items.h"
#include "units/mechos.h"
#include "units/moveland.h"
#include "units/sensor.h"
#include "units/track.h"

#ifdef ACTINT
#	include "iscreen/ikeys.h"
#	include "iscreen/hfont.h"
#	include "iscreen/iscreen.h"
#	include "iscreen/controls.h"
#	include "iscreen/i_chat.h"
#	include "actint/actint.h"
#	include "actint/acsconst.h"
#endif

#include "palette.h"
#include "sound/hsound.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>

#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
#	include <locale.h>
#endif

#ifndef DBGCHECK
#	define DBGCHECK
#endif

#define RANDOMIZE

#ifdef MEMORY_STATISTICS
#	define MEMSTAT(a) fmem < "\r\n------->>>>>> " < a < "\r\n";
#else
#	define MEMSTAT(a)
#endif

// !!! The same params are in the mechos.cpp
#define SLOPE_MAX Pi / 6
#define MAX_ZOOM 384
#define MIN_ZOOM 128

#ifdef _LEGACY_VS_DEBUG
XStream fmemory("memstats.dmp", XS_OUT);
#endif

/* ----------------------------- EXTERN SECTION ---------------------------- */
extern XStream fout;
extern uchar *iscrPal;
extern int iSlotNumber;
extern int MainRqCounter, AuxRqCounter;
extern int RQ_THREAD_COUNT;
extern int SlopeQualityFactor;


extern int aciGroundPressingEnabled;

#ifdef ACTINT
extern int aciLoadLog;
extern int acsScreenID;
void acsDumpScreenState(const char *path);
void acsClosePauseScreen(void);
void acsHandleExtEvent(int code, int data0 = 0, int data1 = 0, int data2 = 0);
#endif

extern int NumHumanModel;


extern bool XGR_FULL_SCREEN;
void iPreInitFirst();

/* --------------------------- PROTOTYPE SECTION --------------------------- */
void ShowImageMousePress(int fl, int x, int y);
void ShowImageKeyPress(SDL_Event *k);
void ComlineAnalyze(int argc, char **argv);
void restore(void);
int NetInit(ServerFindChain *p);
void camera_reset();
int sqrint(int x);
void showF(int x0, int y0, int x1, int y1);
void showCell(void);
void showRadar(void);
void costab(void);
void buildField(void);
void MechPrepare(void);
void hObjPrepare(void);
void cycleTor(int &x, int &y);
void preCALC(void);
char *GetTargetName(const char *name);
void shotFlush(void);
void LoadingMessage(int flush = 0);
void vMapInit(void);
void theEND(void);
void ilandPrepare(void);
void aciSetCameraMenu(void);
void calc_view_factors();
void gameQuant(void);
void SetupPath(void);
char *getRC(void);

void GameTimerON_OFF(void);

void uvsRestoreVanger(void);

void MLload(void);
int MLquant(void);

#ifdef ACTINT
void aciLoadData(void);
void aInit(void);
void aRedraw(void);
void aKeyTrap(SDL_Event *k);
void actIntQuant(void);
void aciPrepareMenus(void);
int acsQuant(void);
void aciFreeAll(void);
void aciFreeUVS(void);
void aLoadFonts32(void);
char *Convert(const char *s, int back = 0);
char *ConvertUTF8(const char *s, int back = 0);
#	ifndef ISCREEN
void aKeyInit(void);
#	endif
#endif

#ifdef ISCREEN
void aci_LocationQuantPrepare(void);
void aci_LocationQuantFinit(void);
void aciResetDialogOverlay(void);
#endif

void KeyCenter(SDL_Event *key);
int distance(int, int);
extern int ibsout(int, int, void *, void *);
int sdlEventToCode(SDL_Event *event);

/* --------------------------- DEFINITION SECTION -------------------------- */

char *host_name = 0;
int host_port = DEFAULT_SERVER_PORT;

int network_log = 0;
int fps_frame, uvsQuantFrame, gameDQuantFrame, actQuantFrame, MLQuantFrame;
Uint64 fps_start;
char fps_string[20];

int stop_all_except_me = 0;

int ErrHExcept = 1;
int RAM16;
int emode;
int vSoundON, vSoundOFF;
int message_mode = 0;

int setTimerLog = 1;

#ifdef MEMORY_STATISTICS
XStream fmem("MEMORY.DMP", XS_OUT);
int memQ, memIndex;
int memStart;
void memstatInit(void);
void memstatDumpLeak(void);
#endif

int page;
Uint64 _Timer_;
int frame;

XBuffer msg_buf(16000);

int view_lock = 0;
int debug_view = 0;
int StandLog;
int loadingStatus = 1;


int MainRqCounter, AuxRqCounter;

int Verbose;

extern int SkipIntro;

int PalIterLock = 0;

// zmod
sqFont sysfont, zchatfont;
int *SI;
int *CO;

int zoom_delta;
int zoom_threshold;

int beebos;
int inHighPriority;

const char *roadFNTname = "road.fnt";
// zmod
const char *zchatFNTname = "zfont.fnt";


int Geo = 0;

int speed_correction_enabled = 1;
Uint64 prev_frame_time = 0;

iGameMap *curGMap;

static bool camera_zoom_dirty = false;

static void record_camera_zoom_setting(void) {
	if (!curGMap || curGMap->xsize <= 0)
		return;
	auto &manager = vangers::settings::settings_manager();
	if (!manager.is_loaded())
		manager.load();
	manager.get_mutable().gameplay.camera_zoom_level = std::clamp(
		static_cast<float>(vangers::legacy::camera().zmin) / static_cast<float>(curGMap->xsize),
		static_cast<float>(MIN_ZOOM) / 256.0f,
		static_cast<float>(MAX_ZOOM) / 256.0f
	);
	camera_zoom_dirty = true;
}

static void flush_camera_zoom_setting(void) {
	if (!camera_zoom_dirty)
		return;
	if (vangers::settings::save_settings())
		camera_zoom_dirty = false;
}

const char *mapFName = "wrlds.dat";

int WorldPrm;
int shotNum;

int ExclusiveLog = 1;
int DIBLog = 0;
int MMXsuppress;
int SkipCD;

#ifdef VANGERS_SCRIPTING
extern int iPause;
extern int aci_tmp;

namespace {
std::unique_ptr<vangers::ui::LayoutUiRenderer> layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> pause_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> shop_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> dialog_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> world_message_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> hud_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> results_layout_ui;
std::unique_ptr<vangers::ui::LayoutUiRenderer> identification_layout_ui;

// Native iscreen pages whose source rows are mapped by a layout. The native
// screen keeps drawing and running the original events; the renderer only names
// the source rows and forwards the click. Several native screens can share one
// layout when they use the same geometry (the two configuration pages and the
// five game-parameter variants).
struct NativeMapPage {
	std::unique_ptr<vangers::ui::LayoutUiRenderer> renderer;
	const char *screen;
	const char *layout;
	// The page text/geometry is already in the layout; the native screen keeps
	// only its selection/press events. Pages that still need the native bitmap
	// or dynamic text drawing leave this false.
	bool layout_drawn = false;
};

NativeMapPage native_map_pages[] = {
	{{}, "Multiplayer screen", "lan", true},
	{{}, "Server screen", "server", true},
	{{}, "Create server screen", "server_create", true},
	{{}, "Search server screen", "server_search", true},
	{{}, "iSearch server screen", "server_isearch", true},
	{{}, "Searching screen", "server_searching", true},
	{{}, "Configuration screen", "server_player", true},
	{{}, "Configuration screen 2", "server_player2", true},
	{{}, "Failed screen", "server_failed", true},
	{{}, "Server Config screen", "server_register", true},
	{{}, "Config Failed screen", "server_config_failed", true},
	{{}, "Server Info screen", "server_info", true},
	{{}, "Chat screen", "server_chat", true},
	{{}, "Select Game", "server_select_game", true},
	{{}, "Select Game2", "server_select_game", true},
	{{}, "HallOfFame screen", "server_hall_of_fame", true},
	{{}, "Game Params 0", "server_game_params", true},
	{{}, "Game Params 1", "server_game_params1", true},
	{{}, "Game Params 2", "server_game_params2", true},
	{{}, "Game Params 3", "server_game_params3", true},
	{{}, "Game Params 4", "server_game_params4", true},
	{{}, "INet Host screen", "server_host", true},
	{{}, "Port screen", "server_port", true},
};

// TEST-13 page harness: `VANGERS_UI_TEST_PAGE` selects one native page so the
// shared scenario runner can drive its `NativeMapPage` renderer without a
// network game. The main-menu harness is skipped in that mode.
const char *UiTestPageName() {
	const char *name = std::getenv("VANGERS_UI_TEST_PAGE");
	return name != nullptr && *name != '\0' ? name : nullptr;
}

std::vector<vangers::ui::LayoutGameModeRow> BuildModGameModeRows() {
	std::vector<vangers::ui::LayoutGameModeRow> rows;
	// Page goldens are captured with the vanilla mode list so installed test
	// mods cannot change their pixels.
	if (std::getenv("VANGERS_UI_TEST_NO_MOD_ROWS") != nullptr) {
		return rows;
	}
	if (auto *session = uvsLiveScriptingSession()) {
		auto add_row = [&rows](const vangers::script::GameModeDefinition &mode) {
			for (const vangers::ui::LayoutGameModeRow &row : rows) {
				if (row.name == mode.name) {
					return;
				}
			}
			vangers::ui::LayoutGameModeRow row;
			row.name = mode.name;
			row.title = mode.title.empty() ? mode.name : mode.title;
			rows.push_back(std::move(row));
		};
		for (const vangers::script::GameModeDefinition &mode :
			 session->Data().GameModes().Modes()) {
			add_row(mode);
		}
		for (const vangers::script::GameModeDefinition &mode :
			 session->ModGameModes().Modes()) {
			add_row(mode);
		}
	}
	return rows;
}

vangers::ui::LayoutUiRenderer *NativePageRendererFor(const char *screen) {
	if (screen == nullptr) {
		return nullptr;
	}
	if (std::string_view(screen) == "Identification screen" ||
		std::string_view(screen) == "Identification screen2") {
		return identification_layout_ui.get();
	}
	if (std::string_view(screen) == "MultiGame Results screen" ||
		std::string_view(screen) == "MultiGame Results screen 2") {
		return results_layout_ui.get();
	}
	for (NativeMapPage &page : native_map_pages) {
		if (std::string_view(page.screen) == screen) {
			return page.renderer.get();
		}
	}
	return nullptr;
}

bool LayoutEscaveInputHook(int code, int x, int y) {
	if (layout_ui != nullptr && layout_ui->HandleLiveInput(code, x, y)) {
		return true;
	}
	if (identification_layout_ui != nullptr &&
		identification_layout_ui->HandleLiveInput(code, x, y)) {
		return true;
	}
	for (const NativeMapPage &page : native_map_pages) {
		if (page.renderer != nullptr && page.renderer->HandleLiveInput(code, x, y)) {
			return true;
		}
	}
	if (results_layout_ui != nullptr && results_layout_ui->HandleLiveInput(code, x, y)) {
		return true;
	}
	return false;
}

void StartEscaveLayoutUI() {
	if (layout_ui == nullptr || layout_ui->EscaveActive()) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr || iPause) {
		return;
	}
	// Wait for the horizontal move to finish: the location page is offset 0,
	// its shop page is offset 800.
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	// The location page is still rendered by the native iScreen. Its
	// ground/window shutters are terrain overlays whose open/close animations
	// depend on the original object order and fon capture. Overlaying the
	// layout chrome here made the windows look open on re-entry and distorted
	// their opening animation. Keep this page native until the layout
	// renderer owns those terrain layers too.
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs == 0) {
		return;
	}
	const char *layout_name = "escave_shop_chrome";
	if (vangers::legacy::act_int_dispatcher() != nullptr && vangers::legacy::act_int_dispatcher()->curLocData != nullptr) {
		layout_ui->SetLocation(vangers::legacy::act_int_dispatcher()->curLocData->ID);
	}
	std::string error;
	if (!layout_ui->StartEscave(layout_name, &error)) {
		std::cerr << "escave layout disabled: " << error << '\n';
	}
}

void TickShopActIntLayoutUI();
void TickDialogActIntLayoutUI();

iScreen *CurrentIdentificationScreen() {
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return nullptr;
	}
	iScreen *first = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen");
	if (vangers::legacy::iscreen_dispatcher()->curScr == first) {
		return first;
	}
	iScreen *second = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen2");
	if (vangers::legacy::iscreen_dispatcher()->curScr == second) {
		return second;
	}
	return nullptr;
}

void TickEscaveLayoutUI() {
	if (iPause) {
		// The pause screen is an ActInt overlay; do not paint the layout over it.
		return;
	}
	TickShopActIntLayoutUI();
	TickDialogActIntLayoutUI();
	if (layout_ui == nullptr) {
		return;
	}
	if (layout_ui->EscaveActive()) {
		layout_ui->QuantEscave();
		return;
	}
	const bool identification = CurrentIdentificationScreen() != nullptr;
	if (identification) {
		// The native identification screen keeps drawing and running its text
		// input; the layout only provides the interactive rows. Wait until the
		// slide/event finishes before swapping in the layout.
		if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
			return;
		}
		std::string error;
		const bool layout_drawn = std::getenv("VANGERS_UI_TEST_NATIVE_PAGE") == nullptr;
		if (!layout_ui->StartEscave("identification", &error, true, layout_drawn)) {
			std::cerr << "identification layout disabled: " << error << '\n';
		} else {
			layout_ui->QuantEscave();
		}
		return;
	}
	StartEscaveLayoutUI();
}

void TickShopActIntLayoutUI() {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher() == nullptr) {
		return;
	}
	const bool active = (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE) != 0 &&
						vangers::legacy::iscreen_dispatcher()->curScr != nullptr && vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs == 800;
	if (shop_layout_ui == nullptr) {
		shop_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (shop_layout_ui->ShopActIntActive()) {
		if (!active) {
			shop_layout_ui->Stop();
		} else {
			shop_layout_ui->QuantShopActInt();
		}
		return;
	}
	if (!active) {
		return;
	}
	std::string error;
	if (!shop_layout_ui->StartShopActInt(&error)) {
		std::cerr << "shop layout disabled: " << error << '\n';
	}
}

void TickDialogActIntLayoutUI() {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher() == nullptr) {
		return;
	}
	const bool active = vangers::legacy::act_int_dispatcher()->qMenu != nullptr &&
						(vangers::legacy::act_int_dispatcher()->qMenu->flags & FMC_DATA_INIT) != 0 &&
						(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE) == 0;
	if (dialog_layout_ui == nullptr) {
		dialog_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (dialog_layout_ui->DialogActIntActive()) {
		if (!active) {
			dialog_layout_ui->Stop();
		} else {
			dialog_layout_ui->QuantDialogActInt();
		}
		return;
	}
	if (!active) {
		return;
	}
	std::string error;
	if (!dialog_layout_ui->StartDialogActInt(&error)) {
		std::cerr << "dialog layout disabled: " << error << '\n';
	}
}

void TickHudLayoutUI() {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	const bool active =
		vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) == 0 && vangers::legacy::pause() == 0;
	if (hud_layout_ui == nullptr) {
		hud_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (hud_layout_ui->HudActive()) {
		if (!active) {
			hud_layout_ui->Stop();
		} else {
			hud_layout_ui->QuantHud();
		}
		return;
	}
	if (!active) {
		return;
	}
	std::string error;
	if (!hud_layout_ui->StartHud(&error)) {
		std::cerr << "hud layout disabled: " << error << '\n';
	}
}

void TickWorldMessageLayoutUI() {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	const bool active = vangers::legacy::act_int_dispatcher()->curPrompt != nullptr && vangers::legacy::act_int_dispatcher()->curPrompt->NumStr > 0;
	if (world_message_layout_ui == nullptr) {
		world_message_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (world_message_layout_ui->WorldMessageActive()) {
		if (!active) {
			world_message_layout_ui->Stop();
		} else {
			world_message_layout_ui->QuantWorldMessage();
		}
		return;
	}
	if (!active) {
		return;
	}
	std::string error;
	if (!world_message_layout_ui->StartWorldMessage(&error)) {
		std::cerr << "world message layout disabled: " << error << '\n';
	}
}

void StopEscaveLayoutUI() {
	if (layout_ui != nullptr && layout_ui->EscaveActive()) {
		layout_ui->Stop();
	}
	if (shop_layout_ui != nullptr && shop_layout_ui->ShopActIntActive()) {
		shop_layout_ui->Stop();
	}
	if (dialog_layout_ui != nullptr && dialog_layout_ui->DialogActIntActive()) {
		dialog_layout_ui->Stop();
	}
}

iScreen *CurrentResultsScreen() {
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return nullptr;
	}
	iScreen *first = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("MultiGame Results screen");
	if (vangers::legacy::iscreen_dispatcher()->curScr == first) {
		return first;
	}
	iScreen *second = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("MultiGame Results screen 2");
	if (vangers::legacy::iscreen_dispatcher()->curScr == second) {
		return second;
	}
	return nullptr;
}

// The results screens draw their title/rows from the layouts at rest and hand
// the frame back to the native objects while a row/back event is active. Clicks
// on the layout row boxes are forwarded to the original iscreen event.
void TickResultsLayoutUI() {
	if (!uvsLiveUiRendererEnabled()) {
		if (results_layout_ui && results_layout_ui->ResultsActive()) {
			results_layout_ui->Stop();
		}
		return;
	}
	iScreen *current = CurrentResultsScreen();
	if (results_layout_ui == nullptr) {
		results_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (results_layout_ui->ResultsActive()) {
		results_layout_ui->QuantResults(current);
		if (results_layout_ui->ResultsActive()) {
			return;
		}
	}
	if (current == nullptr) {
		return;
	}
	const char *layout_name = current->ScreenOffs == 0 ? "results_chrome" : "results_detail";
	std::string error;
	if (!results_layout_ui->StartResults(layout_name, &error)) {
		std::cerr << "results layout disabled: " << error << '\n';
	}
}

// Identification screen (network setup): the native iscreen keeps drawing and
// running the text input/color/connect events; this renderer only supplies the
// interactive rows and forwards clicks to the native objects.
void TickIdentificationLayoutUI() {
	if (!uvsLiveUiRendererEnabled()) {
		if (identification_layout_ui && identification_layout_ui->EscaveActive()) {
			identification_layout_ui->Stop();
		}
		return;
	}
	iScreen *current = CurrentIdentificationScreen();
	if (identification_layout_ui == nullptr) {
		identification_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (identification_layout_ui->EscaveActive()) {
		identification_layout_ui->QuantEscave();
		if (identification_layout_ui->EscaveActive()) {
			return;
		}
	}
	if (current == nullptr) {
		return;
	}
	if (current->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	std::string error;
	const bool layout_drawn = std::getenv("VANGERS_UI_TEST_NATIVE_PAGE") == nullptr;
	if (!identification_layout_ui->StartEscave("identification", &error, true, layout_drawn)) {
		std::cerr << "identification layout disabled: " << error << '\n';
		return;
	}
	identification_layout_ui->QuantEscave();
}

// The multiplayer entry, join-server and network setup pages are native
// iscreens whose rows are mapped by a layout. The native screen keeps drawing
// the title/options and running the original row/back/network events; the
// layout owns the source rows and named actions and forwards the click.
iScreen *CurrentNativeScreen(const char *name) {
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return nullptr;
	}
	iScreen *screen = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(name);
	return vangers::legacy::iscreen_dispatcher()->curScr == screen ? screen : nullptr;
}

void TickNativeMapLayoutUI(NativeMapPage &page) {
	if (!uvsLiveUiRendererEnabled()) {
		if (page.renderer && page.renderer->EscaveActive()) {
			page.renderer->Stop();
		}
		return;
	}
	iScreen *current = CurrentNativeScreen(page.screen);
	if (page.renderer == nullptr) {
		if (current == nullptr) {
			return;
		}
		page.renderer = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (page.renderer->EscaveActive()) {
		if (std::string_view(page.screen) == "Select Game" ||
			std::string_view(page.screen) == "Select Game2") {
			// The live mod session can finish loading after the page renderer
			// starts; refresh until the content mode rows are available.
			page.renderer->SetGameModeRows(BuildModGameModeRows());
		}
		page.renderer->QuantEscave();
		if (page.renderer->EscaveActive()) {
			return;
		}
	}
	if (current == nullptr) {
		return;
	}
	// Wait for the page slide/event to finish: the layout keeps the page's
	// world offset (0 for the server pages, 800 for the network pages).
	if (current->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	// The native page owns this frame; never let the main-menu layout paint
	// over it if a handoff left both renderers alive.
	if (layout_ui && layout_ui->Active()) {
		layout_ui->Stop();
	}
	// TEST-13 A/B hook: force the native drawing path even for a converted
	// page so the live goldens can be compared pixel for pixel.
	const bool layout_drawn =
		page.layout_drawn && std::getenv("VANGERS_UI_TEST_NATIVE_PAGE") == nullptr;
	std::string error;
	if (!page.renderer->StartEscave(page.layout, &error, true, layout_drawn)) {
		std::cerr << page.layout << " layout disabled: " << error << '\n';
		return;
	}
	if (std::string_view(page.screen) == "Select Game" ||
		std::string_view(page.screen) == "Select Game2") {
		page.renderer->SetGameModeRows(BuildModGameModeRows());
	}
	page.renderer->QuantEscave();
}

void TickNativeMapLayoutUIs() {
	for (NativeMapPage &page : native_map_pages) {
		TickNativeMapLayoutUI(page);
	}
}

void StopNativeMapLayoutUIs() {
	for (NativeMapPage &page : native_map_pages) {
		if (page.renderer) {
			page.renderer->Stop();
			page.renderer.reset();
		}
	}
}

// In-game ActInt inventory overlay: the layout owns the interactive widgets
// and validates the named actions; KeyQuant still runs the native button
// events and ActInt keeps drawing the background/matrix/panels.
void TickInventoryLayoutUI() {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	const bool is_inventory =
		vangers::legacy::act_int_dispatcher()->curMode == AS_INV_MODE && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) == 0;
	if (layout_ui == nullptr) {
		layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	if (layout_ui->InventoryActive()) {
		if (!is_inventory) {
			layout_ui->Stop();
		} else {
			layout_ui->QuantInventory();
		}
		return;
	}
	if (!is_inventory) {
		return;
	}
	std::string error;
	if (!layout_ui->StartInventory(&error)) {
		std::cerr << "inventory layout disabled: " << error << '\n';
	}
}
} // namespace

bool iShopActIntLayoutActive() {
	return shop_layout_ui != nullptr && shop_layout_ui->ShopActIntActive();
}

bool iDialogActIntLayoutActive() {
	return dialog_layout_ui != nullptr && dialog_layout_ui->DialogActIntActive();
}

bool iWorldMessageLayoutActive() {
	return world_message_layout_ui != nullptr && world_message_layout_ui->WorldMessageActive();
}

bool iHudLayoutActive() {
	return hud_layout_ui != nullptr && hud_layout_ui->HudActive();
}

bool iStartPauseLayoutUI() {
	if (pause_layout_ui == nullptr) {
		pause_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	std::string error;
	if (!pause_layout_ui->StartPause(&error)) {
		std::cerr << "pause layout disabled: " << error << '\n';
		pause_layout_ui.reset();
		return false;
	}
	return true;
}

int iQuantPauseLayoutUI() {
	if (pause_layout_ui == nullptr) {
		return 0;
	}
	std::string command;
	if (!pause_layout_ui->QuantPause(&command)) {
		return 0;
	}
	if (command == "resume") {
		return 1;
	}
	if (command == "abort") {
		return 2;
	}
	return 0;
}

void iStopPauseLayoutUI() {
	if (pause_layout_ui != nullptr) {
		pause_layout_ui->Stop();
		pause_layout_ui.reset();
	}
}

bool iStartSaveLayoutUI() {
	// Migration parity hook: keep the native save screen as the oracle.
	if (std::getenv("VANGERS_UI_TEST_SAVE_NATIVE") != nullptr) {
		return false;
	}
	if (pause_layout_ui == nullptr) {
		pause_layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
	}
	std::string error;
	if (!pause_layout_ui->StartSave(&error)) {
		std::cerr << "save layout disabled: " << error << '\n';
		pause_layout_ui.reset();
		return false;
	}
	return true;
}

int iQuantSaveLayoutUI() {
	if (pause_layout_ui == nullptr) {
		return 0;
	}
	std::string command;
	if (!pause_layout_ui->QuantSave(&command)) {
		return 0;
	}
	if (command == "saved") {
		return 1;
	}
	if (command == "cancel") {
		return 2;
	}
	return 0;
}

void iStopSaveLayoutUI() {
	iStopPauseLayoutUI();
}

void iSaveTestClick(int x, int y) {
	if (pause_layout_ui != nullptr) {
		pause_layout_ui->SaveClickForTest(x, y);
	}
}

void iSaveTestText(const char *text) {
	if (pause_layout_ui != nullptr && text != nullptr) {
		pause_layout_ui->SaveTextForTest(text);
	}
}

void iSaveTestKey(int scancode) {
	if (pause_layout_ui != nullptr) {
		pause_layout_ui->SaveKeyForTest(scancode);
	}
}

void iRestartEscaveLayoutUI() {
	StopEscaveLayoutUI();
}

void iPauseTestKey(int scancode) {
	if (pause_layout_ui != nullptr) {
		pause_layout_ui->PauseKeyForTest(scancode);
	}
}

void iPauseTestClick(int x, int y) {
	if (pause_layout_ui != nullptr) {
		pause_layout_ui->PauseClickForTest(x, y);
	}
}

namespace {

int game_pause_test_frames = -1;
int game_pause_test_wait_frames = 0;
bool game_pause_test_started = false;
bool game_pause_test_cleared = false;
bool game_pause_layout_tried = false;
bool game_pause_layout_active = false;

bool GamePauseTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_GAME_PAUSE") != nullptr;
	return enabled;
}

void GamePauseTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "game pause snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/game_pause" + suffix_text + ".bmp", &error)) {
		std::cerr << "game pause snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/game_pause" + suffix_text + ".raw", &error)) {
		std::cerr << "game pause snapshot: " << error << '\n';
		std::exit(1);
	}
	acsDumpScreenState((base + "/game_pause" + suffix_text + ".txt").c_str());
}

void GamePauseTestExit(const char *mode) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::exit(1);
	}
	std::ofstream stream(std::string(output) + "/game_pause_exit.txt", std::ios::binary);
	if (stream) {
		stream << "exit=" << mode << '\n';
		stream.flush();
	}
	std::cout << "game pause " << mode << " path completed" << std::endl;
	std::exit(0);
}

void GamePauseTestCapture() {
	if (!GamePauseTestEnabled() || game_pause_test_frames < 0) {
		return;
	}
	game_pause_test_frames++;
	const bool actions = std::getenv("VANGERS_UI_TEST_PAUSE_ACTIONS") != nullptr;
	if (game_pause_test_frames == 16) {
		GamePauseTestWrite("");
		if (!actions) {
			std::cout << "game pause snapshot written" << std::endl;
			std::exit(0);
		}
		return;
	}
	if (!actions) {
		return;
	}
	if (game_pause_test_frames == 17) {
		if (pause_layout_ui != nullptr) {
			pause_layout_ui->PauseActivateForTest("sound_mode");
		}
	} else if (game_pause_test_frames == 18) {
		if (pause_layout_ui != nullptr) {
			pause_layout_ui->PauseSetScrollerForTest("sound_volume", 51);
		}
	} else if (game_pause_test_frames == 19) {
		if (pause_layout_ui != nullptr) {
			pause_layout_ui->PauseKeyForTest(SDL_SCANCODE_S);
		}
	} else if (game_pause_test_frames == 24) {
		GamePauseTestWrite("_actions");
		if (std::getenv("VANGERS_UI_TEST_PAUSE_EXIT") == nullptr) {
			std::cout << "game pause action snapshot written" << std::endl;
			std::exit(0);
		}
	} else if (game_pause_test_frames == 25) {
		const char *exit_mode = std::getenv("VANGERS_UI_TEST_PAUSE_EXIT");
		if (pause_layout_ui != nullptr && exit_mode != nullptr) {
			if (std::strcmp(exit_mode, "abort") == 0) {
				pause_layout_ui->PauseActivateForTest("abort");
			} else {
				pause_layout_ui->PauseActivateForTest("resume");
			}
		}
	}
}

void GamePauseTestBegin() {
	if (!GamePauseTestEnabled() || game_pause_test_started || vangers::legacy::pause() != 0) {
		return;
	}
	// The escave-to-surface transition fades the palette in. Give the world a
	// couple of seconds to settle so the pause baseline is not captured while
	// the surface is still too dark.
	if (++game_pause_test_wait_frames < 60) {
		return;
	}
	vangers::legacy::pause() = 1;
	acsScreenID = ACS_PAUSE_SCREEN1;
	game_pause_test_started = true;
}

// ---------------------------------------------------------------------------
// Inventory baseline helper (TEST-13/UI-14).
//
// The in-game inventory is the ActInt AS_INV_MODE overlay: the native IBS
// inventory background, the two pickup buttons, the mech item matrix, its
// counters and the item InfoPanel. The helper enters the overlay through the
// same two events the fullscreen Enter shortcut queues and dumps the native
// state so the layout migration can keep a byte-for-byte guard.
// ---------------------------------------------------------------------------

int inventory_test_frames = -1;
int inventory_test_wait_frames = 0;
bool inventory_test_started = false;

bool InventoryTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_INVENTORY") != nullptr;
	return enabled;
}

void DumpInventoryInfoPanel(std::ofstream &stream, const char *kind, InfoPanel *panel) {
	if (panel == nullptr) {
		return;
	}
	stream << kind << "=type=" << panel->type << ",interf=" << panel->interf_type
		   << ",x=" << panel->PosX << ",y=" << panel->PosY << ",sx=" << panel->SizeX
		   << ",sy=" << panel->SizeY << ",offsx=" << panel->OffsX << ",offsy=" << panel->OffsY
		   << ",maxstr=" << panel->MaxStr << '\n';
	const int row_count =
		panel->items->Size >= 0 && panel->items->Size < 512 ? panel->items->Size : 512;
	int index = 0;
	InfoPanelItem *item = (InfoPanelItem *)panel->items->first;
	while (item != nullptr && index < row_count) {
		stream << kind << "_row=" << index << ",text=" << item->ID_ptr << ",font=" << item->font
			   << ",color=" << item->color << '\n';
		item = (InfoPanelItem *)item->next;
		index++;
	}
}

void DumpInventoryCounters(std::ofstream &stream, const char *kind, iList *counters) {
	if (counters == nullptr) {
		return;
	}
	int index = 0;
	CounterPanel *counter = (CounterPanel *)counters->last;
	while (counter != nullptr) {
		stream << kind << "=" << index << ",id=" << counter->ID << ",type=" << counter->type
			   << ",x=" << counter->PosX << ",y=" << counter->PosY << ",sx=" << counter->SizeX
			   << ",sy=" << counter->SizeY << ",maxlen=" << counter->MaxLen
			   << ",value=" << (counter->value_ptr != nullptr ? *counter->value_ptr : -1)
			   << ",last=" << counter->last_value << ",flags=" << counter->flags << '\n';
		counter = (CounterPanel *)counter->prev;
		index++;
	}
}

void DumpInventoryButtons(std::ofstream &stream, const char *kind, iList *buttons) {
	if (buttons == nullptr) {
		return;
	}
	int index = 0;
	aButton *button = (aButton *)buttons->last;
	while (button != nullptr) {
		const char *action = ActIntActionName(button->action);
		stream << kind << "=" << index << ",id=" << button->ID << ",control=" << button->ControlID
			   << ",type=" << button->type << ",x=" << button->PosX << ",y=" << button->PosY
			   << ",sx=" << button->SizeX << ",sy=" << button->SizeY
			   << ",frames=" << button->numFrames << ",frame=" << button->cur_frame
			   << ",flags=" << button->flags << ",active=" << button->activeCount
			   << ",count=" << button->curCount
			   << ",action=" << (action != nullptr ? action : "none")
			   << ",event=" << button->eventData << '\n';
		button = (aButton *)button->prev;
		index++;
	}
}

void DumpInventoryInds(std::ofstream &stream, iList *inds) {
	if (inds == nullptr) {
		return;
	}
	int index = 0;
	aIndData *ind = (aIndData *)inds->last;
	while (ind != nullptr) {
		stream << "indicator=" << index << ",id=" << ind->ID << ",type=" << ind->type
			   << ",x=" << ind->PosX << ",y=" << ind->PosY << ",sx=" << ind->SizeX
			   << ",sy=" << ind->SizeY << ",flags=" << ind->flags << ",values=" << ind->NumVals;
		for (int i = 0; i < ind->NumVals; i++) {
			stream << "," << (ind->value_ptr[i] != nullptr ? *ind->value_ptr[i] : -1);
		}
		stream << '\n';
		ind = (aIndData *)ind->prev;
		index++;
	}
}

void DumpInventoryMatrix(std::ofstream &stream, const char *kind, invMatrix *matrix) {
	if (matrix == nullptr) {
		stream << kind << "=none\n";
		return;
	}
	stream << kind << "=type=" << matrix->type << ",x=" << matrix->ScreenX
		   << ",y=" << matrix->ScreenY << ",sx=" << matrix->ScreenSizeX
		   << ",sy=" << matrix->ScreenSizeY << ",cells=" << matrix->SizeX << "x" << matrix->SizeY
		   << ",flags=" << matrix->flags << ",maxload=" << matrix->maxLoad << '\n';
	for (int y = 0; y < matrix->SizeY; y++) {
		for (int x = 0; x < matrix->SizeX; x++) {
			invMatrixCell *cell = matrix->matrix[x + y * matrix->SizeX];
			stream << kind << "_cell=" << x << "," << y
				   << ",type=" << (cell != nullptr ? cell->type : -1)
				   << ",slot_type=" << (cell != nullptr ? cell->slotType : -1)
				   << ",slot=" << (cell != nullptr ? cell->slotNumber : -1)
				   << ",flags=" << (cell != nullptr ? cell->flags : -1);
			if (cell != nullptr && cell->item != nullptr) {
				stream << ",item=" << cell->item->ID << ",name=" << cell->item->ID_ptr
					   << ",class=" << cell->item->classID << ",item_flags=" << cell->item->flags;
			}
			stream << '\n';
		}
	}
}

void InventoryCompositeScreen() {
	// The ActInt overlay lives in the 2D index buffer; the world lives in the
	// default buffer. Compose them the same way XGR_Screen::blitRgba does so
	// the BMP/raw baseline shows the inventory, not the animated world.
	unsigned char *default_buffer = XGR_Obj.get_default_render_buffer();
	const unsigned char *buffer_2d = XGR_Obj.get_2d_render_buffer();
	constexpr int pixels = 800 * 600;
	for (int i = 0; i < pixels; i++) {
		if (buffer_2d[i] != 0) {
			default_buffer[i] = buffer_2d[i];
		}
	}
}

void InventoryTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "inventory snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	InventoryCompositeScreen();
	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/inventory" + suffix_text + ".bmp", &error)) {
		std::cerr << "inventory snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/inventory" + suffix_text + ".raw", &error)) {
		std::cerr << "inventory snapshot: " << error << '\n';
		std::exit(1);
	}
	std::ofstream stream(base + "/inventory" + suffix_text + ".txt", std::ios::binary);
	if (!stream) {
		std::cerr << "inventory snapshot: cannot write dump\n";
		std::exit(1);
	}
	stream << "mode=" << (vangers::legacy::act_int_dispatcher()->curMode == AS_INV_MODE ? "inventory" : "info") << '\n';
	stream << "flags=" << vangers::legacy::act_int_dispatcher()->flags << '\n';
	stream << "cur_mode=" << vangers::legacy::act_int_dispatcher()->curMode << '\n';
	stream << "cur_screen=" << vangers::legacy::act_int_dispatcher()->curScrMode << ",prev_screen=" << vangers::legacy::act_int_dispatcher()->prevScrMode
		   << '\n';
	stream << "cur_item=" << (vangers::legacy::act_int_dispatcher()->curItem != nullptr ? vangers::legacy::act_int_dispatcher()->curItem->ID : -1) << '\n';
	stream << "pickup_items=" << vangers::legacy::pickup_items() << '\n';
	stream << "pickup_devices=" << vangers::legacy::pickup_devices() << '\n';
	stream << "layout="
		   << (layout_ui != nullptr && layout_ui->InventoryActive() ? "active" : "inactive")
		   << '\n';
	stream << "counter_source=" << (vangers::ui::SourceActIntCountersActive() ? "source" : "native")
		   << '\n';
	stream << "counter_parity=" << vangers::ui::SourceActIntCountersParityReport() << '\n';
	stream << "button_source=" << (vangers::ui::SourceActIntButtonsActive() ? "source" : "native")
		   << '\n';
	stream << "button_parity=" << vangers::ui::SourceActIntButtonsParityReport() << '\n';
	stream << "panel_source=" << (vangers::ui::SourceActIntPanelsActive() ? "source" : "native")
		   << '\n';
	stream << "panel_parity=" << vangers::ui::SourceActIntPanelsParityReport() << '\n';
	stream << "matrix_source=" << (vangers::ui::SourceActIntMatricesActive() ? "source" : "native")
		   << '\n';
	stream << "matrix_parity=" << vangers::ui::SourceActIntMatricesParityReport() << '\n';
	stream << "item_source=" << (vangers::ui::SourceActIntItemsActive() ? "source" : "native")
		   << '\n';
	stream << "item_parity=" << vangers::ui::SourceActIntItemsParityReport() << '\n';
	stream << "world_source=" << (vangers::ui::SourceActIntWorldActive() ? "source" : "native")
		   << '\n';
	stream << "world_parity=" << vangers::ui::SourceActIntWorldParityReport() << '\n';
	stream << "surface_source=" << (vangers::ui::SourceActIntSurfacesActive() ? "source" : "native")
		   << '\n';
	stream << "surface_parity=" << vangers::ui::SourceActIntSurfacesParityReport() << '\n';
	DumpInventoryButtons(stream, "int_button", vangers::legacy::act_int_dispatcher()->intButtons);
	DumpInventoryButtons(stream, "inv_button", vangers::legacy::act_int_dispatcher()->invButtons);
	DumpInventoryButtons(stream, "inf_button", vangers::legacy::act_int_dispatcher()->infButtons);
	DumpInventoryMatrix(stream, "cur_matrix", vangers::legacy::act_int_dispatcher()->curMatrix);
	DumpInventoryMatrix(stream, "second_matrix", vangers::legacy::act_int_dispatcher()->secondMatrix);
	DumpInventoryCounters(stream, "int_counter", vangers::legacy::act_int_dispatcher()->intCounters);
	DumpInventoryCounters(stream, "inv_counter", vangers::legacy::act_int_dispatcher()->invCounters);
	DumpInventoryCounters(stream, "inf_counter", vangers::legacy::act_int_dispatcher()->infCounters);
	DumpInventoryInds(stream, vangers::legacy::act_int_dispatcher()->indList);
	DumpInventoryInfoPanel(stream, "info_panel", vangers::legacy::act_int_dispatcher()->iP);
	if (vangers::legacy::act_int_dispatcher()->iP != vangers::legacy::act_int_dispatcher()->ascr_iP) {
		DumpInventoryInfoPanel(stream, "ascr_info_panel", vangers::legacy::act_int_dispatcher()->ascr_iP);
	}
}

void InventoryTestBegin() {
	if (!InventoryTestEnabled() || inventory_test_started) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	// The escave-to-surface transition fades the palette in; wait for the same
	// settled surface the game-pause baseline uses.
	if (++inventory_test_wait_frames < 60) {
		return;
	}
	if (vangers::legacy::act_int_dispatcher()->curMode != AS_INV_MODE) {
		// Mirror the fullscreen Enter shortcut: set_mode and fullscreen_change
		// are queued together and dispatched by the next actIntQuant tick.
		vangers::legacy::act_int_dispatcher()->set_fullscreen(true);
		vangers::legacy::act_int_dispatcher()->send_event(ActIntAction::set_mode, AS_INV_MODE);
		vangers::legacy::act_int_dispatcher()->send_event(ActIntAction::fullscreen_change);
	}
	inventory_test_started = true;
	inventory_test_frames = 0;
}

void InventoryTestExit(const char *mode) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::exit(1);
	}
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->curMode != AS_INFO_MODE) {
		std::cerr << "inventory close path did not leave AS_INV_MODE\n";
		std::exit(1);
	}
	std::ofstream stream(std::string(output) + "/inventory_exit.txt", std::ios::binary);
	if (stream) {
		stream << "exit=" << mode << '\n';
		stream.flush();
	}
	std::cout << "inventory " << mode << " path completed" << std::endl;
	std::exit(0);
}

void InventoryTestCapture() {
	if (!InventoryTestEnabled() || !inventory_test_started || inventory_test_frames < 0) {
		return;
	}
	inventory_test_frames++;
	const bool actions = std::getenv("VANGERS_UI_TEST_INVENTORY_ACTIONS") != nullptr;
	if (inventory_test_frames == 16) {
		InventoryTestWrite("");
		if (!actions) {
			std::cout << "inventory snapshot written" << std::endl;
			std::exit(0);
		}
		return;
	}
	if (!actions) {
		return;
	}
	if (inventory_test_frames == 17) {
		if (layout_ui != nullptr) {
			layout_ui->InventoryActivateForTest("pickup_weapons");
		}
	} else if (inventory_test_frames == 18) {
		if (layout_ui != nullptr) {
			layout_ui->InventoryActivateForTest("pickup_items");
		}
	} else if (inventory_test_frames == 26) {
		InventoryTestWrite("_actions");
		if (std::getenv("VANGERS_UI_TEST_INVENTORY_EXIT") == nullptr) {
			std::cout << "inventory action snapshot written" << std::endl;
			std::exit(0);
		}
	} else if (inventory_test_frames == 27) {
		if (layout_ui != nullptr) {
			layout_ui->InventoryActivateForTest("toggle_inventory");
		}
	} else if (inventory_test_frames == 36) {
		InventoryTestExit("close");
	}
}

// ---------------------------------------------------------------------------
// In-game HUD baseline helper (TEST-13/UI-14).
//
// The surface HUD is the ActInt info-mode set: indicators, main menus,
// buttons, counters, InfoPanels and the IBS backdrop. The helper waits for the
// surface palette, dumps the live native objects and writes the 800x600
// BMP/raw frame before the animated world backdrop is cleared.
// ---------------------------------------------------------------------------

int hud_test_frames = -1;
int hud_test_wait_frames = 0;
bool hud_test_started = false;

bool HudTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_HUD") != nullptr;
	return enabled;
}

void DumpHudIndicators(std::ofstream &stream) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->indList == nullptr) {
		return;
	}
	int index = 0;
	aIndData *indicator = (aIndData *)vangers::legacy::act_int_dispatcher()->indList->last;
	while (indicator != nullptr && index < 128) {
		stream << "indicator=" << index << ",id=" << indicator->ID << ",type=" << indicator->type
			   << ",x=" << indicator->PosX << ",y=" << indicator->PosY << ",sx=" << indicator->SizeX
			   << ",sy=" << indicator->SizeY << ",flags=" << indicator->flags
			   << ",values=" << indicator->NumVals;
		for (int value = 0; value < indicator->NumVals; value++) {
			stream << ","
				   << (indicator->value_ptr[value] != nullptr ? *indicator->value_ptr[value] : -1);
		}
		stream << '\n';
		indicator = (aIndData *)indicator->prev;
		index++;
	}
}

void DumpHudMenus(std::ofstream &stream, const char *kind, iList *menus) {
	if (menus == nullptr) {
		return;
	}
	int index = 0;
	fncMenu *menu = (fncMenu *)menus->last;
	while (menu != nullptr && index < 64) {
		stream << kind << "=" << index << ",type=" << menu->type << ",fnc=" << menu->curFunction
			   << ",x=" << menu->PosX << ",y=" << menu->PosY << ",sx=" << menu->SizeX
			   << ",sy=" << menu->SizeY << ",items=" << menu->items->Size
			   << ",vitems=" << menu->VItems << ",flags=" << menu->flags
			   << ",active=" << ((menu->flags & FM_ACTIVE) != 0) << ",selected="
			   << (menu->curItem != nullptr && menu->curItem->name != nullptr ? menu->curItem->name
																			  : "")
			   << '\n';
		menu = (fncMenu *)menu->prev;
		index++;
	}
}

void DumpHudButtons(std::ofstream &stream, const char *kind, iList *buttons) {
	if (buttons == nullptr) {
		return;
	}
	int index = 0;
	aButton *button = (aButton *)buttons->last;
	while (button != nullptr && index < 128) {
		stream << kind << "=" << index << ",id=" << button->ID << ",control=" << button->ControlID
			   << ",type=" << button->type << ",x=" << button->PosX << ",y=" << button->PosY
			   << ",sx=" << button->SizeX << ",sy=" << button->SizeY
			   << ",frames=" << button->numFrames << ",frame=" << button->cur_frame
			   << ",flags=" << button->flags << ",active=" << button->activeCount
			   << ",count=" << button->curCount << '\n';
		button = (aButton *)button->prev;
		index++;
	}
}

void DumpHudCounters(std::ofstream &stream, const char *kind, iList *counters) {
	if (counters == nullptr) {
		return;
	}
	int index = 0;
	CounterPanel *counter = (CounterPanel *)counters->last;
	while (counter != nullptr && index < 64) {
		stream << kind << "=" << index << ",id=" << counter->ID << ",type=" << counter->type
			   << ",x=" << counter->PosX << ",y=" << counter->PosY << ",sx=" << counter->SizeX
			   << ",sy=" << counter->SizeY << ",maxlen=" << counter->MaxLen
			   << ",value=" << (counter->value_ptr != nullptr ? *counter->value_ptr : -1)
			   << ",last=" << counter->last_value << ",flags=" << counter->flags << '\n';
		counter = (CounterPanel *)counter->prev;
		index++;
	}
}

void DumpHudPanels(std::ofstream &stream) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->infoPanels == nullptr) {
		return;
	}
	int index = 0;
	InfoPanel *panel = (InfoPanel *)vangers::legacy::act_int_dispatcher()->infoPanels->last;
	while (panel != nullptr && index < 32) {
		// Hidden panels keep uninitialized geometry until their mode opens.
		if (panel->SizeX <= 0 || panel->SizeY <= 0) {
			panel = (InfoPanel *)panel->prev;
			index++;
			continue;
		}
		stream << "panel=" << index << ",type=" << panel->type << ",interf=" << panel->interf_type
			   << ",x=" << panel->PosX << ",y=" << panel->PosY << ",sx=" << panel->SizeX
			   << ",sy=" << panel->SizeY << ",maxstr=" << panel->MaxStr
			   << ",rows=" << (panel->items != nullptr ? panel->items->Size : -1)
			   << ",flags=" << panel->flags << '\n';
		const int limit =
			panel->items != nullptr && panel->items->Size >= 0 && panel->items->Size <= 64
				? panel->items->Size
				: 0;
		InfoPanelItem *item = (InfoPanelItem *)panel->items->first;
		int row = 0;
		while (item != nullptr && row < limit) {
			stream << "panel_row=" << index << "," << row << ",text=" << item->ID_ptr
				   << ",font=" << item->font << ",color=" << item->color << '\n';
			item = (InfoPanelItem *)item->next;
			row++;
		}
		panel = (InfoPanel *)panel->prev;
		index++;
	}
}

void HudTestWrite() {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "hud snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	// ActInt draws the HUD into the 2D index buffer; compose it over the
	// cleared world buffer the same way XGR_Screen::blitRgba does.
	InventoryCompositeScreen();
	const std::string base(output);
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/hud.bmp", &error)) {
		std::cerr << "hud snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/hud.raw", &error)) {
		std::cerr << "hud snapshot: " << error << '\n';
		std::exit(1);
	}
	std::ofstream stream(base + "/hud.txt", std::ios::binary);
	if (!stream) {
		std::cerr << "hud snapshot: cannot write dump\n";
		std::exit(1);
	}
	stream << "mode=" << (vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE ? "info" : "other") << '\n';
	stream << "flags=" << vangers::legacy::act_int_dispatcher()->flags << '\n';
	stream << "cur_mode=" << vangers::legacy::act_int_dispatcher()->curMode << '\n';
	stream << "layout=" << (iHudLayoutActive() ? "active" : "inactive") << '\n';
	stream << "ml_source=" << (vangers::ui::SourceMlDatasetsActive() ? "source" : "native") << '\n';
	stream << "ml_parity=" << vangers::ui::SourceMlParityReport() << '\n';
	stream << "prm_source=" << (vangers::ui::SourceActIntParametersActive() ? "source" : "native")
		   << '\n';
	stream << "prm_parity=" << vangers::ui::SourceActIntParametersParityReport() << '\n';
	stream << "menu_source=" << (vangers::ui::SourceActIntMenusActive() ? "source" : "native")
		   << '\n';
	stream << "menu_parity=" << vangers::ui::SourceActIntMenusParityReport() << '\n';
	stream << "bitmap_source="
		   << (vangers::ui::SourceActIntBitmapMenusActive() ? "source" : "native") << '\n';
	stream << "bitmap_parity=" << vangers::ui::SourceActIntBitmapMenusParityReport() << '\n';
	stream << "location_source="
		   << (vangers::ui::SourceActIntLocationsActive() ? "source" : "native") << '\n';
	stream << "location_parity=" << vangers::ui::SourceActIntLocationsParityReport() << '\n';
	stream << "indicator_source="
		   << (vangers::ui::SourceActIntIndicatorsActive() ? "source" : "native") << '\n';
	stream << "indicator_parity=" << vangers::ui::SourceActIntIndicatorsParityReport() << '\n';
	stream << "button_source=" << (vangers::ui::SourceActIntButtonsActive() ? "source" : "native")
		   << '\n';
	stream << "button_parity=" << vangers::ui::SourceActIntButtonsParityReport() << '\n';
	stream << "panel_source=" << (vangers::ui::SourceActIntPanelsActive() ? "source" : "native")
		   << '\n';
	stream << "panel_parity=" << vangers::ui::SourceActIntPanelsParityReport() << '\n';
	stream << "matrix_source=" << (vangers::ui::SourceActIntMatricesActive() ? "source" : "native")
		   << '\n';
	stream << "matrix_parity=" << vangers::ui::SourceActIntMatricesParityReport() << '\n';
	stream << "item_source=" << (vangers::ui::SourceActIntItemsActive() ? "source" : "native")
		   << '\n';
	stream << "item_parity=" << vangers::ui::SourceActIntItemsParityReport() << '\n';
	stream << "world_source=" << (vangers::ui::SourceActIntWorldActive() ? "source" : "native")
		   << '\n';
	stream << "world_parity=" << vangers::ui::SourceActIntWorldParityReport() << '\n';
	stream << "surface_source=" << (vangers::ui::SourceActIntSurfacesActive() ? "source" : "native")
		   << '\n';
	stream << "surface_parity=" << vangers::ui::SourceActIntSurfacesParityReport() << '\n';
	stream << "cur_ibs=" << vangers::legacy::act_int_dispatcher()->curIbsID << '\n';
	if (vangers::legacy::act_int_dispatcher()->curIbs != nullptr) {
		stream << "ibs=x=" << vangers::legacy::act_int_dispatcher()->curIbs->PosX << ",y=" << vangers::legacy::act_int_dispatcher()->curIbs->PosY
			   << ",bsx=" << vangers::legacy::act_int_dispatcher()->curIbs->bSizeX << ",bsy=" << vangers::legacy::act_int_dispatcher()->curIbs->bSizeY
			   << ",sx=" << vangers::legacy::act_int_dispatcher()->curIbs->SizeX << ",sy=" << vangers::legacy::act_int_dispatcher()->curIbs->SizeY << '\n';
	}
	DumpHudIndicators(stream);
	DumpHudMenus(stream, "menu", vangers::legacy::act_int_dispatcher()->menuList);
	DumpHudMenus(stream, "imenu", vangers::legacy::act_int_dispatcher()->i_menuList);
	DumpHudButtons(stream, "int_button", vangers::legacy::act_int_dispatcher()->intButtons);
	DumpHudButtons(stream, "inf_button", vangers::legacy::act_int_dispatcher()->infButtons);
	DumpHudCounters(stream, "int_counter", vangers::legacy::act_int_dispatcher()->intCounters);
	DumpHudCounters(stream, "inf_counter", vangers::legacy::act_int_dispatcher()->infCounters);
	DumpHudPanels(stream);
	if (hud_layout_ui != nullptr && hud_layout_ui->HudActive()) {
		stream << hud_layout_ui->HudMenusForTest();
	}
	stream.flush();
	std::cout << "hud snapshot written" << std::endl;
	std::exit(0);
}

void HudTestBegin() {
	if (!HudTestEnabled() || hud_test_started) {
		return;
	}
	if (++hud_test_wait_frames < 60) {
		return;
	}
	hud_test_started = true;
	hud_test_frames = 0;
}

void HudTestCapture() {
	if (!HudTestEnabled() || !hud_test_started || hud_test_frames < 0) {
		return;
	}
	hud_test_frames++;
	if (hud_test_frames == 16) {
		HudTestWrite();
	}
}

// ---------------------------------------------------------------------------
// World message baseline helper (TEST-13/UI-14).
//
// The AI/world prompt is the native ActInt curPrompt text block. The line
// text/timings already come from ui/panels/world_messages through the live
// bridge. This helper waits for the game surface after the dialog fixture
// leaves the escave, sends a known incoming message and dumps the prompt plus
// the black test backdrop and the 800x600 BMP/raw frame.
// ---------------------------------------------------------------------------

int world_message_test_frames = -1;
int world_message_test_wait_frames = 0;
bool world_message_test_started = false;

bool WorldMessageTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_DIALOG_WORLD") != nullptr;
	return enabled;
}

void WorldMessageTestWrite() {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "world message snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	const std::string base(output);
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/world_message.bmp", &error)) {
		std::cerr << "world message snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/world_message.raw", &error)) {
		std::cerr << "world message snapshot: " << error << '\n';
		std::exit(1);
	}
	std::ofstream stream(base + "/world_message.txt", std::ios::binary);
	if (!stream) {
		std::cerr << "world message snapshot: cannot write dump\n";
		std::exit(1);
	}
	stream << "layout=" << (iWorldMessageLayoutActive() ? "active" : "inactive") << '\n';
	aciPromptData *prompt = vangers::legacy::act_int_dispatcher() != nullptr ? vangers::legacy::act_int_dispatcher()->curPrompt : nullptr;
	if (prompt == nullptr) {
		stream << "prompt=none\n";
	} else {
		stream << "prompt=num=" << prompt->NumStr << ",align=" << prompt->align_type
			   << ",font=" << prompt->fontID << '\n';
		for (int i = 0; i < prompt->NumStr; i++) {
			if (prompt->StrBuf[i] == nullptr) {
				continue;
			}
			stream << "prompt_line=" << i << ",text=" << (const char *)prompt->StrBuf[i]
				   << ",time=" << prompt->TimeBuf[i] << ",color=" << (int)prompt->ColBuf[i] << '\n';
		}
	}
	std::ofstream exit_stream(base + "/dialog_exit.txt", std::ios::binary);
	if (exit_stream) {
		exit_stream << "exit=close\n";
		exit_stream.flush();
	}
	stream.flush();
	std::cout << "world message snapshot written" << std::endl;
	std::exit(0);
}

void WorldMessageTestBegin() {
	if (!WorldMessageTestEnabled() || world_message_test_started) {
		return;
	}
	// The escave-to-surface transition fades the palette in; wait for the same
	// settled surface the pause/inventory baselines use.
	if (++world_message_test_wait_frames < 60) {
		return;
	}
	world_message_test_started = true;
	world_message_test_frames = 0;
}

void WorldMessageTestCapture() {
	if (!WorldMessageTestEnabled() || !world_message_test_started ||
		world_message_test_frames < 0) {
		return;
	}
	world_message_test_frames++;
	aciPromptData *prompt = vangers::legacy::act_int_dispatcher() != nullptr ? vangers::legacy::act_int_dispatcher()->curPrompt : nullptr;
	bool ours = prompt != nullptr && prompt->NumStr == 2 && prompt->StrBuf != nullptr &&
				prompt->StrBuf[0] != nullptr &&
				std::strcmp((const char *)prompt->StrBuf[0], "You have a") == 0;
	if (world_message_test_frames == 2 || !ours) {
		// The exit from the escave can queue a nearby-entrance prompt. Re-assert
		// the known incoming message until it owns the prompt block.
		aiMessageQueue.Send(AI_MESSAGE_INCOMING_MESSAGE, 0, 0xff, 0);
		if (world_message_test_frames == 2) {
			return;
		}
	}
	// The prompt types its text over several redraws. Wait until the fixed
	// message is fully visible so the golden does not depend on frame pacing
	// under parallel test load.
	if (ours && prompt->CurTimer >= 30) {
		WorldMessageTestWrite();
		return;
	}
	if (world_message_test_frames >= 300) {
		std::cerr << "world message snapshot: prompt did not stabilize\n";
		std::exit(1);
	}
}

} // namespace
#endif

int inTRall;

extern int *AVI_index;

int TotalDrawFlag = 1;
int StartMainQuantFlag = 0;

int COMPAS_RIGHT;
constexpr int DEFAULT_COMPAS_RIGHT = 80;
constexpr int HD_COMPAS_RIGHT = 340;

#ifdef _DEMO_
int aciCompleteGameFlag = 0;
#endif

int ShowImageMouseFlag = 0;
int ShowImageKeyFlag = 0;

const char *ErrorVideoMss = "Error video initialization";
const char *AVInotFound = "Error video initialization";
const char *AVInotFoundMSS = "Please ensure that the VANGERS CD-ROM is in the drive!";

const char *nVER = "Patch 4.20";

#include "video/winvideo.h"
sWinVideo winVideo;

void showModal(char *fname, float reelW, float reelH, float screenW, float screenH) {
	bool playing = true;
	//	MSG msg;

	// flipGDISurface();
	// WORK	winVideo.Open(fname);

	float w = reelW * screenW / 800.0f;
	float h = reelH * screenH / 600.0f;

	/*WORK	winVideo.SetWin(XGR_hWnd, (screenW - w) / 2.0f, (screenH - h) / 2.0f, w, h);
		winVideo.SetSize(w, h); */

	//	winVideo.FullScreen(1);		// 1 - FullScreen, 0 - Window

	/*WORK	winVideo.Play();
		winVideo.HideCursor(1);	*/	// 1 - hide cursor, 0 - unhide cursor

	//	winVideo.WaitEnd();

	/*	while (playing) {
			if ( PeekMessage(&msg, 0, 0, 0, PM_REMOVE) ) {
				TranslateMessage( &msg );
				DispatchMessage( &msg );
				if (msg.message == WM_KEYDOWN) {
					playing = false;
				}
			} else {
				if (winVideo.IsComplete()) {
					playing = false;
				}
			}
		}*/

	/*WORK	winVideo.Stop();
		winVideo.Close(); */
}

int xtInitApplication(void) {
#ifdef VANGERS_UI_CONTENT_IR
	return RunUiContentIr(__internal_argc, __internal_argv);
#endif
	XGraphWndID = "VANGERS";
	char *tmp;

#ifdef _DEMO_
	std::cout << "\"" << XGraphWndID
			  << ": One For The Road\" Cover Demo by K-D Lab (SDL Version)\n";
#else
	if (lang() == GERMAN) {
		std::cout << "\"" << XGraphWndID << "\" by K-D Lab (SDL Version)\n";
		std::cout << "Release (DE)\n";
	} else if (lang() == RUSSIAN) {
		std::cout << "\"" << XGraphWndID << "\" by K-D Lab (SDL Version)\n";
		std::cout << "Release (RUS)\n";
	} else {
		std::cout << "\"" << XGraphWndID << ": One For The Road\" by K-D Lab (SDL Version)\n";
		std::cout << "Release (ENG)\n";
	}
#	ifdef BETA_TESTING
	std::cout << nVER << "\n";
#	endif
#endif

	_MEM_STATISTIC_("BEGIN WORK WITH MEMORY -> ");

#ifdef MEMORY_STATISTICS
	memstatInit();
#endif

// zmod
#ifdef _ZMOD_DEBUG_
	ZLog = ZLogOpen();
#endif

	// stalkerg:NEED SEE!!!
	// ComlineAnalyze(__internal_argc,__internal_argv);

	//	ErrH.SetRestore(restore); #not implement
	//	ErrH.SetFlags(XERR_CTRLBRK);

	vangers::legacy::rndval() = 83;
	vangers::legacy::real_rndval() = SDL_GetTicks();

	costab();

	_MEM_STATISTIC_("COS TAB -> ");

	preCALC();

	_MEM_STATISTIC_("PRE CALC -> ");

	ilandPrepare();

	_MEM_STATISTIC_("ILANDPREPARE -> ");

	//	vMapPrepare(mapFName,WorldPrm);

	XStream ffo(roadFNTname, XS_IN);
	void *fo = new char[ffo.size()];
	ffo.read(fo, ffo.size());
	ffo.close();
	sysfont.init(fo);

	// zmod
	XStream zch_ffo(zchatFNTname, XS_IN);
	void *zch_fo = new char[zch_ffo.size()];
	zch_ffo.read(zch_fo, zch_ffo.size());
	zch_ffo.close();
	zchatfont.init(zch_fo);

	palTr = new PaletteTransform;

#ifdef CDCHECK
	int getCDdrives(void);
	int isCDok(int);
	int d = getCDdrives();
	int mask = 1;
	int res = 0;
	for (int ii = 0; ii < 26; ii++, mask <<= 1)
		if (d & mask)
			res += isCDok(ii);
	if (!res)
		ErrH.Abort(AVInotFoundMSS);
#endif

	SetupPath();
	vangers::settings::SettingsManager &user_settings = vangers::settings::settings_manager();
	if (!user_settings.is_loaded()) {
		const vangers::settings::SettingsLoadResult settings_result = user_settings.load();
		vangers::settings::report_settings_diagnostic(settings_result.diagnostic);
	}
	const vangers::settings::VideoSettings &startup_video = user_settings.get().video;

	_MEM_STATISTIC_("FONT -> ");

	emode = ExclusiveLog ? XGR_EXCLUSIVE : 0;
	// emode |= XGR_HICOLOR;
	if (!XGR_FULL_SCREEN)
		XGR_FULL_SCREEN = startup_video.fullscreen;

	actintLowResFlag = 1;
	if (XGR_Init(emode))
		ErrH.Abort(ErrorVideoMss);
	if (startup_video.resolution == vangers::settings::ResolutionMode::Legacy800x600)
		XGR_Obj.set_resolution(800, 600);

	// WORK	sWinVideo::Init();
	//	::ShowCursor(0);

	// WORK	sWinVideo::Done();

	emode = ExclusiveLog ? XGR_EXCLUSIVE : 0;

	/*	switch(videoMode){
			case 0:
				if(XGR_ReInit(640,480,emode)) ErrH.Abort(ErrorVideoMss);
				break;
			case 1:
				if(XGR_ReInit(800,600,emode)) ErrH.Abort(ErrorVideoMss);
				break;
			case 2:
				if(XGR_ReInit(1024,768,emode)) ErrH.Abort(ErrorVideoMss);
				break;
			}


		if(XGR_GetVideoLine(1) - XGR_GetVideoLine(0) != XGR_MAXX)
			ErrH.Abort("Bad maxx",XGR_GetVideoLine(1) - XGR_GetVideoLine(0));
	*/
	XGR_Fill(0);
	LoadingMessage(1);

	_MEM_STATISTIC_("INIT VIDEO -> ");

	InstallSOUND();
	LoadResourceSOUND("resource/sound/effects/", 0);
	SetSoundVolume(256);

	if (XGamepadInit()) {
		std::cout << "Gamepad found\n";
	} else {
		std::cout << "Gamepad not found" << std::endl;
	}

	XSocketInit();
#ifdef _LEGACY_VS_DEBUG
	if (host_name && avaible_servers.talk_to_server(0, host_port, host_name))
		NetInit(avaible_servers.first());
#endif

	_MEM_STATISTIC_("INIT SOUND -> ");

	// Runtime objects init...

	xtCreateRuntimeObjectTable(RTO_MAX_ID);
	if (startup_video.fps == 60) {
		vangers::legacy::rto_game_quant_timer() = 1000 / 60;
		vangers::legacy::game_time_coeff() = 3;
	} else {
		vangers::legacy::rto_game_quant_timer() = 1000 / 20;
		vangers::legacy::game_time_coeff() = 1;
	}
	GameQuantRTO *gqObj = new GameQuantRTO(vangers::legacy::rto_game_quant_timer());
	MainMenuRTO *mmObj = new MainMenuRTO;
	EscaveRTO *eObj = new EscaveRTO;
	EscaveOutRTO *eoObj = new EscaveOutRTO;
	FirstEscaveRTO *fObj = new FirstEscaveRTO;
	FirstEscaveOutRTO *foObj = new FirstEscaveOutRTO;
	PaletteTransformRTO *pObj = new PaletteTransformRTO;
	LoadingRTO1 *lObj1 = new LoadingRTO1;
	LoadingRTO2 *lObj2 = new LoadingRTO2;
	LoadingRTO3 *lObj3 = new LoadingRTO3;
	ShowImageRTO *siObj = new ShowImageRTO;
	ShowAviRTO *saObj = new ShowAviRTO;

	//	  siObj -> SetNumFiles(1);
	//	  siObj -> SetName("resource\\iscreen\\bitmap\\kdlogo.bmp",0);
	//	  siObj -> SetNext(RTO_MAIN_MENU_ID);

	saObj->SetNumFiles(2);
	saObj->SetName("resource/video/intro/logo2.avi", 0);
	saObj->SetName("resource/video/intro/intro.avi", 1);
	saObj->SetNext(RTO_MAIN_MENU_ID);

	xtRegisterRuntimeObject(gqObj);
	xtRegisterRuntimeObject(mmObj);
	xtRegisterRuntimeObject(eObj);
	xtRegisterRuntimeObject(eoObj);
	xtRegisterRuntimeObject(fObj);
	xtRegisterRuntimeObject(foObj);
	xtRegisterRuntimeObject(pObj);
	xtRegisterRuntimeObject(lObj1);
	xtRegisterRuntimeObject(lObj2);
	xtRegisterRuntimeObject(lObj3);
	xtRegisterRuntimeObject(siObj);
	xtRegisterRuntimeObject(saObj);

	vangers::legacy::rndval() = SDL_GetTicks();

	_MEM_STATISTIC_("AFTER FIRST INIT -> ");

#ifdef CDCHECK
	mask = 1;
	res = 0;
	for (ii = 0; ii < 26; ii++, mask <<= 1)
		if (d & mask)
			res += isCDok(ii);
	if (!res)
		ErrH.Abort(AVInotFoundMSS);
#endif

	if (!setTimerLog) {
		GameQuantRTO *p = (GameQuantRTO *)xtGetRuntimeObject(RTO_GAME_QUANT_ID);
		p->SetTimer(0);
	}
	// STEAM
#ifdef _STEAM_API_
	if (SteamAPI_RestartAppIfNecessary(k_uAppIdInvalid)) {
		// if Steam is not running or the game wasn't started through Steam,
		// SteamAPI_RestartAppIfNecessary starts the local Steam client and also launches this game
		// again.

		// Once you get a public Steam AppID assigned for this game, you need to replace
		// k_uAppIdInvalid with it and removed steam_appid.txt from the game depot.

		SDL_Quit();
	}

	// Init Steam CEG
	if (!Steamworks_InitCEGLibrary()) {
		std::cout << "Steamworks_InitCEGLibrary() failed" << std::endl;
		std::cout
			<< "Fatal Error, Steam must be running to play this game (InitDrmLibrary() failed)."
			<< std::endl;
		SDL_Quit();
	}

	// Initialize SteamAPI, if this fails we bail out since we depend on Steam for lots of stuff.
	// You don't necessarily have to though if you write your code to check whether all the Steam
	// interfaces are NULL before using them and provide alternate paths when they are unavailable.
	//
	// This will also load the in-game steam overlay dll into your process.  That dll is normally
	// injected by steam when it launches games, but by calling this you cause it to always load,
	// even when not launched via steam.
	if (!SteamAPI_Init()) {
		std::cout << "SteamAPI_Init() failed" << std::endl;
		std::cout
			<< "Fatal Error, Steam must be running to play this game (SteamAPI_Init() failed)."
			<< std::endl;
		SDL_Quit();
	}

	// set our debug handler
	// SteamClient()->SetWarningMessageHook( &SteamAPIDebugTextHook );

	// Tell Steam where it's overlay should show notification dialogs, this can be top right, top
	// left, bottom right, bottom left. The default position is the bottom left if you don't call
	// this. Generally you should use the default and not call this as users will be most
	// comfortable with the default position.  The API is provided in case the bottom right creates
	// a serious conflict with important UI in your game.
	SteamUtils()->SetOverlayNotificationPosition(k_EPositionTopRight);
#endif
#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
	std::cout << "Set locale. ";
	char *res = setlocale(LC_NUMERIC, "POSIX");
	std::cout << "Result:" << res << std::endl;
#endif
#ifdef SHOW_LOGOS
	if (!SkipIntro)
		return RTO_SHOW_AVI_ID;
#endif
	return RTO_MAIN_MENU_ID;
}

extern int activeWTRACK;

void MainMenuRTO::Init(int id) {
	XGR_Obj.set_is_scaled_renderer(true);
	vangers::legacy::dead() = 0;
#ifdef VANGERS_SCRIPTING
	// Load gameplay modules/mods and install the live decision hooks before the
	// menu asks Lua for its exit decision.
	uvsLiveScriptingStart();
#endif
	//	activeWTRACK = 0;
	_MEM_STATISTIC_("BEFORE MAIN MENU INIT -> ");
#ifdef ISCREEN
	if (!(flags & RTO_INIT_FLAG)) {
		LoadingMessage(1);
		iInit();
		_MEM_STATISTIC_("AFTER MAIN iINIT INIT -> ");

		palTr->set(NULL, iscrPal, 0, 255, &vangers::legacy::quit());
		palTr->quant();

		iQuantFirst();
		iQuantPrepare();
#	ifdef VANGERS_SCRIPTING
		if (const char *test_page = UiTestPageName()) {
			iScreen *target = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(test_page);
			if (target == nullptr) {
				std::cerr << "UI page test: unknown native screen: " << test_page << '\n';
				std::exit(1);
			}
			iKeyClear();
			vangers::legacy::iscreen_dispatcher()->curScr = target;
			vangers::legacy::screen_offs() = target->ScreenOffs;
			vangers::legacy::screen_offs_delta() = 0;
			// Normal navigation calls show_screen(), which prepares the target
			// before the first frame. Without it every object stays at the
			// hidden scale the dispatcher assigned to non-current screens, so
			// the golden would not exercise the real selected/engraved rows.
			target->prepare();
			target->getfon();
			// TEST-13 network-list fixture: seed the Internet list with
			// deterministic names so the page harness exercises the live row
			// text instead of only the source placeholders.
			if (std::getenv("VANGERS_UI_TEST_RESULTS") != nullptr &&
				(std::string_view(test_page) == "MultiGame Results screen" ||
					std::string_view(test_page) == "MultiGame Results screen 2")) {
				extern void iPrepareTestResults(void);
				iPrepareTestResults();
				target->prepare();
				target->getfon();
			}
			if (std::getenv("VANGERS_UI_TEST_SERVERS") != nullptr &&
				std::string_view(test_page) == "iSearch server screen") {
				avaible_servers.delete_all();
				for (int index = 0; index < 5; ++index) {
					char name[64];
					snprintf(name, sizeof(name), "Fixture Server %d", index + 1);
					avaible_servers.insert(new ServerFindChain(0, 2197, nullptr, 1, name));
				}
				extern ServerFindChain *iFirstServerPtr;
				extern void iInitServersList();
				iFirstServerPtr = avaible_servers.first();
				iInitServersList();
				target->prepare();
				target->getfon();
			}
		}
#	endif
		_MEM_STATISTIC_("AFTER IQUANTFIRST INIT -> ");

		// XGR_Flush(0,0,I_RES_X,I_RES_Y);

		SetFlag(RTO_INIT_FLAG);
		rtoSetNextID(RTO_PALETTE_TRANSFORM_ID, RTO_MAIN_MENU_ID);
		//		  rtoSetNextID(RTO_ESCAVE_INGATE_ID,RTO_FIRST_ESCAVE_ID);
	} else {
		iKeyClear();
		XGR_MouseShow();
	}
#else
	aLoadFonts32();
#endif
	// initialize proper FPS setting here, cuz earlier stored settings not available
	// and initially wrong config value could be set
	if (iGetOptionValue(iFPS_60)) {
		vangers::legacy::rto_game_quant_timer() = 1000 / 60;
		vangers::legacy::game_time_coeff() = 3;
	}
	GameQuantRTO *p = (GameQuantRTO *)xtGetRuntimeObject(RTO_GAME_QUANT_ID);
	p->SetTimer(vangers::legacy::rto_game_quant_timer());

	XGR_Obj.set_fullscreen(iGetOptionValue(iFULLSCREEN));
	iSetResolution(iGetOptionValue(iSCREEN_RESOLUTION));
#ifdef VANGERS_SCRIPTING
	const char *test_page = UiTestPageName();
	layout_ui.reset();
	if (results_layout_ui) {
		results_layout_ui->Stop();
	}
	StopNativeMapLayoutUIs();
	// A completed multiplayer game enters this RTO with the results screen
	// already current. That page has its own binding; starting the main-menu
	// layout here would paint the menu over the native results frame.
	if (test_page == nullptr && uvsLiveUiRendererEnabled() && CurrentResultsScreen() == nullptr) {
		layout_ui = std::make_unique<vangers::ui::LayoutUiRenderer>();
		vangers::legacy::layout_escave_input_hook() = LayoutEscaveInputHook;
		std::string ui_error;
		if (!layout_ui->Start(&ui_error)) {
			std::cerr << "layout UI disabled: " << ui_error << '\n';
			layout_ui.reset();
		}
	}
	{
		vangers::ui::UiTestHarness harness;
		if (test_page == nullptr && harness.Enabled()) {
			if (!layout_ui) {
				std::cerr << "UI test requires scripting and a working layout UI "
							 "(check --scripting=off/--ui-renderer=off)\n";
				std::exit(1);
			}
#	ifdef ISCREEN
			// The harness runs before the palette-transform RTO; apply the
			// menu palette now so screenshots are not captured mid-fade.
			if (iscrPal != nullptr) {
				XGR_SetPal(iscrPal, 0, 255);
			}
#	endif
			std::string test_error;
			if (!harness.Run(*layout_ui, &test_error)) {
				std::cerr << "UI test failed: " << test_error << '\n';
				std::exit(1);
			}
			// Diagnostic hook: keep the normal game loop running after a
			// scripted menu action (for example loading a save) instead of
			// exiting with the harness.
			if (std::getenv("VANGERS_UI_TEST_KEEP_RUNNING") == nullptr) {
				std::exit(0);
			}
		}
	}
#endif
	_MEM_STATISTIC_("AFTER MAIN MENU INIT -> ");
}

int MainMenuRTO::Quant(void) {
#ifdef ISCREEN
	int code;
	char *pal;
	// znfo next line was commented in zmod
	//	ShowImageRTO* p;

	MainMenuSoundQuant();
#	ifdef VANGERS_SCRIPTING
	TickResultsLayoutUI();
	TickIdentificationLayoutUI();
	TickNativeMapLayoutUIs();
	{
		static bool page_test_ran = false;
		if (!page_test_ran) {
			if (const char *test_page = UiTestPageName()) {
				vangers::ui::LayoutUiRenderer *renderer = NativePageRendererFor(test_page);
				if (renderer != nullptr && renderer->EscaveActive()) {
					vangers::ui::UiTestHarness harness;
					if (harness.Enabled()) {
						page_test_ran = true;
						std::string test_error;
						if (!harness.Run(*renderer, &test_error)) {
							std::cerr << "UI page test failed: " << test_error << '\n';
							std::exit(1);
						}
						if (std::getenv("VANGERS_UI_TEST_KEEP_RUNNING") == nullptr) {
							std::exit(0);
						}
					}
				}
			}
		}
	}
	if (layout_ui && layout_ui->Active() && results_layout_ui &&
		results_layout_ui->ResultsActive()) {
		// The results screen is current: the legacy iscreen draws and handles
		// it, so the main-menu layout must hand over instead of overlaying it.
		layout_ui->Stop();
	}
#	endif
	if (flags & RTO_QUANT_FLAG) {
#	ifdef VANGERS_SCRIPTING
		// Returning from a legacy sub-screen: the main screen is current again,
		// so hand the menu back to the Lua/TOML layout. Wait for the page slide
		// to finish first; the network pages live at the 800 offset and jumping
		// to the layout mid-slide would snap the transition.
		if (layout_ui && !layout_ui->Active() && vangers::legacy::iscreen_dispatcher() != nullptr &&
			vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs == vangers::legacy::screen_offs() && vangers::legacy::iscreen_dispatcher()->ActiveEv == nullptr) {
			iScreen *main_screen = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Main Screen");
			if (main_screen != nullptr && vangers::legacy::iscreen_dispatcher()->curScr == main_screen) {
				std::string ui_error;
				if (!layout_ui->Start(&ui_error)) {
					std::cerr << "layout UI disabled: " << ui_error << '\n';
					layout_ui.reset();
				}
			}
		}
		if (layout_ui && layout_ui->Active()) {
			std::string command;
			if (!layout_ui->Quant(&command)) {
				return 0;
			}
			if (command.rfind("legacy:", 0) == 0) {
				const std::string screen_name = command.substr(7);
				iScreen *target = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(screen_name.c_str());
				if (target != nullptr) {
					iKeyClear();
					vangers::legacy::iscreen_dispatcher()->move2screen(target, 10);
					layout_ui->Stop();
					return 0;
				}
			}
			const bool quit = command == "quit";
			if (vangers::core::PlanMainMenuExit(quit) == vangers::core::MainMenuAction::Quit) {
				pal = new char[768];
				i_slake_pal((unsigned char *)pal, 32);
				delete[] pal;

				aciPrepareEndImage();
				return RTO_SHOW_IMAGE_ID;
			}
#		ifdef ACTINT
			aciLoadLog = command == "load" ? 1 : 0;
#		endif
			if (command == "load") {
				iSlotNumber = layout_ui->LoadSlot();
			}
			XGR_MouseHide();
			rtoSetNextID(RTO_LOADING1_ID, RTO_FIRST_ESCAVE_ID);
			return RTO_LOADING1_ID;
		}
#	endif
		code = iQuantSecond();
		if (code) {
			if (vangers::core::PlanMainMenuExit(!iScrExitCode) ==
				vangers::core::MainMenuAction::Quit) {
				pal = new char[768];
				i_slake_pal((unsigned char *)pal, 32);
				delete[] pal;

				aciPrepareEndImage();
				return RTO_SHOW_IMAGE_ID;
			}
			rtoSetNextID(RTO_LOADING1_ID, RTO_FIRST_ESCAVE_ID);
			return RTO_LOADING1_ID;
		}
		// XGR_Flip();
		return 0;
	} else {
		SetFlag(RTO_QUANT_FLAG);
		return RTO_PALETTE_TRANSFORM_ID;
	}

#else
	return RTO_LOADING1_ID;
#endif
}

void MainMenuRTO::Finit(void) {
	XGR_Obj.set_is_scaled_renderer(false);
#ifdef VANGERS_SCRIPTING
	if (layout_ui) {
		layout_ui->Stop();
		layout_ui.reset();
	}
	if (results_layout_ui) {
		results_layout_ui->Stop();
		results_layout_ui.reset();
	}
	if (identification_layout_ui) {
		identification_layout_ui->Stop();
		identification_layout_ui.reset();
	}
	StopNativeMapLayoutUIs();
#endif
#ifdef ISCREEN

	if (flags & RTO_FINIT_FLAG) {
		// actintLowResFlag = !iGetOptionValue(iSCREEN_RESOLUTION);
		actintLowResFlag = 0;
		vangers::legacy::sound_volume_panning() = !iGetOptionValue(iPANNING_ON);
		aciGroundPressingEnabled = iGetOptionValue(iDESTR_MODE);
		vangers::legacy::engine_noise() = !iGetOptionValue(iMECH_SOUND);
		vangers::legacy::background_sound() = !iGetOptionValue(iBACK_SOUND);
		iFinitQuant();
		ClearFlag(RTO_ALL_FLAGS);

	} else
		SetFlag(RTO_FINIT_FLAG);
	XGR_MouseHide();
#endif
	_MEM_STATISTIC_("AFTER MAIN MENU FINIT -> ");
}

void LoadingRTO1::Init(int id) {
	RAM16 = 0; // iGetOptionValue(iDETAIL_SETTING);
	if (!vangers::legacy::mute_log() && vangers::legacy::effect_in_use_priory()) {
		if (!iGetOptionValue(iSOUND_ON)) {
			SetSoundVolume(
				iGetOptionValue(iSOUND_VOLUME_CUR) * 256 / iGetOptionValue(iSOUND_VOLUME_MAX)
			);
		} else {
			vangers::legacy::mute_log() = 1;
			vangers::legacy::effect_in_use_priory() = vangers::legacy::effect_in_use() = 0;
		}
	}

	if (!(flags & RTO_INIT_FLAG)) {
		uniVangPrepare();
		uvsCreateItem_in_Crypt();
	}

#ifdef ACTINT
#	ifndef ISCREEN
	aKeyInit();
#	endif
	aInit();
#endif

#ifdef ACTINT
	if (XGR_Obj.get_screen_scale_x() == 1) {
		vangers::legacy::xside() = vangers::legacy::act_int_dispatcher()->curIbs->SideX;
		vangers::legacy::yside() = vangers::legacy::act_int_dispatcher()->curIbs->SideY;
	} else {
		vangers::legacy::xside() = XGR_MAXX / 2;
		vangers::legacy::yside() = XGR_MAXY / 2;
	}
	vangers::legacy::xsize() = 2 * vangers::legacy::xside();
	vangers::legacy::ysize() = 2 * vangers::legacy::yside();
#else
	vangers::legacy::xside() = (XGR_MAXX) / 2 - 4;
	vangers::legacy::yside() = (XGR_MAXY) / 2 - 4;
	vangers::legacy::xsize() = 2 * vangers::legacy::xside();
	vangers::legacy::ysize() = 2 * vangers::legacy::yside();
#endif

	set_key_handlers(&KeyCenter, NULL);

	graph3d_init();

	GeneralSystemInit();

	//	palTr -> set(iscrPal,palbufInt,0,255,&Quit);
	palTr->set(iscrPal, NULL, 0, 255, &vangers::legacy::quit());

	vangers::legacy::quit() = 1;
	while (vangers::legacy::quit()) {
		palTr->quant();
		SDL_Delay(10);
	}
	LoadingMessage(1);
	diagenPrepare();
	_MEM_STATISTIC_("AFTER LOADING RTO1 INIT -> ");
}

int LoadingRTO1::Quant(void) {
	// XGR_Flip();
	if (!(flags & RTO_QUANT_FLAG)) {
		SetFlag(RTO_QUANT_FLAG);
		return 0;
	}
#ifdef ISCREEN
	return NextID;
#else
	return RTO_LOADING2_ID;
#endif
}

void LoadingRTO1::Finit(void) {
	ClearFlag(RTO_ALL_FLAGS);
	_MEM_STATISTIC_("AFTER LOADING RTO1 FINIT -> ");
}

void EscaveOutRTO::Init(int id) {
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	XGR_Obj.set_is_scaled_renderer(true);
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
#ifdef ISCREEN
	iOutEscaveInit();
#endif
	_MEM_STATISTIC_("AFTER ESCAVE INIT -> ");
}

int EscaveOutRTO::Quant(void) {
#ifdef ISCREEN
	int val = iOutEscaveQuant();
	if (val) {
		if (vangers::legacy::abort_game_flag()) {
			vangers::legacy::abort_game_mode() = 2;
			return RTO_LOADING3_ID;
		} else
			return NextID;
	}
	// XGR_Flip();
	return 0;
#else
	return NextID;
#endif
}

void EscaveOutRTO::Finit(void) {
	XGR_Obj.set_is_scaled_renderer(false);
#ifdef ISCREEN
	iOutEscaveFinit();
	aci_LocationQuantFinit();
	if (!vangers::legacy::abort_game_flag())
		uvsCloseQuant();
#endif
	_MEM_STATISTIC_("AFTER ESCAVE FINIT -> ");
}

void FirstEscaveOutRTO::Init(int id) {
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	XGR_Obj.set_is_scaled_renderer(true);
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
#ifdef ISCREEN
#	ifndef _ACI_SKIP_SHOP_
	iOutEscaveInit();
#	endif
#endif
	_MEM_STATISTIC_("AFTER FIRST ESCZVE INIT -> ");
}

int FirstEscaveOutRTO::Quant(void) {
#ifdef ISCREEN
	int val;
#	ifndef _ACI_SKIP_SHOP_
	val = iOutEscaveQuant();
#	else
	val = 1;
#	endif
	if (val) {
		if (vangers::legacy::abort_game_flag()) {
			vangers::legacy::abort_game_mode() = 0;
			return RTO_LOADING3_ID;
		} else
			return NextID;
	}
	// XGR_Flip();
	return 0;
#else
	return NextID;
#endif
}

void FirstEscaveOutRTO::Finit(void) {
	XGR_Obj.set_is_scaled_renderer(false);
#ifdef ISCREEN
#	ifndef _ACI_SKIP_SHOP_
	iOutEscaveFinit();
	aci_LocationQuantFinit();
#	endif
#endif
	_MEM_STATISTIC_("AFTER FIRST ESCAVE FINIT -> ");
}

void LoadingRTO2::Init(int id) {
#ifdef ISCREEN
	FinishFirstShopPrepare(aciLoadLog);
	aciLoadLog = 0;
	i_change_res();
	LoadingMessage(1);
#endif

#ifdef _LEGACY_VS_DEBUG
	StandScreenPrepare();
#endif
	_MEM_STATISTIC_("\nBEFORE VMAP  -> ");
	vMapPrepare(mapFName, vangers::legacy::current_world());
	vMapInit();
	_MEM_STATISTIC_("AFTER VMAP  -> ");

	LoadResourceSOUND(GetTargetName("sound/"), 0);
	_MEM_STATISTIC_("AFTER SOUND  -> ");

	_MEM_STATISTIC_("AFTER LOAD PARAM  -> ");
	MLload();
	_MEM_STATISTIC_("AFTER ML LOAD  -> ");
	PrepareLight();
	_MEM_STATISTIC_("AFTER PREPARE LIGHT  -> ");
	vangers::legacy::effect_dispatcher().CalcWave();

	dastCreateResource("resource/bml/mole.bml");
	_MEM_STATISTIC_("AFTER DAST  -> ");
	//	dastCreateResourceSign("resource\\bml\\sign.fnt");

	GeneralTableInit();
	_MEM_STATISTIC_("AFTER TABLE GENERAL  -> ");
	GeneralTableOpen();
	_MEM_STATISTIC_("AFTER TABLE OPEN  -> ");

#ifdef ACTINT
	if (XGR_Obj.get_screen_scale_x() == 1) {
		curGMap = new iGameMap(vangers::legacy::act_int_dispatcher()->curIbs->CenterX, vangers::legacy::act_int_dispatcher()->curIbs->CenterY, vangers::legacy::xside(), vangers::legacy::yside());
		COMPAS_RIGHT = DEFAULT_COMPAS_RIGHT;
	} else {
		curGMap = new iGameMap(XGR_MAXX / 2, XGR_MAXY / 2, XGR_MAXX / 2, XGR_MAXY / 2);
		COMPAS_RIGHT = HD_COMPAS_RIGHT;
	}
#else
	curGMap = new iGameMap(XGR_MAXX / 2, XGR_MAXY / 2, vangers::legacy::xside(), vangers::legacy::yside());
#endif
	vangers::legacy::redraw() = 1;

	_MEM_STATISTIC_("AFTER curGMap  -> ");
	loadingStatus = 0;

	vMap->quant();

	uvsAddStationaryObjs();

	uvsRestoreVanger();

#ifndef NEW_TNT
	RestoreBarell();
#endif
	gameQuant();
	gameQuant();
	StartMainQuantFlag = 1;
	gameQuant();
#ifndef NEW_TNT
	RestoreFlagBarell();
#endif

#ifdef ISCREEN
	palTr->set(NULL, vangers::legacy::palbuf_org(), 0, 255);
#else
	XGR_SetPal(vangers::legacy::palbuf_org(), 0, 255);
#endif

#ifdef _ACI_SKIP_SHOP_
	XGR_SetPal(vangers::legacy::palbuf(), 0, 255);
#endif

	if (vangers::legacy::os_id() == 1)
		vMap->lockMem();
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
	_MEM_STATISTIC_("AFTER LOADING RTO2 INIT -> ");
}

void FirstEscaveRTO::Init(int id) {
	XGR_Obj.set_is_scaled_renderer(true);
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
	_MEM_STATISTIC_("\nBEFORE FIRST ESCAVE RTO INIT -> ");
#ifdef ISCREEN
	vangers::legacy::current_world() = 0;
	if (aciLoadLog) {
		aciLoadData();
		_MEM_STATISTIC_("AFTER ACILOADDATA INIT -> ");
	}
	FirstShopPrepare(aciLoadLog);
	_MEM_STATISTIC_("AFTER FIRSTSHOP PREPARE INIT -> ");
#	ifndef _ACI_SKIP_SHOP_
	aci_LocationQuantPrepare();
	_MEM_STATISTIC_("AFTER LOADQUANT PREPARE INIT -> ");
	aciShowLocation();
	aciResetDialogOverlay();
	_MEM_STATISTIC_("AFTER SHOWLOCATION INIT -> ");
#	else
	aciPrepareMenus();
	_MEM_STATISTIC_("AFTER PREPARE MENU INIT -> ");
#	endif
#endif
	_MEM_STATISTIC_("AFTER FIRST ESCAVE RTO INIT -> ");
}

int LoadingRTO2::Quant(void) {
	// XGR_Flip();
	if (!(flags & RTO_QUANT_FLAG)) {
		SetFlag(RTO_QUANT_FLAG);
		return 0;
	}
#ifdef ISCREEN
	return NextID;
#else
	return RTO_GAME_QUANT_ID;
#endif
}

void LoadingRTO2::Finit(void) {
	ClearFlag(RTO_ALL_FLAGS);
	_MEM_STATISTIC_("AFRET LOADING RTO2 FINIT -> ");
}

int FirstEscaveRTO::Quant(void) {
	// std::cout<<"FirstEscaveRTO::Quant"<<std::endl;

#ifdef ISCREEN
	int code;
#	ifndef _ACI_SKIP_SHOP_
	code = iQuantSecond();
#	else
	code = 1;
#	endif
	if (code) {
		if (!iScrExitCode) {
#	ifdef VANGERS_SCRIPTING
			StopEscaveLayoutUI();
#	endif
			return RTO_SHOW_IMAGE_ID;
		}

		rtoSetNextID(RTO_FIRST_ESCAVE_OUT_ID, RTO_LOADING2_ID);
		rtoSetNextID(RTO_LOADING2_ID, RTO_GAME_QUANT_ID);
		return RTO_FIRST_ESCAVE_OUT_ID;
	}
#	ifdef VANGERS_SCRIPTING
	TickEscaveLayoutUI();
#	endif
	// XGR_Flip();
	return 0;
#else
	return RTO_GAME_QUANT_ID;
#endif
}

void FirstEscaveRTO::Finit(void) {
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
	XGR_Obj.set_is_scaled_renderer(false);
	if (flags & RTO_FINIT_FLAG) {
		ClearFlag(RTO_ALL_FLAGS);
	} else {
		SetFlag(RTO_FINIT_FLAG);
	}
	_MEM_STATISTIC_("AFTER FIRST ESCAVE FINIT -> ");
}

void GameQuantRTO::Init(int id) {
	vMap->lockHeap();
	_MEM_STATISTIC_("AFTER GAME QUANT INIT -> ");
}

void GameQuantRTO::Finit() {
	XGR_Obj.clear_2d_surface();
#ifdef VANGERS_SCRIPTING
	if (world_message_layout_ui != nullptr) {
		world_message_layout_ui->Stop();
	}
	if (hud_layout_ui != nullptr) {
		hud_layout_ui->Stop();
	}
#endif
}

int GameQuantRTO::Quant(void) {
	int ret = 0;
#ifdef VANGERS_SCRIPTING
	if (vangers::legacy::pause() <= 1) {
		if (game_pause_layout_active) {
			iStopPauseLayoutUI();
			game_pause_layout_active = false;
		}
		game_pause_layout_tried = false;
		game_pause_test_cleared = false;
		game_pause_test_frames = -1;
	}
	GamePauseTestBegin();
	InventoryTestBegin();
	HudTestBegin();
	WorldMessageTestBegin();
#endif
	if (vangers::legacy::pause() <= 1 || vangers::legacy::network_on()) {
		if (vangers::legacy::pause())
			vangers::legacy::pause()++;

		gameQuant();
#ifdef VANGERS_SCRIPTING
		TickHudLayoutUI();
		TickWorldMessageLayoutUI();
		HudTestCapture();
		WorldMessageTestCapture();
		InventoryTestCapture();
#endif
#ifdef VANGERS_SCRIPTING
		uvsLiveScriptingTick(static_cast<std::uint64_t>(frame));
#endif
		// Network play keeps simulating while paused, so the deep-pause branch
		// below never runs. Quant the interactive layout pause as an overlay
		// instead of leaving the native ACS screen as the only UI.
#ifdef VANGERS_SCRIPTING
		if (vangers::legacy::pause() > 1 && vangers::legacy::network_on()) {
			if (game_pause_layout_active) {
				const int command = iQuantPauseLayoutUI();
				if (command != 0) {
					iStopPauseLayoutUI();
					game_pause_layout_active = false;
					if (command == 2) {
						acsHandleExtEvent(ACS_GLOBAL_EXIT);
					}
					acsClosePauseScreen();
					vangers::legacy::pause() = 0;
				}
			} else if (!game_pause_layout_tried) {
				// The first native ACS frame is drawn by text_redraw. Take
				// over on the next quant so network pause uses the layout
				// renderer while the world keeps running.
				game_pause_layout_tried = true;
				if (iStartPauseLayoutUI()) {
					game_pause_layout_active = true;
				}
			}
		}
#endif
		//		DBGCHECK
		frame++;
		if (++fps_frame == vangers::legacy::rto_game_quant_timer()) {
			sprintf(
				fps_string,
				"%.1f",
				(double)(vangers::legacy::rto_game_quant_timer()) / (SDL_GetTicks() - fps_start) * 1000
			);
#ifdef _LEGACY_VS_DEBUG
			network_analysis(network_analysis_buffer, 0);
#else
			if (curGMap->prmFlag & PRM_FPS && vangers::legacy::network_on())
				short_network_analysis(network_analysis_buffer);
#endif
			fps_frame = 0;
			fps_start = SDL_GetTicks();
		}
		if (vangers::legacy::redraw()) {
			XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
			vangers::legacy::redraw() = 0;
			frame = 0;
			_Timer_ = SDL_GetTicks();
			fps_start = SDL_GetTicks();
		}
		//		if(!PalIterLock && !palTr -> quant()) pal_iter();
		if (!PalIterLock)
			vangers::legacy::pal_constructor().Quant();
		if (vSoundOFF) {
			vSoundOFF = 0;
			EffectsOff();
		}
		if (vSoundON) {
			vSoundON = 0;
			EffectsOn();
		}
	} else {
#ifdef VANGERS_SCRIPTING
		if (GamePauseTestEnabled() && !game_pause_test_cleared) {
			// The world behind the 640x480 pause panel is animated. A test
			// baseline needs a deterministic surrounding buffer.
			XGR_Obj.set_default_render_buffer();
			XGR_Obj.fill(0);
			XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
			XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
			game_pause_test_cleared = true;
			game_pause_test_frames = 0;
		}
		if (game_pause_layout_active) {
			const int command = iQuantPauseLayoutUI();
			if (command != 0) {
				iStopPauseLayoutUI();
				game_pause_layout_active = false;
				if (command == 2) {
					acsHandleExtEvent(ACS_GLOBAL_EXIT);
				}
				acsClosePauseScreen();
				vangers::legacy::pause() = 0;
				if (GamePauseTestEnabled()) {
					const char *exit_mode = std::getenv("VANGERS_UI_TEST_PAUSE_EXIT");
					GamePauseTestExit(
						exit_mode != nullptr && std::strcmp(exit_mode, "abort") == 0 ? "abort"
																					 : "resume"
					);
				}
				ret = vangers::legacy::game_quant_return_value();
				vangers::legacy::game_quant_return_value() = 0;
				return ret;
			}
			GamePauseTestCapture();
			ret = vangers::legacy::game_quant_return_value();
			vangers::legacy::game_quant_return_value() = 0;
			return ret;
		}
#endif
		if (vangers::legacy::game_quant_return_value() || acsQuant()) {
			vangers::legacy::pause() = 0;
		}
#ifdef VANGERS_SCRIPTING
		else if (!game_pause_layout_tried) {
			// The source-built ACS screen owns the object graph, but its
			// runtime state/events come from the compiled resource. Route the
			// live pause through the layout renderer, as the escave pause
			// already does, and keep the native screen as the fallback.
			game_pause_layout_tried = true;
			if (iStartPauseLayoutUI()) {
				game_pause_layout_active = true;
			}
		}
#endif
	}

	ret = vangers::legacy::game_quant_return_value();
	vangers::legacy::game_quant_return_value() = 0;
	// XGR_Flip();
	return ret;
}

bool NetworkPauseLayoutActive() {
	return game_pause_layout_active;
}

void EscaveRTO::Init(int id) {
	XGR_Obj.set_is_scaled_renderer(true);
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
#ifdef ISCREEN
	uvsPrepareQuant();
	aci_LocationQuantPrepare();
	aciShowLocation();
	aciResetDialogOverlay();
#endif
	_MEM_STATISTIC_("AFTER ESCAVE RTO INIT -> ");
}

int EscaveRTO::Quant(void) {
#ifdef ISCREEN

	if (iQuantSecond()) {
		if (!iScrExitCode) {
#	ifdef VANGERS_SCRIPTING
			StopEscaveLayoutUI();
#	endif
			return RTO_SHOW_IMAGE_ID;
		}

		rtoSetNextID(RTO_ESCAVE_OUT_ID, RTO_GAME_QUANT_ID);
		return RTO_ESCAVE_OUT_ID;
	}
#	ifdef VANGERS_SCRIPTING
	TickEscaveLayoutUI();
#	endif
	// XGR_Flip();
	return 0;
#else
	return RTO_GAME_QUANT_ID;
#endif
}

void EscaveRTO::Finit(void) {
#ifdef VANGERS_SCRIPTING
	StopEscaveLayoutUI();
#endif
	XGR_Obj.set_is_scaled_renderer(false);
#ifdef ISCREEN
	if (flags & RTO_FINIT_FLAG) {
		ClearFlag(RTO_ALL_FLAGS);
	} else {
		SetFlag(RTO_FINIT_FLAG);
	}
#endif
	_MEM_STATISTIC_("AFTER ESCAVE RTO FINIT -> ");
#ifdef CDCHECK
	int mask = 1;
	int res = 0;
	int getCDdrives(void);
	int isCDok(int);
	int d = getCDdrives();
	for (int ii = 0; ii < 26; ii++, mask <<= 1)
		if (d & mask)
			res += isCDok(ii);
	if (!res)
		ErrH.Abort(AVInotFoundMSS);
#endif
}

void PaletteTransformRTO::Init(int) {
	XGR_Obj.set_is_scaled_renderer(true);
}

void PaletteTransformRTO::Finit() {
	XGR_Obj.set_is_scaled_renderer(false);
}

int PaletteTransformRTO::Quant(void) {
	int val = palTr->quant();
	if (!val)
		return NextID;
	// XGR_Flip();
	return 0;
}

void LoadingRTO3::Init(int id) {
	flush_camera_zoom_setting();
	ShowImageRTO *p = (ShowImageRTO *)xtGetRuntimeObject(RTO_SHOW_IMAGE_ID);
	p->SetNumFiles(1);

	StopCDTRACK();

#ifdef MEMORY_STATISTICS
	memStart = 0;
#endif

#ifdef ACTINT
	XGR_MouseHide();
	if (!vangers::legacy::act_int_log()) {
		palTr->set(vangers::legacy::palbuf(), NULL, 0, 255, &vangers::legacy::quit());
		vangers::legacy::quit() = 1;
		Uint64 cnt = CLOCK();
		while (vangers::legacy::quit()) {
			if (CLOCK() != cnt) {
				palTr->quant();
				cnt = CLOCK();
				xtClearMessageQueue();
			}
		}
	}
#endif

	aciFreeUVS();
	FreeAll(vangers::legacy::abort_game_mode());
	vangers::legacy::abort_game_mode() = 1;
	LocalEffectFree();
	vangers::legacy::abort_game_flag() = 0;
#ifdef ACTINT

	aciFreeAll();
#endif

	SetNext(RTO_SHOW_IMAGE_ID);
	rtoSetNextID(RTO_SHOW_IMAGE_ID, RTO_MAIN_MENU_ID);

	vangers::legacy::game_over_trigger() = vangers::legacy::game_over_id();
	aciInitEndGame(vangers::legacy::game_over_id());
}

int LoadingRTO3::Quant(void) {
	return NextID;
}

void LoadingRTO3::Finit(void) {
	EffectsOff();

	/*TODO stalkerg
	if(XGR_MAXX != 800){
		if(XGR_ReInit(800,600,emode)) ErrH.Abort(ErrorVideoMss);
	}*/
}

void xtDoneApplication(void) {
	restore();
}

void restore(void) {
	flush_camera_zoom_setting();
	KDWIN::destroy_server();
	vangers::legacy::main_socket().close();
	XSocketFinit();
#ifdef _LEGACY_VS_DEBUG
	network_analysis(network_analysis_buffer, 1);
	fout < network_analysis_buffer.address();
#endif
#ifdef MEMORY_STATISTICS
	memStart = 0;
#endif
	RestoreSOUND();
	XGamepadCleanup();

	//	  win32_dump_mem();

	//	char buf[20];
	//	sprintf(buf,"%.3f",(double)frame/((int)SDL_GetTicks() - (int)_Timer_)*1000);
	//	XCon < buf < " average fps\n";

	//	delete sqr3_matr;
}

extern int light_modulation;
extern int WorldLightParam[WORLD_MAX][3];
extern int CurrentWorldLightParam;

void PalettePrepare(void) {
	std::cout << "PalettePrepare" << std::endl;
	//	palbufC = new unsigned char[768];
	//	palbufA = new unsigned char[768];
	//	palbufOrg = new unsigned char[768];
	vangers::legacy::palbuf() = vangers::legacy::palbuf_a();
	int k;
	memset(vangers::legacy::palbuf(), 0, 768);
	int i, j;
	memset(vangers::legacy::palbuf_c(), 0, 768);

	if (vangers::legacy::current_world() < MAIN_WORLD_MAX - 1) {
		vangers::legacy::world_pal_current() = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch->currentStage;
		light_modulation = WorldLightParam[vangers::legacy::current_world()][vangers::legacy::world_pal_current()];
		memcpy(vangers::legacy::palbuf_c(), vangers::legacy::world_pal_data()[vangers::legacy::world_pal_current()], 768);
	} else {
		vangers::legacy::world_pal_current() = 0;
		light_modulation = WorldLightParam[vangers::legacy::current_world()][0];
		XStream fpal(GetTargetName(vMap->paletteName), XS_IN);
		fpal.read(vangers::legacy::palbuf_c(), 768);
		fpal.close();
	};

	XStream ffp("resource/pal/objects.pal", XS_IN);
	ffp.seek(3 * (ENDCOLOR[TERRAIN_MAX - 1] + 1), XS_BEG);
	ffp.read(
		vangers::legacy::palbuf_c() + 3 * (ENDCOLOR[TERRAIN_MAX - 1] + 1), 768 - 3 - 3 * (ENDCOLOR[TERRAIN_MAX - 1])
	);
	ffp.close();

	vangers::legacy::palbuf_c()[0] = vangers::legacy::palbuf_c()[1] = vangers::legacy::palbuf_c()[2] = 0;
	//	palbufC[3*BEGCOLOR[1]] = palbufC[3*BEGCOLOR[1] + 1] = palbufC[3*BEGCOLOR[1] + 2] = 1;

	for (i = 0; i < TERRAIN_MAX; i++) {
		vangers::legacy::palbuf_c()[3 * BEGCOLOR[i] + 0] >>= 1;
		vangers::legacy::palbuf_c()[3 * BEGCOLOR[i] + 1] >>= 1;
		vangers::legacy::palbuf_c()[3 * BEGCOLOR[i] + 2] >>= 1;
	}

	vangers::legacy::palbuf() = vangers::legacy::palbuf_c();

	for (i = 0; i < 16; i++)
		vangers::legacy::palbuf()[3 * (224 + i) + 0] = vangers::legacy::palbuf()[3 * (224 + i) + 1] = vangers::legacy::palbuf()[3 * (224 + i) + 2] =
			i * 4; //(uchar)(10 + (pow((double)i/16.,.70)*UNIT)*54/UNIT);
	memcpy(vangers::legacy::palbuf_org(), vangers::legacy::palbuf(), 768);

#if defined(ISCREEN) && defined(ACTINT)
	//	memcpy(palbuf + 0*32*3,palbufOrg + 32*3,32*3);
	//	memcpy(palbuf + 2*32*3,palbufOrg + 32*3,32*3);
	//	memcpy(palbuf + 3*32*3,palbufOrg + 32*3,32*3);
	//	memset(palbuf + 0*32*3,0,32*3);
	//	memset(palbuf + 2*32*3,0,32*3);
	//	memset(palbuf + 3*32*3,0,32*3);

	if (vangers::legacy::palbuf_int()) {
		delete[] vangers::legacy::palbuf_int();
	}
	vangers::legacy::palbuf_int() = new uchar[768];
	uchar r = vangers::legacy::palbuf_org()[3 * (32 + 10) + 0];
	uchar g = vangers::legacy::palbuf_org()[3 * (32 + 10) + 1];
	uchar b = vangers::legacy::palbuf_org()[3 * (32 + 10) + 2];
	for (i = 0; i < 256; i++) {
		vangers::legacy::palbuf_int()[i * 3 + 0] = r;
		vangers::legacy::palbuf_int()[i * 3 + 1] = g;
		vangers::legacy::palbuf_int()[i * 3 + 2] = b;
	}
#endif
	if (vangers::legacy::current_world() < MAIN_WORLD_MAX - 1) {
		for (k = 0; k < vangers::legacy::world_pal_num(); k++)
			memcpy(vangers::legacy::world_pal_data()[k] + 128 * 3, vangers::legacy::palbuf_org() + 128 * 3, 128 * 3);
	};

	if (vangers::legacy::current_world() == WORLD_XPLO && vangers::legacy::action_dispatcher().SpobsDestroy) {
		for (i = BEGCOLOR[SPOBS_PAL_TERRAIN] * 3; i <= ENDCOLOR[SPOBS_PAL_TERRAIN] * 3; i++)
			vangers::legacy::palbuf()[i] = vangers::legacy::palbuf_src()[i] = vangers::legacy::palbuf_org()[i] =
				5 * (i - BEGCOLOR[SPOBS_PAL_TERRAIN] * 3) /
				(3 * (ENDCOLOR[SPOBS_PAL_TERRAIN] - BEGCOLOR[SPOBS_PAL_TERRAIN]));
	};

	if (vangers::legacy::current_world() == WORLD_THREALL && vangers::legacy::action_dispatcher().ThreallDestroy) {
		for (j = 0; j < TERRAIN_MAX; j++) {
			if (j == 3 || j == 5 || j == 6 || j == 4)
				break;
			for (i = BEGCOLOR[j]; i <= ENDCOLOR[j]; i++) {
				vangers::legacy::palbuf_src()[i * 3] = vangers::legacy::palbuf_org()[i * 3] =
					63 * (i - BEGCOLOR[j]) / (ENDCOLOR[j] - BEGCOLOR[j]);
				vangers::legacy::palbuf_src()[i * 3 + 1] = vangers::legacy::palbuf_org()[i * 3 + 1] =
					63 * (i - BEGCOLOR[j]) / (ENDCOLOR[j] - BEGCOLOR[j]);
				vangers::legacy::palbuf_src()[i * 3 + 2] = vangers::legacy::palbuf_org()[i * 3 + 2] =
					63 * (i - BEGCOLOR[j]) / (ENDCOLOR[j] - BEGCOLOR[j]);
			};
		};
	};
};

void ComlineAnalyze(int argc, char **argv) {
	int i, j;
	for (i = 1; i < argc; i++)
		if (argv[i][0] == '/') {
			j = 0;
			while (argv[i][j] == '/' || argv[i][j] == '-') {
				switch (argv[i][j + 1]) {
				case 'X':
				case 'x':
					ExclusiveLog = 1;
					DIBLog = 0;
					break;
				case 'M':
				case 'm':
					vangers::legacy::mute_log() = 1;
					break;
				case 'U':
				case 'u':
					MMXsuppress = 1;
					break;
				case 'H':
				case 'h':
					inHighPriority = 1;
					break;
				case 'A':
				case 'a':
					DIBLog = 1;
					ExclusiveLog = 0;
					break;
				case 't':
					setTimerLog = 0;
					//						speed_correction_enabled = 1;
					break;

#ifdef _DEMO_
					if (argv[i][j + 2] == 'e' && argv[i][j + 3] == 'e' && argv[i][j + 4] == 'b' &&
						argv[i][j + 5] == 'o' && argv[i][j + 6] == 's' && argv[i][j + 7] == '$')
						beebos = 100000;
#else
					if (argv[i][j + 2] == 'E' && argv[i][j + 3] == 'E' && argv[i][j + 4] == 'b' &&
						argv[i][j + 5] == 'o' && argv[i][j + 6] == 's' && argv[i][j + 7] == '!')
						beebos = 500000;
#endif
					break;
				case 'R':
				case 'r':
					if (!strcmp(argv[i] + 1, "RUSSIAN") || !strcmp(argv[i] + 1, "russian")) {
						setLang(RUSSIAN);
					}
					break;
				case '&':
					if (argv[i][j + 2] == '^')
						SkipCD = 1;
					break;
#ifdef _LEGACY_VS_DEBUG
				case 'q':
					host_port = atoi(argv[i] + (j + 2));
					break;
				case 'N':
					extern char *iProxyServer;
					iProxyServer = argv[i] + (j + 2);
					break;
				case 'n':
					network_log = 1;
					// message_mode = 2;
					host_name = argv[i] + (j + 2);
					break;

				case 'G':
				case 'g':
					WorldPrm = atoi(argv[i] + j + 2);
					j += strlen(argv[i] + j + 2);
					break;
				case 'S':
				case 's':
					if (!stricmp(argv[i] + 1, "SKIPINTRO"))
						SkipIntro = 1;
					else
						NumHumanModel = atoi(argv[i] + j + 2) + 1;
					break;
				case 'I':
				case 'i':
					vangers::legacy::timer_mode() = 1;
					break;
#else
				case 'S':
				case 's':
					if (!strcasecmp(argv[i] + 1, "SKIPINTRO")) {
						std::cout << "Skip intro\n";
						SkipIntro = 1;
					}
					break;
#endif
				}
				j += 2;
			}
		} else
			// mapFName = strupr(strdup(argv[i]));
			mapFName = strdup(argv[i]);
}

void costab(void) {
	SI = new int[PIx2];
	CO = new int[PIx2];
	for (int i = 0; i < PIx2; i++) {
		SI[i] = round(UNIT * sin(GTOR(i)));
		CO[i] = round(UNIT * cos(GTOR(i)));
	}
}

// Render poster by stalkerg
// extern void camera_quant(int X,int Y,int Turn,double V_abs);
// void creat_poster_pixels_copy(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect
// *dstrect) { 	int x,y, src_x, src_y, dst_x, dst_y; 	for (y = 0;y < srcrect->h; y++) { 		for
// (x = 0;x <
// srcrect->w; x++) { 			dst_y = dstrect->y+y; 			dst_x = dstrect->x+x; src_y =
// srcrect->y+y; 			src_x = srcrect->x+x; 			if
// (dst_y<dst->h&&dst_x<dst->w&&src_y<src->h&&src_x<src->w) {
//				((unsigned char*)dst->pixels)[dst_y*dst->w+dst_x] =
//					((unsigned char*)src->pixels)[src_y*src->w+src_x];
//			}
//		}
//	}
// }
// void creat_poster() {
//	int iter, iter2;
//
//	SDL_Surface *surface;
//	SDL_Rect srcrect, dstrect;
//	srcrect.w = 256;
//	srcrect.h = 256;
//  	srcrect.x = curGMap->xside-128;
//  	srcrect.y = curGMap->yside-128;
//	dstrect.w = 256;
//	dstrect.h = 256;
//
//
//     surface = SDL_CreateSurface(map_size_x, map_size_y, SDL_PIXELFORMAT_INDEX8);
//	surface->format = XGR_Obj.XGR_ScreenSurface->format;
//
//	for (iter=0; iter<map_size_y/256;iter++) {
//		for (iter2=0; iter2<map_size_x/256;iter2++) {
//
//			dstrect.x = 256*iter2;
//			dstrect.y = 256*iter;
//			std::cout<<"dstrect.x:"<<dstrect.x<<" dstrect.y:"<<dstrect.y<<std::endl;
//
//			camera_quant(256*iter2, 256*iter, 0, 0);
//			/*actIntQuant();
//			uvsQuant();
//			BackD.restore();
//			MLquant();*/
//			std::cout<<"TurnSecX:"<<TurnSecX<<" ViewX:"<<ViewX<<" ViewY:"<<ViewY<<"
// curGMap->xc:"<<curGMap->xc<<" curGMap->yc:"<<curGMap->yc
//			<<" curGMap->xside:"<<curGMap->xside<<" curGMap->yside:"<<curGMap->yside<<std::endl;
//			vMap ->
// scaling(TurnSecX,ViewX,ViewY,curGMap->xc,curGMap->yc,curGMap->xside,curGMap->yside);
//
//			creat_poster_pixels_copy(XGR_Obj.XGR32_ScreenSurface, &srcrect, surface, &dstrect);
//		}
//	}
//
//	SDL_SaveBMP(surface, "./poster.bmp");
// }

void KeyCenter(SDL_Event *key) {
	extern int entry_scan_code;
	SDL_Keymod mod;

	if (vangers::legacy::keyboard_locked()) {
#ifdef ACTINT
		aKeyTrap(key);
#endif
		return;
	}

	entry_scan_code = sdlEventToCode(key);
	switch (entry_scan_code) {
	case SDL_SCANCODE_ESCAPE:
#ifdef ESCAPE_EXIT
		disconnect_from_server(vangers::legacy::runtime().network_session);
		ErrH.Exit();
#endif
		std::cout << "road.KeyCenter:" << key << std::endl;
		if (!vangers::legacy::pause()) {
#ifdef ACTINT
			acsScreenID = ACS_PAUSE_SCREEN1;
#endif
			vangers::legacy::pause() = 1;
		}

		//				  GameQuantReturnValue = RTO_LOADING3_ID;
		break;
#ifndef ACTINT
	case SDL_SCANCODE_F1:
		curGMap->change(-3, -2);
		break;
	case SDL_SCANCODE_F2:
		curGMap->change(3, 2);
		break;
#endif
#ifdef _LEGACY_VS_DEBUG
	case SDL_SCANCODE_F12:
		DBGCHECK
		break;
#endif
#ifdef SCREENSHOT
//  		case SDL_SCANCODE_F4:
//  			creat_poster();
//  			break;
//		case SDL_SCANCODE_F11:
//			shotFlush();
//			break;
#endif
	case SDL_SCANCODE_F:
		mod = SDL_GetModState();
		if (mod & SDL_KMOD_CTRL) {
			curGMap->prmFlag ^= PRM_FPS;
		}
#ifdef _LEGACY_VS_DEBUG
		else
			message_mode++;
#endif
		break;
	case SDL_SCANCODE_G:
		mod = SDL_GetModState();
		if (mod & SDL_KMOD_CTRL) {
			double old_game_time_coeff = vangers::legacy::game_time_coeff();
			if (vangers::legacy::game_time_coeff() == 1) {
				vangers::legacy::rto_game_quant_timer() = 1000 / 60;
				vangers::legacy::game_time_coeff() = 3;
			} else {
				vangers::legacy::rto_game_quant_timer() = 1000 / 20;
				vangers::legacy::game_time_coeff() = 1;
			}
			GameQuantRTO *p = (GameQuantRTO *)xtGetRuntimeObject(RTO_GAME_QUANT_ID);
			p->SetTimer(vangers::legacy::rto_game_quant_timer());
			reconfigure_runtime_fps_scaled_state(old_game_time_coeff, vangers::legacy::game_time_coeff());
			// Toggle FPS
		}
		break;
	case SDL_SCANCODE_F5:
		if (!vangers::legacy::pause()) {
			vangers::legacy::camera().rotate_enable = 1 - vangers::legacy::camera().rotate_enable;
			aciSetCameraMenu();
		}
		break;
	case SDL_SCANCODE_F6:
		if (!vangers::legacy::pause()) {
			vangers::legacy::camera().moving_xy_enable = 1 - vangers::legacy::camera().moving_xy_enable;
			vangers::legacy::camera().moving_z_enable = 1 - vangers::legacy::camera().moving_z_enable;
			aciSetCameraMenu();
		}
		break;
	case SDL_SCANCODE_F7:
		if (!vangers::legacy::pause()) {
			vangers::legacy::camera().slope_enable = 1 - vangers::legacy::camera().slope_enable;
			aciSetCameraMenu();
		}
		break;
	}

	if (iKeyPressed(iKEY_ZOOM_IN)) {
		if (!vangers::legacy::pause()) {
			if ((vangers::legacy::camera().zmin -= 8) < curGMap->xsize * MIN_ZOOM >> 8)
				vangers::legacy::camera().zmin = curGMap->xsize * MIN_ZOOM >> 8;
			record_camera_zoom_setting();
		}
	}
	if (iKeyPressed(iKEY_ZOOM_OUT)) {
		if (!vangers::legacy::pause()) {
			if ((vangers::legacy::camera().zmin += 8) > curGMap->xsize * MAX_ZOOM >> 8)
				vangers::legacy::camera().zmin = curGMap->xsize * MAX_ZOOM >> 8;
			record_camera_zoom_setting();
		}
	}
	if (iKeyPressed(iKEY_ZOOM_STANDART)) {
		if (!vangers::legacy::pause()) {
			vangers::legacy::camera().zmin = curGMap->xsize;
			record_camera_zoom_setting();
		}
	}
	if (iKeyPressed(iKEY_SCREENSHOT)) {
		shotFlush();
	}
#ifdef ACTINT
	aKeyTrap(key);
#endif
}

iGameMap::iGameMap(int _x, int _y, int _xside, int _yside) {
	std::cout << "iGameMap::iGameMap" << std::endl;
	xside = _xside;
	yside = _yside;
	xsize = 2 * xside /* + 1*/;
	ysize = 2 * yside /* + 1*/;

	sy = ysize;
	sx = xsize;

	_xI = _x;
	_yI = _y;
	x = _x - sx / 2;
	y = _y - sy / 2;

	xc = x + sx / 2;
	yc = y + sy / 2;

	vangers::legacy::camera().screen_cx = xc;
	vangers::legacy::camera().screen_cy = yc;

	UcutLeft = xc - xside;
	UcutRight = xc + xside;
	VcutUp = yc - yside;
	VcutDown = yc + yside;

	//	  focus = (xside*540)/180;
	focus_flt = focus = 512;

	/*
		if(x < getX() + 4) x = getX() + 4;
		if(y < getY() + 2) y = getY() + 2;
		if(x + sx + 2 >= getRX()) x = getRX() - sx - 2;
		if(y + sy + 4 >= getRY()) y = getRY() - sy - 4;
	*/
	reset();

	//	draw(1);
	//	prmFlag |= PRM_INFO;
}

void iGameMap::change(int Dx, int Dy, int mode, int xcenter, int ycenter) {
	std::cout << "iGameMap::change" << std::endl;
	int xsize_old = xsize;
	if (mode) {
		if (xside + Dx > XGR_MAXX / 2 - 2 || xside + Dx < 100) {
			return;
		}
		if (yside + Dy > XGR_MAXY / 2 - 2 || yside + Dy < 100) {
			return;
		}

		xside += Dx;
		yside += Dy;
	} else {
		xside = Dx;
		yside = Dy;
	}

	xsize = 2 * xside + 0;
	ysize = 2 * yside + 0;

	sy = ysize;
	sx = xsize;

	if (mode) {
		x = _xI - sx / 2;
		y = _yI - sy / 2;
	} else {
		x = xcenter - xside;
		y = ycenter - yside;
	}

	xc = x + sx / 2;
	yc = y + sy / 2;

	vangers::legacy::camera().screen_cx = xc;
	vangers::legacy::camera().screen_cy = yc;

	UcutLeft = xc - xside;
	UcutRight = xc + xside;
	VcutUp = yc - yside;
	VcutDown = yc + yside;

	TurnSecX = TurnSecX * xsize / xsize_old;
	vangers::legacy::camera().zmin = vangers::legacy::camera().zmin * xsize / xsize_old;

	calc_view_factors();

	/*
		if(x < getX() + 4) x = getX() + 4;
		if(y < getY() + 2) y = getY() + 2;
		if(x + sx + 2 >= getRX()) x = getRX() - sx - 2;
		if(y + sy + 4 >= getRY()) y = getRY() - sy - 4;
	*/
	vangers::legacy::first_draw() = 1;
	vangers::legacy::redraw() = 1;
}

void iGameMap::reset(void) {
	// std::cout<<"iGameMap::reset"<<std::endl;
	//	ViewX = PlayerInitData.x;
	//	ViewY = PlayerInitData.y;

	//	ViewX = XCYCL(854);
	//	ViewY = YCYCL(14826);

	vangers::legacy::camera().view_z = focus;
	vangers::legacy::camera().turn_angle = 0;
	prmFlag = 0;
	vangers::legacy::camera().slope_angle = 0; // -Pi/4;
	vangers::legacy::depth_show() = 0;
	auto &settings_mgr = vangers::settings::settings_manager();
	if (!settings_mgr.is_loaded())
		settings_mgr.load();
	const float saved_zoom = settings_mgr.get().gameplay.camera_zoom_level;
	if (saved_zoom > 0.0f) {
		const int min_z = (xsize * MIN_ZOOM) >> 8;
		const int max_z = (xsize * MAX_ZOOM) >> 8;
		const int restored = static_cast<int>(std::lround(saved_zoom * xsize));
		vangers::legacy::camera().zmin = TurnSecX = std::clamp(restored, min_z, max_z);
	} else {
		vangers::legacy::camera().zmin = TurnSecX = xsize / XGR_Obj.get_screen_scale_x();
	}
	TurnSecY = ysize;
	TurnSideX = TurnSecX >> 1;
	TurnSideY = TurnSecY >> 1;
	vangers::legacy::camera().scale_map_flt = 1;
	vangers::legacy::camera().scale_map_inv_flt = 1;
	vangers::legacy::camera().scale_map = 256;
	vangers::legacy::camera().scale_map_inv = 256;

	if (vangers::legacy::camera().view_x == 0 && vangers::legacy::camera().view_y == 0) {
		vangers::legacy::camera().view_x = XCYCL(1517);
		vangers::legacy::camera().view_y = YCYCL(15879);
		vMap->accept(vangers::legacy::camera().view_y - 100, vangers::legacy::camera().view_y + 100);
	} else {
		vMap->accept(vangers::legacy::camera().view_y - 100, vangers::legacy::camera().view_y + 100);
		GeneralLoadReleaseFlag = 1;
	}
	camera_reset();
}

void calc_view_factors() {
	// Stalkerg
	//	if((speed_correction_enabled | NetworkON) && prev_frame_time){
	//		int dt = SDL_GetTicks() - prev_frame_time;
	//		if(dt > 5 && dt < 200) {
	//			speed_correction_factor =
	//(double)dt*((double)STANDART_FRAME_RATE/1000.)*speed_correction_tau +
	// speed_correction_factor*(1 - speed_correction_tau);
	//		}
	//		std::cout<<"speed_correction_factor:"<<speed_correction_factor<<" dt:"<<dt<<std::endl;
	//	} else {
	//		speed_correction_factor = 1;
	//	}
	speed_correction_factor =
		(double)50. * ((double)STANDART_FRAME_RATE / 1000.) * speed_correction_tau +
		speed_correction_factor * (1 - speed_correction_tau);

	// std::cout<<"DT::"<<SDL_GetTicks() - prev_frame_time<<std::endl;

	prev_frame_time = SDL_GetTicks();

	cycleTor(vangers::legacy::camera().view_x, vangers::legacy::camera().view_y);
	TurnSecY = curGMap->ysize * TurnSecX / curGMap->xsize;
	TurnSideX = TurnSecX >> 1;
	TurnSideY = TurnSecY >> 1;
	vangers::legacy::camera().view_z = focus * TurnSecX / curGMap->xsize;
	vangers::legacy::camera().scale_map_flt = (double)TurnSecX / curGMap->xsize;
	vangers::legacy::camera().scale_map_inv_flt = (double)curGMap->xsize / TurnSecX;
	vangers::legacy::camera().scale_map = round(vangers::legacy::camera().scale_map_flt * 256);
	vangers::legacy::camera().scale_map_inv = round(vangers::legacy::camera().scale_map_inv_flt * 256);
	vangers::legacy::depth_show() = vangers::legacy::camera().slope_angle < -PI / 512;

	ModulatedNORMAL = (double)NORMAL * light_modulation / 256.;
	Light =
		Vector(DBV(ModulatedNORMAL, 0, ModulatedNORMAL * SHADOWDEEP / 256.).norm(ModulatedNORMAL));

	CurrShadowDirection = DBV(-Cos(vangers::legacy::camera().turn_angle), -Sin(vangers::legacy::camera().turn_angle), (double)SHADOWDEEP / 256.);

	if (vangers::legacy::depth_show()) {
		A_g2s = DBM(vangers::legacy::camera().slope_angle, X_AXIS) * DBM(vangers::legacy::camera().turn_angle, Z_AXIS);
		A_s2g = DBM(-vangers::legacy::camera().turn_angle, Z_AXIS) * DBM(-vangers::legacy::camera().slope_angle, X_AXIS);
	} else {
		A_g2s = DBM(vangers::legacy::camera().turn_angle, Z_AXIS);
		A_s2g = DBM(-vangers::legacy::camera().turn_angle, Z_AXIS);
	}

	A_g2sZ = A_g2s * DBM(1, 1, -1, DIAGONAL);

	sinTurnInvFlt = sinTurnFlt = Sin(vangers::legacy::camera().turn_angle);
	cosTurnInvFlt = cosTurnFlt = Cos(vangers::legacy::camera().turn_angle);
	sinTurnFlt *= vangers::legacy::camera().scale_map_inv_flt;
	cosTurnFlt *= vangers::legacy::camera().scale_map_inv_flt;
	sinTurnInvFlt *= vangers::legacy::camera().scale_map_flt;
	cosTurnInvFlt *= vangers::legacy::camera().scale_map_flt;

	sinTurn = round(UNIT * sinTurnFlt);
	cosTurn = round(UNIT * cosTurnFlt);
	sinTurnInv = round(UNIT * sinTurnInvFlt);
	cosTurnInv = round(UNIT * cosTurnInvFlt);

	// Inverse factors calculation
	double M_x = A_g2s[0] * focus_flt;
	double N_x = A_g2s[1] * focus_flt;
	double M_y = A_g2s[3] * focus_flt;
	double N_y = A_g2s[4] * focus_flt;
	double M_z = A_g2s[6];
	double N_z = A_g2s[7];
	double H = vangers::legacy::camera().view_z << 16;

	Ha = N_y * H;
	Va = -N_x * H;

	Hb = -M_y * H;
	Vb = M_x * H;

	Oc = M_x * N_y - M_y * N_x;
	Hc = M_y * N_z - M_z * N_y;
	Vc = M_z * N_x - M_x * N_z;
}

void gameQuant(void) {
	curGMap->draw(1);
	if (loadingStatus)
		LoadingMessage();
	curGMap->flush();
}

void iGameMap::flush() {
	XGR_Flush(xc - xside, yc - yside, xsize, ysize);
}

void iGameMap::draw(int self) {
	static XBuffer status;
	static int blink;
	static Uint64 clcnt;

	if (!vangers::legacy::mute_log() && ((vangers::legacy::con_timer().counter & 7) == 0)) {
		SoundQuant();
	}

	if (GeneralSystemSkip && ++actQuantFrame >= (int)round(vangers::legacy::game_time_coeff())) {
		TickInventoryLayoutUI();
		actIntQuant();
		actQuantFrame = 0;
	}
	if (++uvsQuantFrame >= (int)round(vangers::legacy::game_time_coeff())) {
		uvsQuant();
		uvsQuantFrame = 0;
	}

	if (GeneralSystemSkip && !ChangeWorldSkipQuant) {
		if (curGMap) {
			BackD.restore();

			if (++MLQuantFrame >= (int)round(vangers::legacy::game_time_coeff())) {
				MLquant(); // Moveland animation frame is here!!!
				MLQuantFrame = 0;
			}
			// try {
			vangers::legacy::game_dispatcher().Quant();
			/*} catch (...) {
				std::cout<<"ERROR:Some GameD.Quant is error."<<std::endl;
			}*/
		}

		if (vangers::legacy::depth_show()) {
			if (vangers::legacy::skip_show()) {
				// Наклон изображения
				vMap->SlopTurnSkip(
					vangers::legacy::camera().turn_angle, vangers::legacy::camera().slope_angle, vangers::legacy::camera().view_z, focus, vangers::legacy::camera().view_x, vangers::legacy::camera().view_y, xc, yc, xsize / 2, ysize / 2
				);
			} else {
				vMap->scaling_3D(
					A_g2s, vangers::legacy::camera().view_z, focus, vangers::legacy::camera().view_x, vangers::legacy::camera().view_y, xc, yc, xside, yside, vangers::legacy::camera().turn_angle
				);
			}
		} else {
			if (vangers::legacy::camera().turn_angle) {
				// Вращение
				vMap->turning(TurnSecX, -vangers::legacy::camera().turn_angle, vangers::legacy::camera().view_x, vangers::legacy::camera().view_y, xc, yc, xside, yside);
			} else {
				vMap->scaling(TurnSecX, vangers::legacy::camera().view_x, vangers::legacy::camera().view_y, xc, yc, xside, yside);
			}
		}

		// Отрисовка 3д моделей
		if (curGMap) {
			vangers::legacy::game_dispatcher().DrawQuant();
		}

		/*
			if(recorder_mode){
				if(blink){
					c_rectangle(xc + xside - 80 - 2,yc - yside + 60 - 2,8 + 6,16 + 4,224 + 15,224 +
		   15,OUTLINED); sysfont.draw(xc + xside - 80,yc - yside + 60,(unsigned char*)(recorder_mode
		   == RECORDER_RECORD ? "W" : "R"),224 + 15,-1);
					}
				if(CLOCK() - clcnt > 10){
					blink = 1 - blink;
					clcnt = CLOCK();
					}
				}
		*/

		if (!vangers::legacy::first_draw()) {
			// zmod chat onscreen
			if (message_dispatcher.ListSize > 0 && message_dispatcher.new_messages) {
				XBuffer zChat;
				int zColor = zCOLOR_WHITE;
				int zCount = 0;
				MessageElement *msg = message_dispatcher.last();
				while (msg && zCount < zCHAT_ROWLIMIT &&
					   msg->time + zCHAT_TIMELIMIT > SDL_GetTicks()) {
					zCount++;
					switch (msg->color) {
					case 0:
						zColor = zCOLOR_GREEN;
						break;
					case 1:
						zColor = zCOLOR_ORANGE;
						break;
					case 2:
						zColor = zCOLOR_BLUE;
						break;
					case 3:
						zColor = zCOLOR_YELLOW;
						break;
					case 4:
						zColor = zCOLOR_RED;
						break;
					case 5:
						zColor = zCOLOR_WHITE;
						break;
					case 6:
						zColor = zCOLOR_GRAY;
						break;
					case 7:
						zColor = zCOLOR_BLACK;
						break;
					case 8:
						zColor = zCOLOR_CAMOUFLAGE;
						break;
					case 9:
						zColor = zCOLOR_PATROL;
						break;
					default:
						zColor = zCOLOR_WHITE;
					}
					if (msg->message[0] == '$' && msg->message[1] == ':')
						zColor = zCOLOR_RED;

					zChat.init();
					zChat < msg->message;
					if (!vangers::legacy::chat_mute()) {
						zchatfont.draw(
							xc - xside + 80,
							yc - yside + 20 + (zCHAT_ROWLIMIT * zCHAT_ROWHEIGHT) -
								(zCount * zCHAT_ROWHEIGHT),
							(unsigned char *)(zChat.GetBuf()),
							zColor,
							zCOLOR_TRANSPARENT
						);
					}

					if (msg == message_dispatcher.first())
						break;
					msg = (MessageElement *)msg->prev;
				}

				message_dispatcher.new_messages = zCount;
			}

			// All Debug Messages should be placed here
			if (prmFlag & PRM_FPS) {
				sysfont.draw(
					xc + xside - 150, yc - yside + 80, (unsigned char *)fps_string, 224 + 15, -1
				);
				status.init();
				status <= vangers::legacy::camera().view_x < " " <= vangers::legacy::camera().view_y /* < ":" <= ActD.NumResolve*/;
				sysfont.draw(
					xc + xside - 150,
					yc - yside + 96,
					(unsigned char *)status.GetBuf(),
					224 + 15,
					-1
				);
				if (vangers::legacy::network_on())
					sysfont.drawtext(
						xc - xside + 3, yc - yside + 32, network_analysis_buffer.address(), 255, -1
					);
#ifdef SICHER_DEBUG
				status.init();
				status < "Speed_correction_factor: " <= speed_correction_factor < "\n";
				sysfont.drawtext(xc - xside + 3, yc + yside - 60, status.address(), 255, -1);
#endif
			}

			switch (message_mode % 3) {
			case 0:
				break;

			case 1:
				status.init();
				if (vangers::legacy::action_dispatcher().Active) {
					status <= vangers::legacy::action_dispatcher().Active->R_curr.x < "," <= vangers::legacy::action_dispatcher().Active->R_curr.y < "," <=
						vangers::legacy::action_dispatcher().Active->R_curr.z < ";" <= vangers::legacy::action_dispatcher().Active->radius;
					sysfont.draw(
						xc - xside + 3,
						yc - yside + 3,
						(unsigned char *)status.GetBuf(),
						224 + 15,
						-1
					);
					sysfont.draw(
						xc + xside - 80, yc - yside + 3, (unsigned char *)fps_string, 224 + 15, -1
					);
					status.init();
					status <= (vangers::legacy::action_dispatcher().UnitStorage[ACTION_VANGER].Max -
								  vangers::legacy::action_dispatcher().UnitStorage[ACTION_VANGER].ObjectPointer);
					sysfont.draw(
						UcutRight - 200,
						VcutDown - 70,
						(unsigned char *)status.GetBuf(),
						224 + 15,
						-1
					);
				}
				sysfont.drawtext(xc - xside + 3, yc - yside + 32, msg_buf.address(), 255, -1);
				break;

			case 2:
				if (!vangers::legacy::network_on())
					message_mode = 0;
				status.init();
				status.SetDigits(8);
				status < "Frame: " <= frame < "\n";
				status < "Time: " <= (double)GLOBAL_CLOCK() / 256. < " sec\n";
				sysfont.drawtext(xc + xside - 120, yc - yside + 32, status.address(), 255, -1);
				sysfont.drawtext(
					xc - xside + 3, yc - yside + 32, network_analysis_buffer.address(), 255, -1
				);
				break;
			}
		}

		msg_buf.init();

		if (StandLog) {
			ScreenQuant();
		}

		vangers::legacy::first_draw() = 0;
// 2D Rendring in game.
#ifdef ACTINT
		XGR_Obj.set_2d_render_buffer();
		// XGR_Obj.fill(2);
#	ifdef VANGERS_SCRIPTING
		if (HudTestEnabled() && vangers::legacy::act_int_dispatcher() != nullptr && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE) {
			// The surface HUD sits over an animated world and contains
			// time/gauge readouts. Use the same deterministic backdrop as the
			// inventory baseline and pin every dynamic HUD value.
			XGR_Obj.set_default_render_buffer();
			XGR_Obj.fill(0);
			XGR_Obj.set_2d_render_buffer();
			XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
			XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
			aci_tmp = 0;
			// Nearby-entrance hints are queued at the exit from the escave and
			// are timing-dependent; keep them out of the HUD-only snapshot.
			if (vangers::legacy::act_int_dispatcher()->curPrompt != nullptr) {
				vangers::legacy::act_int_dispatcher()->curPrompt->free_mem();
			}
			vangers::legacy::con_timer().day = 8;
			vangers::legacy::con_timer().hour = 8;
			vangers::legacy::con_timer().min = 10;
			vangers::legacy::con_timer().sec = 59;
			vangers::legacy::con_timer().counter = 0;
			// The function menu draws the live minimap; pin the camera and hide
			// the moving object markers so the map window is independent of
			// player/AI physics.
			vangers::legacy::camera().view_x = XCYCL(1517);
			vangers::legacy::camera().view_y = YCYCL(15879);
			extern bool aciHudTestFreezeMapMarkers;
			aciHudTestFreezeMapMarkers = true;
			extern void aciSetTimePanel(void);
			aciSetTimePanel();
			aIndData *indicator = (aIndData *)vangers::legacy::act_int_dispatcher()->indList->last;
			while (indicator != nullptr) {
				for (int value = 0; value < indicator->NumVals; value++) {
					if (indicator->value_ptr[value] == nullptr)
						continue;
					if (indicator->max_value[value] != nullptr)
						*indicator->value_ptr[value] = *indicator->max_value[value] / 2;
					else
						*indicator->value_ptr[value] = 0;
				}
				if (indicator->type == IND_CLOCK && indicator->NumVals > 1 &&
					indicator->value_ptr[1] != nullptr) {
					*indicator->value_ptr[1] = 0;
				}
				indicator = (aIndData *)indicator->prev;
			}
			vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
		}
		if (InventoryTestEnabled() && vangers::legacy::act_int_dispatcher() != nullptr && vangers::legacy::act_int_dispatcher()->curMode == AS_INV_MODE) {
			// The world behind the inventory is animated. A test baseline needs
			// the ActInt overlay over a deterministic backdrop, so clear both
			// the world and 2D surfaces and force the full background pass
			// every frame. The HUD indicator counter also advances per redraw;
			// pin it so the gauge does not depend on frame pacing.
			XGR_Obj.set_default_render_buffer();
			XGR_Obj.fill(0);
			XGR_Obj.set_2d_render_buffer();
			XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
			XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
			aci_tmp = 0;
			// The clock indicator follows wall time; freeze its current value
			// so the golden does not depend on how long the fixture took to
			// load on this machine.
			aIndData *indicator = (aIndData *)vangers::legacy::act_int_dispatcher()->indList->last;
			while (indicator != nullptr) {
				if (indicator->type == IND_CLOCK && indicator->NumVals > 1 &&
					indicator->value_ptr[1] != nullptr) {
					*indicator->value_ptr[1] = 0;
				}
				indicator = (aIndData *)indicator->prev;
			}
			vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
		}
#	endif
		if (GeneralSystemSkip) {
			vangers::legacy::act_int_dispatcher()->redraw();
		}
		vangers::legacy::act_int_dispatcher()->flush();
		// aScrDisp->pal_flush();
		XGR_Obj.set_default_render_buffer();
#	ifdef VANGERS_SCRIPTING
		if (WorldMessageTestEnabled()) {
			// The world behind the AI prompt is animated; keep the backdrop
			// black so the world-message golden only measures the prompt.
			XGR_Obj.fill(0);
		}
#	endif
		vangers::legacy::act_int_dispatcher()->text_redraw();
#	ifdef VANGERS_SCRIPTING
		if (InventoryTestEnabled() && vangers::legacy::act_int_dispatcher() != nullptr && vangers::legacy::act_int_dispatcher()->curMode == AS_INV_MODE) {
			// World messages/typewriter prompts are time-based; keep the test
			// backdrop black so only the ActInt inventory overlay is measured.
			XGR_Obj.fill(0);
		}
#	endif
#endif
	};
}

void preCALC(void) {
	//	precalc_sqr3_matr();
}

void PrintError(char *error, char *msg) {
	std::cout << "--------------------------------\n";
	std::cout << error << "\n";
	std::cout << msg << "\n";
	std::cout << "--------------------------------\n";
}

/*
void PaletteTransform::set(uchar* _from,uchar* _to,int _n0,int _sz,int* _event)
{
	n0 = _n0;
	sz = _sz;
	event = _event;
	if(!_from)
		memset(from + 3*n0,0,3*sz);
	else
		memcpy(from + 3*n0,_from + 3*n0,3*sz);
	if(!_to)
		memset(to + 3*n0,0,3*sz);
	else
		memcpy(to + 3*n0,_to + 3*n0,3*sz);
	memset(delta + 3*n0,0,3*sz);
	int i,j;
	for(i = 0,j = 3*n0;i < 3*sz;i++,j++){
		if(to[j] > from[j]) delta[j] = 2 + (((int)to[j] - (int)from[j]) >> 5);
		else if(to[j] < from[j]) delta[j] = -2 - (((int)from[j] - (int)to[j]) >> 5);
		}
	inProgress = 1;
}

void PaletteTransform::quant(void)
{
	if(!inProgress) return;

	uchar* pf = from + 3*n0;
	uchar* pt = to + 3*n0;
	char* pd = delta + 3*n0;
	int max = 3*sz;
	int log = 0;
	while(max--){
		if(*pd){
			log = 1;
			if(abs((int)*pf - (int)*pt) <= abs(*pd))
				*pf = *pt, *pd = 0;
			else
				*pf += *pd;
			}
		pf++; pt++; pd++;
		}
	if(!log){ inProgress = 0; if(event) *event = 0; }
	XGR_SetPal(from,n0,sz);
}
*/

void ShowImageRTO::Init(int id) {
	XGR_Obj.set_is_scaled_renderer(true);
#ifdef SHOW_IMAGES
	int i;
	short sx, sy;

	XStream fh(0);
	XBuffer *XBuf = new XBuffer(1024);

	unsigned char *buf;
	char *pname;

	// NEED SEE
	set_key_handlers(&ShowImageKeyPress, NULL);
	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, ShowImageMousePress);
	XGR_MouseSetPressHandler(XGM_RIGHT_BUTTON, ShowImageMousePress);

	XBuf->init();
	if (!(Flags[curFile] & IMG_RTO_NO_IMAGE)) {
		if (Flags[curFile] & IMG_RTO_CD_IMAGE) {
			*XBuf < vangers::legacy::video_path_default() < fileNames[curFile];

			if (!fh.open(XBuf->address(), XS_IN)) {
				XBuf->init();
				*XBuf < vangers::legacy::video_path() < fileNames[curFile];
				if (!fh.open(XBuf->address(), XS_IN)) {
					Flags[curFile] |= IMG_RTO_NO_IMAGE;
				} else
					fh.close();
			} else
				fh.close();
		} else
			*XBuf < fileNames[curFile];
	}

	pname = strdup(XBuf->address());
	memcpy(pname + strlen(pname) - 3, "pal", 3);

	char *pal = new char[768];
	char *tpal = new char[768];
	memset(tpal, 0, 768);

	XStream ff(pname, XS_IN);
	ff.read(pal, 768);
	ff.close();

	XGR_SetPal(tpal, 0, 255);

	if (!(Flags[curFile] & IMG_RTO_NO_IMAGE)) {
		ff.open(XBuf->address(), XS_IN);
		ff > sx > sy;

		if (!(Flags[curFile] & IMG_RTO_KEEP_IMAGE)) {
			for (i = 0; i < sy; i++) {
				buf = XGR_GetVideoLine(i);
				ff.read(buf, sx);
			}
			imageData = NULL;
		} else {
			imageSX = sx;
			imageSY = sy;
			imageData = new char[sx * sy];
			ff.read(imageData, sx * sy);
			XGR_PutSpr(0, 0, sx, sy, imageData, XGR_BLACK_FON);
		}
		ff.close();
	} else {
		XGR_Fill(0);
	}
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);

	PalEvidence(tpal, pal);

	count = CLOCK();

	delete[] pal;
	delete[] tpal;
	free(pname);

	delete XBuf;

	ShowImageMouseFlag = 0;
	ShowImageKeyFlag = 0;

	switch (vangers::legacy::game_over_trigger()) {
	case GAME_OVER_EXPLOSION:
		LastStartWTRACK(ST_GAMEOVER);
		break;
	case GAME_OVER_INFERNAL_LOCKED:
		LastStartWTRACK(ST_THEEND);
		break;
	case GAME_OVER_SPOBS_LOCKED:
		LastStartWTRACK(ST_THEEND);
		break;
	case GAME_OVER_ALL_LOCKED:
		LastStartWTRACK(ST_THEEND_DOUBLE);
		break;
	case GAME_OVER_LUCKY:
		LastStartWTRACK(ST_INTRO);
		break;
	case GAME_OVER_LAMPASSO:
		LastStartWTRACK(ST_GAMEOVER);
		break;
	case GAME_OVER_ABORT:
		LastStartWTRACK(ST_INTRO);
		break;
	case GAME_OVER_NETWORK:
		break;
	}
	vangers::legacy::game_over_trigger() = -1;
#endif
	_MEM_STATISTIC_("AFTER SHOW IMAGE RTO INIT -> ");
}

static void DrawStartupVideoFrame(void *avi) {
	const int canvas_width = XGR_MAXX;
	const int canvas_height = XGR_MAXY;
	const int video_width = AVIwidth(avi);
	const int video_height = AVIheight(avi);

	int output_width = canvas_width;
	int output_height = (video_height * canvas_width + video_width / 2) / video_width;
	if (output_height > canvas_height) {
		output_height = canvas_height;
		output_width = (video_width * canvas_height + video_height / 2) / video_height;
	}

	const int x = (canvas_width - output_width) / 2;
	const int y = (canvas_height - output_height) / 2;

	XGR_Obj.fill(0);
	XGR_Obj.clear_2d_surface();
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	AVIPrepareFrame(avi);
	AVIDrawFrame(
		avi, x, y, XGR_MAXX, XGR_Obj.get_2d_rgba_render_buffer(), 1.0f, output_width, output_height
	);
}

void ShowAviRTO::Init(int id) {
	XGR_Obj.set_is_scaled_renderer(false);
	XGR_MouseHide();
	aviBuf = NULL;
	ShowImageMouseFlag = 0;
	ShowImageKeyFlag = 0;

	set_key_handlers(&ShowImageKeyPress, NULL);
	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, ShowImageMousePress);
	XGR_MouseSetPressHandler(XGM_RIGHT_BUTTON, ShowImageMousePress);

	if (AVIopen(fileNames[curFile], AVI_NODRAW | AVI_NOPALETTE, 0, &aviBuf)) {
		AVIplay(aviBuf, 0, 0);
		DrawStartupVideoFrame(aviBuf);
	} else {
		XGR_Obj.fill(0);
		XGR_Obj.clear_2d_surface();
		XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	}
	_MEM_STATISTIC_("AFTER SHOW IMAGE RTO INIT -> ");
}

int ShowImageRTO::Quant(void) {
	int ret_flag = 1;
#ifdef SHOW_IMAGES
	LastSoundQuant();
	if (Flags[curFile] & IMG_RTO_SHOW_TEXT) {
		ret_flag = aciTextQuant();
	} else {
		if (!(Flags[curFile & IMG_RTO_CDTRACK_TIME])) {
			if ((count + 10000) > CLOCK()) {
				ret_flag = 0;
			}
		} else
			ret_flag = 0;

		if (ShowImageKeyFlag || ShowImageMouseFlag) {
			ret_flag = 1;
		}
	}
#endif
	if (ret_flag) {
		curFile++;
		if (curFile >= numFiles)
			return NextID;
	} else {
		return 0;
	}

	return ID;
}

int ShowAviRTO::Quant(void) {
	if (aviBuf && !ShowImageKeyFlag && !ShowImageMouseFlag) {
		DrawStartupVideoFrame(aviBuf);

		if (!AVIisFinished(aviBuf))
			return 0;
	}

	curFile++;
	if (curFile >= numFiles)
		return NextID;

	return ID;
}

void ShowImageRTO::Finit(void) {
	XGR_Obj.set_is_scaled_renderer(false);
#ifdef SHOW_IMAGES
	char *pal;
	pal = new char[768];
	i_slake_pal((unsigned char *)pal, 32);
	delete[] pal;

	if (imageData)
		delete imageData;
#endif
	_MEM_STATISTIC_("AFTER SHOW IMAGE RTO 4 FINIT -> ");
}

void ShowAviRTO::Finit(void) {
	if (aviBuf) {
		AVIstop(aviBuf);
		AVIclose(aviBuf);
		aviBuf = NULL;
	}
	XGR_Obj.fill(0);
	XGR_Obj.clear_2d_surface();
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	XGR_Obj.set_is_scaled_renderer(false);
	_MEM_STATISTIC_("AFTER SHOW IMAGE RTO 4 FINIT -> ");
}

void set_map_to_fullscreen() {
	curGMap->change(XGR_MAXX / 2, XGR_MAXY / 2, 0, XGR_MAXX / 2, XGR_MAXY / 2);
	vangers::legacy::redraw() = 1;

	COMPAS_RIGHT = DEFAULT_COMPAS_RIGHT;
}

void set_map_to_ibs(ibsObject *ibs) {
	if (XGR_Obj.get_screen_scale_x() == 1) {
		curGMap->change(ibs->SideX, ibs->SideY, 0, ibs->CenterX, ibs->CenterY);
		vangers::legacy::redraw() = 1;

		COMPAS_RIGHT = DEFAULT_COMPAS_RIGHT;
	} else {
		set_map_to_fullscreen();
		COMPAS_RIGHT = HD_COMPAS_RIGHT;
	}
}

#ifdef SCREENSHOT
void shotFlush(void) {
	static int curShotNumber;

	XBuffer out_buf;

	while (true) {
		XBuffer buf;
		buf < "Vangers";
		if (curShotNumber < 1000)
			buf < "0";
		if (curShotNumber < 100)
			buf < "0";
		if (curShotNumber < 10)
			buf < "0";
		buf <= curShotNumber;

		buf < ".bmp";
		std::fstream filestr(buf.GetBuf(), std::ios::in);
		if (!filestr.is_open()) {
			out_buf < buf.GetBuf();
			break;
		}
		filestr.close();
		curShotNumber++;
	}
	std::cout << "ScreenShot name:" << out_buf.GetBuf() << std::endl;
	SDL_Surface *screenshotSurface = XGR_Obj.get_screenshot();
	if (!screenshotSurface) {
		std::cerr << "Screenshot failed: " << SDL_GetError() << std::endl;
		return;
	}
	if (!SDL_SaveBMP(screenshotSurface, out_buf.GetBuf()))
		std::cerr << "Screenshot save failed: " << SDL_GetError() << std::endl;
	SDL_DestroySurface(screenshotSurface);
}
#endif

#ifdef MEMORY_STATISTICS
// const MEMPTR_MAX = 1 << 15;
const int MEMPTR_MAX = 1 << 23;
void *memPtr[MEMPTR_MAX];
int memSize[MEMPTR_MAX];
int memId[MEMPTR_MAX];
int memNcnt, memDcnt;

void *operator new(unsigned int sz) {
	if (!sz)
		return NULL;
	void *p = malloc(sz);
	if (memStart) {
		memPtr[memIndex] = p;
		memSize[memIndex] = sz;
		memId[memIndex] = memNcnt;
		if (++memIndex == MEMPTR_MAX)
			ErrH.Abort("memStat: overflow");
		memQ += sz;
		//		fmem < "new:\t\t" <= sz < "\t\ttotal:\t\t" <= memQ < "\t\t" <= memNcnt < "\r\n";
		memNcnt++;
	}
	return p;
}

void operator delete(void *p) {
	int i;
	if (memStart) {
		for (i = 0; i < memIndex; i++)
			if (memPtr[i] == p) {
				memQ -= memSize[i];
				break;
			}
		if (i < memIndex) {
			//			fmem < "delete:\t\t" <= memSize[i] < "\t\ttotal:\t\t" <= memQ < "\t\t" <=
			// memDcnt < "\r\n";
			memDcnt++;
			memPtr[i] = NULL;
			memSize[i] = 0;
		}
	}
	free(p);
}

void memstatInit(void) {
	//	static int log = 1;
	//	if(log){ log--; return; }
	memset(memPtr, 0, MEMPTR_MAX * sizeof(void *));
	memset(memSize, 0, MEMPTR_MAX * sizeof(int));
	memIndex = 0;
	memStart = 1;
	memNcnt = memDcnt = 0;
}

void memstatDumpLeak(void) {
	if (!memStart)
		return;
	for (int i = 0; i < memIndex; i++)
		if (memPtr[i]) {
			fmem < "leak:\t\t" <= memId[i] < "\t\tsize: " <= memSize[i] < "\r\n";
		}
	memStart = 0;
}
#endif

void LoadingMessage(int flush) {
	if (flush) {
		char col255[3] = {60, 40, 0};
		XGR_SetPal(col255, 255, 1);
		char col0[3] = {0, 0, 0};
		XGR_SetPal(col0, 0, 1);
		XGR_Fill(0);
	}
	char *str = getRC();
	sysfont.draw(8, XGR_MAXY - 35, (unsigned char *)str, 255, -1);
	XBuffer buf;
	if (lang() == RUSSIAN) {
		buf < Convert(zSTR_LOADING_800_RU);
	} else if (lang() == GERMAN) {
		if (XGR_MAXX == 800)
			buf < "(C)1997-2014. Alle Rechte vorbehalten. Release Version 1.3. Gleich geht's "
				  "weiter...";
		else
			buf < "Spiel wird geladen. Gleich geht's weiter...";
	} else {
		buf < "(C)1997-2014 All Rights Reserved. Release Version 1.3 Loading. Please wait...";
	}
	int len = MAX(strlen(str), strlen(buf.GetBuf()));
	sysfont.draw(8, XGR_MAXY - 20, (unsigned char *)(buf.GetBuf()), 255, -1);
	XGR_LineTo(8, XGR_MAXY - 45, len * 8 + 5 + 16, 2, 255);
	XGR_LineTo(8 + len * 8 + 11, XGR_MAXY - 45 - 7, 2 * 7, 3, 255);
	// if(flush){
	//	XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	// }
}

void theEND(void) {
	EffectsOff();
	// if(XGR_MAXX != 800)
	//	if(XGR_ReInit(800,600,emode)) ErrH.Abort(ErrorVideoMss);
#ifdef ISCREEN
//	if(Dead) ShowImage("resource\\iscreen\\bitmap\\corpse.bmp");
//	ShowImage("resource\\iscreen\\bitmap\\email.bmp");
#endif
}

void sqFont::init(void *d) {
	char *p = (char *)d;
	memcpy(this, p, 8);
	data = new void *[num];
	for (int i = 0; i < num; i++)
		data[i] = p + 8 + sy * i;
}

void sqFont::draw(int x, int y, unsigned char *s, int fore, int back) {
	while (*s) {
		drawchar(x, y, *s, fore, back);
		s++;
		x += sx;
	}
}

void sqFont::drawtext(int x, int y, char *s, int fore, int back) {
	char c;
	int i = x;
	while ((c = *s) != 0) {
		switch (c) {
		default:
			drawchar(i, y, *s, fore, back);
			i += sx;
			break;
		case '\n':
			y += sy;
			i = x;
			break;
		case '\t':
			i += 4 * sx;
			break;
		}
		s++;
	}
}

void sqFont::drawchar(int x, int y, int ch, int fore, int back) {
	if (x < 0 || y < 0 || x + sx >= XGR_MAXX || y + sy >= XGR_MAXY)
		return;
	unsigned char *p = (unsigned char *)data[ch];
	int i, j, m;
	for (j = 0; j < sy; j++)
		for (i = 0, m = 1 << sx; i < sx; i++, m >>= 1) {
			if (p[j] & m)
				XGR_SetPixel(x + i, y + j, fore);
			else if (back != -1)
				XGR_SetPixel(x + i, y + j, back);
		}
}

void rtoSetNextID(int id, int next) {
	BaseRTO *p = (BaseRTO *)xtGetRuntimeObject(id);
	if (p)
		p->SetNext(next);
}

void rtoSetFlag(int id, int fl) {
	BaseRTO *p = (BaseRTO *)xtGetRuntimeObject(id);
	if (p)
		p->SetFlag(fl);
}

void rtoClearFlag(int id, int fl) {
	BaseRTO *p = (BaseRTO *)xtGetRuntimeObject(id);
	if (p)
		p->ClearFlag(fl);
}

ShowImageRTO::ShowImageRTO(void) {
	int i;
	ID = RTO_SHOW_IMAGE_ID;
	Timer = RTO_IMAGE_TIMER;
	numFiles = 0;

	imageData = NULL;

	Flags = new int[RTO_SHOW_IMAGE_MAX];
	memset(Flags, 0, sizeof(int) * RTO_SHOW_IMAGE_MAX);

	fileNames = new char *[RTO_SHOW_IMAGE_MAX];
	for (i = 0; i < RTO_SHOW_IMAGE_MAX; i++)
		fileNames[i] = new char[256];
}

ShowAviRTO::ShowAviRTO(void) {
	ID = RTO_SHOW_AVI_ID;
	Timer = RTO_IMAGE_TIMER;
	aviBuf = NULL;
}

void SetupPath(void) {
#if defined(BETA_TESTING) || defined(CDCHECK)
	char *path = getVideoPath();
	if (!path)
		ErrH.Abort("Software is NOT properly installed. Please, reinstall the Game!");
	strcat(path, "\\");
	vangers::legacy::video_path() = path;
#endif
}

char *getRC(void) {
#ifdef _DEMO_
	return "VANGERS Cover Demo (c)1997-98 All Rights Reserved";
#else
#	ifdef BETA_TESTING
	static char *str = getOwner();
	if (!str)
		ErrH.Abort("Software is NOT properly registered. Please, address to developers!");
	return str;
#	else
	static XBuffer b(128);
	b.init();
	const char *sub[6] = {"The Vandals and the Heroes of the Bouillon of Spawn...",
		"The Fitters of the Emmet Cults...",
		"The Mechanix of Own Fate...",
		"The Hearse-Riders of the Cursed Crossroads...",
		"Exodus to Otherworld...",
		"One for the Road..."};
	if (lang() == RUSSIAN) {
		b < ConvertUTF8("Vangers: ");
		b < ConvertUTF8(sub[realRND(5)]);
	} else {
		b < "VANGERS: ";
		b < sub[realRND(6)];
	}
	return b.GetBuf();
#	endif
#endif
}

void GameTimerON_OFF(void) {
	GameQuantRTO *p = (GameQuantRTO *)xtGetRuntimeObject(RTO_GAME_QUANT_ID);
	if (!p)
		return;
	if (!p->Timer) {
		p->SetTimer(vangers::legacy::rto_game_quant_timer());
	} else
		p->SetTimer(0);
}

void ShowImageMousePress(int fl, int x, int y) {
	ShowImageMouseFlag = 1;
}

void ShowImageKeyPress(SDL_Event *k) {
	ShowImageKeyFlag = 1;
}

bool SetAchievement(std::string name) {
	std::cout << "Set achievement:" << name << std::endl;
	return true;
}
