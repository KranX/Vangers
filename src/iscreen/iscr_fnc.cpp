/* ---------------------------- INCLUDE SECTION ----------------------------- */

#include "../global.h"
#include "../settings/settings.h"
#include "../sound/hsound.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#include "../network.h"
#include "../legacy/legacy_state.h"
#include "../xgamepad.h"

#include "i_str.h"
#include "ivmap.h"
#include "iworld.h"

#include "../settings/text_encoding.h"
#include "../ui/iscreen_source.h"
#include "../ui/screen_capture.h"
#include "../ui/ui_content.h"
#include "hfont.h"
#include "i_mem.h"
#include "ikeys.h"
#include "iscreen.h"
#include "settings_adapter.h"

#include "controls.h"

#include "ext_evnt.h"

#include "../actint/a_consts.h"
#include "../actint/actint.h"
#include "../actint/item_api.h"

#include "../actint/mlconsts.h"
#include "../actint/mlstruct.h"

#include "../actint/aci_evnt.h"
#include "../actint/aci_scr.h"
#include "../actint/acsconst.h"

#include "../uvs/diagen.h"

#include "../sound/hmusic.h"
#include "../sound/hsound.h"

#ifdef _NT
#	define EXTQUIT_VERIFY        \
		if (XWaitWhileInactive()) \
			ErrH.Exit();
#else
#	define EXTQUIT_VERIFY
#endif

// #define CLOCK() 	(SDL_GetTicks())*18/1000)

/* ----------------------------- EXTERN SECTION ----------------------------- */

#ifdef _ACI_ESCAVE_DEBUG_
extern int aci_dgMoodNext;
#endif

extern iStringElement **iControlsStr;






extern int aciML_ToolzerON;
extern int aciLoadLog;
extern int aciBreathFlag;


extern int ExclusiveLog, DIBLog;
extern int actintLowResFlag;
extern int actintActiveFlag;

extern int acsScreenID;

extern int aciEscaveEntryInput;
extern char *aci_iScreenID;
bool iShopActIntLayoutActive();
bool iDialogActIntLayoutActive();
extern bool aciDialogTestSuppressMlExit;




extern bool autoconnect;
extern char *autoconnectHost;
extern unsigned short autoconnectPort;
extern bool autoconnectJoinGame;
extern int autoconnectGameID;

/* --------------------------- PROTOTYPE SECTION ---------------------------- */

int iGetEscaveTime(void);

void aciVMapPrepare(void);

void iPrepareHallOfFame(void);
void iBlockGamepadOption(int mode);
void iInitProxyOptions(void);
// #define iMOVE_MOUSE_OBJECTS

#ifdef iMOVE_MOUSE_OBJECTS
iScreenObject *iGetScreenObj(int x, int y);
void iShowObjCoords(iScreenObject *p);
void iMoveMouseObj(int dx, int dy);
void iWriteScreenSummary(void);
#endif

iListElement *iGetObject(const char *scr, const char *obj);

void aciAutoSave(void);

void shotFlush(void);
void acsDumpScreenState(const char *path);
void acsClosePauseScreen(void);
#ifdef VANGERS_SCRIPTING
bool iStartPauseLayoutUI();
int iQuantPauseLayoutUI();
void iStopPauseLayoutUI();
bool iStartSaveLayoutUI();
int iQuantSaveLayoutUI();
void iStopSaveLayoutUI();
void iRestartEscaveLayoutUI();
void iPauseTestKey(int scancode);
void iPauseTestClick(int x, int y);
void iSaveTestKey(int scancode);
void iSaveTestClick(int x, int y);
void iSaveTestText(const char *text);
#endif
void iGetIP(void);

void iInitStrings(void);
void iInitKeepOptions(void);
void iKeepCleanUp(void);
int GetKeepSpace(void);
void KeepCleanUp(void);

void aLoadFonts32(void);

void iPrepareResults(void);
void iPreparePlayerResults(int id);
void iCreateServer(void);

void iChatInit(void);
void iChatQuant(int flush = 0);
void iChatFinit(void);
void iChatKeyQuant(SDL_Event *k);
void iChatMouseQuant(int x, int y, int bt);

void iSoundQuant(int value = 0);

void iPrepareSaveNames(void);
void iInitServersList();
void iUpdateServersList();
void iServersListUp();
void iServersListDown();
void iConnect2Server(void);
static void iArmConnectCancel(void);
static void iDisarmConnectCancel(void);
void iInitControlKey(int id, int num);
void iDeleteControl(int vkey, int id);
void iDeleteControlKey(int id, int num);
void iUpdateMultiGameName(void);
void iSetMultiGameParameters(void);
void iGetMultiGameParameters(void);
void iLockMultiGameParameters(void);
void iUnlockMultiGameParameters(void);
ServerFindChain *iGetCurServer(void);

void SetSoundVolume(int);
void EffectsOff(void);
void iSetFPS(int state);

int acsQuant(void);
void acsHandleExtEvent(int code, int data0 = 0, int data1 = 0, int data2 = 0);

void ipal_init(unsigned char *p);
void ipal_iter(int r);

void iKeyTrap(int k);

static int gamepad_menu_navigation_code(SDL_GamepadButton button);
static bool gamepad_shop_active();
static bool gamepad_shop_menu_active();
static int gamepad_shop_back_code();
static int gamepad_shop_category_code(SDL_GamepadButton button);

void iInitMultiGames(void);

void aci_setMatrixBorder(void);
void aci_setScMatrixBorder(void);

void aciSet_aMouse(void);
void aciSet_iMouse(void);

void aciShowLocationPicture(void);
void aciShowLocation(void);
void aciHideLocation(void);

void aciCloseGate(void);
void aciOpenGate(void);

void aciSwapMatrices(void);
void aciCancelMatrix(void);
void aciShowScMatrix(void);

#ifdef _LEGACY_VS_DEBUG
void aciChangeMouseItem(void);
void iMapShot(void);
#endif

void iShopForcedExit(void);
void iLockShop(void);
void iUnlockShop(void);

void put_fon(int x, int y, int sx, int sy, unsigned char *buf);
void get_fon(int x, int y, int sx, int sy, unsigned char *buf);

void loadMouseFrames(void);

void scale_buf(int sx, int sy, int sc, unsigned char *p, unsigned char *p1);
void put_buf(
	int x,
	int y,
	int sx,
	int sy,
	unsigned char *buf,
	unsigned char *mask,
	int lev,
	int hide_mode
);
void put_level(int x, int y, int sx, int sy, int lev);
void get_buf(int x, int y, int sx, int sy, uchar *buf);
void get_col_buf(int x, int y, int sx, int sy, uchar *buf);
void iPutStr(
	int x,
	int y,
	int fnt,
	unsigned char *str,
	int mode,
	int scale,
	int space,
	int level,
	int hide_mode
);
int iStrLen(char *p, int f, int space);
void ivMapPrepare(void);
void InitScreenFonts(void);
void LoadingMessage(int flush = 0);

void put_map(int x, int y, int sx, int sy);

void i_get_scrfon(int x, int y, int sx, int sy, unsigned char *buf);
void i_put_scrfon(int x, int y, int sx, int sy, unsigned char *buf);
void i_mem_putspr(int x, int y, int sx, int sy, unsigned char *buf);
void mem_putspr(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int bsy,
	unsigned char *src,
	unsigned char *dest
);

void iInit(void);
void map_init(void);
void init_hfonts(void);
void free_hfonts(void);
void InitScreenFonts(void);

void i_preExtQuant(void);
void i_postExtQuant(void);

void RegisterValues(void);
void iPrepareOptions(void);
void iregRender(int x0, int y0, int x1, int y1);

void MS_init(void);

void recorder_synchro(unsigned int frame);
void KeyCenter(SDL_Event *key);

void i_getpal(unsigned char *p);

void aci_iScreenQuant(void);

void i_slake_pal(unsigned char *p, int delta);
void i_evince_pal(unsigned char *p, int delta);

void iSaveData(void);
void iLoadData(void);
void iSaveControls(void);
void iLoadControls(void);

void aciSaveData(void);
void aciLoadData(void);

void uvsQuant(void);

void iMS_LeftPress(int, int, int);
void iMS_LeftUnpress(int, int, int);
void iMS_RightPress(int, int, int);
void iMS_RightUnpress(int, int, int);
void iMS_Movement(int, int, int);

void aMS_LeftPress(int, int, int);
void aMS_LeftUnpress(int, int, int);
void aMS_RightPress(int, int, int);
void aMS_RightUnpress(int, int, int);
void aMS_Movement(int, int, int);

#ifdef _LEGACY_VS_DEBUG
void aciResizeItem(double delta);
#endif

void iSecondInit(void);

/* --------------------------- DEFINITION SECTION --------------------------- */

const int iFRAME_CYCLE = 10;

uchar *iscrPal;

const char *CurServerName = "Server";
const char *CurPlayerName = "Vanger";


int iForcedExitFlag = 0;
int iTheEND = 0;

int iFrameCount = 0;


int iScreenLog = 0;

int iMultiFlag = 0;

short MouseSizeX = 0;
short MouseSizeY = 0;
short MouseSize = 0;
unsigned char *MouseFrames;

int MouseSize2 = 0;

short aMouseSizeX = 0;
short aMouseSizeY = 0;
short aMouseSize = 0;
unsigned char *aMouseFrames;


int iStartupLog = 0;
int iPause = 0;

int iEndGameFlag = 0;

int iEscaveTimer = 0;

#ifdef _LEGACY_VS_DEBUG
int iTimerLog = 1;

int iEscaveShotCount = 0;
int iEscaveShopShotCount = 0;
int iMainMenuShotCount = 0;
#endif



int iSlotNumber = 0;
int iCDTrackLog = 0;

int iFirstServerSearch = 0;
int iCurServer = 0;
ServerFindChain *iFirstServerPtr;

XBuffer *iResBuf;

const char *iSTR_WORLD_NONE_CHAR = iSTR_WORLD_NONE_CHAR1;
const char *iSTR_WORLD_FOSTRAL_CHAR = iSTR_WORLD_FOSTRAL_CHAR1;
const char *iSTR_WORLD_GLORX_CHAR = iSTR_WORLD_GLORX_CHAR1;
const char *iSTR_WORLD_NECROSS_CHAR = iSTR_WORLD_NECROSS_CHAR1;
const char *iSTR_WORLD_XPLO_CHAR = iSTR_WORLD_XPLO_CHAR1;
const char *iSTR_WORLD_KHOX_CHAR = iSTR_WORLD_KHOX_CHAR1;
const char *iSTR_WORLD_BOOZEENA_CHAR = iSTR_WORLD_BOOZEENA_CHAR1;
const char *iSTR_WORLD_WEEXOW_CHAR = iSTR_WORLD_WEEXOW_CHAR1;
const char *iSTR_WORLD_HMOK_CHAR = iSTR_WORLD_HMOK_CHAR1;
const char *iSTR_WORLD_THREALL_CHAR = iSTR_WORLD_THREALL_CHAR1;
const char *iSTR_WORLD_ARK_A_ZNOY_CHAR = iSTR_WORLD_ARK_A_ZNOY_CHAR1;
const char *iSTR_COLOR_GREEN_CHAR = iSTR_COLOR_GREEN_CHAR1;
const char *iSTR_COLOR_ORANGE_CHAR = iSTR_COLOR_ORANGE_CHAR1;
const char *iSTR_COLOR_BLUE_CHAR = iSTR_COLOR_BLUE_CHAR1;
const char *iSTR_COLOR_YELLOW_CHAR = iSTR_COLOR_YELLOW_CHAR1;
const char *iSTR_COLOR_RED_CHAR = iSTR_COLOR_RED_CHAR1;
const char *iSTR_COLOR_WHITE_CHAR = iSTR_COLOR_WHITE_CHAR1;
const char *iSTR_COLOR_GRAY_CHAR = iSTR_COLOR_GRAY_CHAR1;
const char *iSTR_COLOR_BLACK_CHAR = iSTR_COLOR_BLACK_CHAR1;
const char *iSTR_COLOR_CAMOUFLAGE_CHAR = iSTR_COLOR_CAMOUFLAGE_CHAR1;
const char *iSTR_COLOR_PATROL_CHAR = iSTR_COLOR_PATROL_CHAR1;
const char *iSTR_MUTE_ALL = iSTR_MUTE_ALL1;
const char *iSTR_CLEAR_LOG = iSTR_CLEAR_LOG1;
const char *iSTR_BACKGROUND = iSTR_BACKGROUND1;
const char *iSTR_LEAVE_CHAT = iSTR_LEAVE_CHAT1;
const char *iSTR_All = iSTR_All1;
const char *iSTR_Yellow = iSTR_Yellow1;
const char *iSTR_Orange = iSTR_Orange1;
const char *iSTR_Blue = iSTR_Blue1;
const char *iSTR_Green = iSTR_Green1;
const char *iSTR_Red = iSTR_Red1;
const char *iSTR_White = iSTR_White1;
const char *iSTR_Gray = iSTR_Gray1;
const char *iSTR_Black = iSTR_Black1;
const char *iSTR_Camouflage = iSTR_Camouflage1;
const char *iSTR_Patrol = iSTR_Patrol1;
const char *iSTR_CleanUp = iSTR_CleanUp1;
const char *iSTR_SpaceInUse = iSTR_SpaceInUse1;
const char *iSTR_MBytes = iSTR_MBytes1;
const char *iSTR_MP_Kills = iSTR_MP_Kills1;
const char *iSTR_MP_Deaths = iSTR_MP_Deaths1;
const char *iSTR_MP_DeathTimeMin = iSTR_MP_DeathTimeMin1;
const char *iSTR_MP_DeathTimeMax = iSTR_MP_DeathTimeMax1;
const char *iSTR_MP_Kills_rate = iSTR_MP_Kills_rate1;
const char *iSTR_MP_Deaths_rate = iSTR_MP_Deaths_rate1;
const char *iSTR_MP_Ware01_Delivery = iSTR_MP_Ware01_Delivery1;
const char *iSTR_MP_Ware02_Delivery = iSTR_MP_Ware02_Delivery1;
const char *iSTR_MP_Min_delivery_time = iSTR_MP_Min_delivery_time1;
const char *iSTR_MP_Max_delivery_time = iSTR_MP_Max_delivery_time1;
const char *iSTR_MP_StolenWares = iSTR_MP_StolenWares1;
const char *iSTR_MP_Wares_lost = iSTR_MP_Wares_lost1;
const char *iSTR_MP_Total_time = iSTR_MP_Total_time1;
const char *iSTR_MP_Min_checkpoint_time = iSTR_MP_Min_checkpoint_time1;
const char *iSTR_MP_Max_checkpoint_time = iSTR_MP_Max_checkpoint_time1;
const char *iSTR_MP_1st_part_delivery = iSTR_MP_1st_part_delivery1;
const char *iSTR_MP_2nd_part_delivery = iSTR_MP_2nd_part_delivery1;
const char *iSTR_MP_Mechos_frame = iSTR_MP_Mechos_frame1;
const char *iSTR_MP_Mechos_assembled_in = iSTR_MP_Mechos_assembled_in1;
const char *iSTR_NONE = iSTR_NONE1;
const char *iSTR_EMPTY_SLOT = iSTR_EMPTY_SLOT1;
const char *iSTR_Checkpoints_Number = iSTR_Checkpoints_Number1;
const char *iSTR_DefaultPassword = iSTR_DefaultPassword1;

#ifdef iMOVE_MOUSE_OBJECTS
#endif

int iProxyTerrFlag = 0;
int iProxyServerStrTerr = -1;
int iProxyServerTerr = -1;
int iProxyPortStrTerr = -1;
int iProxyPortTerr = -1;

int iProxyUsage = 0;
char *iProxyServer = NULL;
int iProxyPort = 1080;
int iServerPort = 2197;

void init_hfonts(void) {
	int i;
	XBuffer XBuf;
	if (!vangers::legacy::hfont_table()) {
		vangers::legacy::hfont_table() = new HFont *[vangers::legacy::num_fonts()];
		for (i = 0; i < vangers::legacy::num_fonts(); i++) {
			XBuf.init();
			XBuf < "resource/iscreen/fonts/hfont";
			if (i < 10)
				XBuf < "0";
			XBuf <= i < ".fnh";
			vangers::legacy::hfont_table()[i] = new HFont;
			vangers::legacy::hfont_table()[i]->load(XBuf.GetBuf());
		}
	}
}

void free_hfonts(void) {
	int i;
	for (i = 0; i < vangers::legacy::num_fonts(); i++)
		delete vangers::legacy::hfont_table()[i];
	delete[] vangers::legacy::hfont_table();
	vangers::legacy::hfont_table() = NULL;
}

#define I_TIME_DELTA 1

void iInit(void) {
	if (!vangers::legacy::first_init()) {
		loadMouseFrames();
		InitScreenFonts();
		iResBuf = new XBuffer(2048);
		aLoadFonts32();

		iInitStrings();
	}

	if (!vangers::legacy::first_init()) {
		std::string source_error;
		if (!vangers::ui::LoadSourceIScreen(lang() == RUSSIAN, &source_error)) {
			std::cerr << "source iScreen failed: " << source_error << '\n';
			ErrH.Abort("source iScreen failed");
		}
	}

	if (vangers::legacy::first_init()) {
		vangers::legacy::iscreen_dispatcher()->flags &= ~SD_EXIT;
		vangers::legacy::iscreen_dispatcher()->ret_val = 0;
	}

	ivMapPrepare();
#ifndef _ACI_SKIP_MAINMENU_
	map_init();
#endif

	XStream ff("resource/iscreen/mainmenu.pal", XS_IN);
	iscrPal = new uchar[768];
	ff.read(iscrPal, 768);

	ipal_init(iscrPal);

	iScreenLog = 1;
}

static void set_mouse_impl(bool preserve_state) {
	const bool was_init = preserve_state && (XGR_MouseObj.flags & XGM_INIT) != 0;
	const bool was_visible = (XGR_MouseObj.flags & XGM_VISIBLE) != 0;
	int x = XGR_MAXX / 2;
	int y = XGR_MAXY / 2;
	if (was_init) {
		x = XGR_MouseObj.PosX + XGR_MouseObj.SpotX;
		y = XGR_MouseObj.PosY + XGR_MouseObj.SpotY;
	}

	XGR_MouseInit(x, y, MouseSizeX, MouseSizeY, MouseSize, MouseFrames);

	XGR_MouseSetSpot(MouseSizeX / 2, 0);
	XGR_MouseSetPos(x, y);
	XGR_MouseSetSeq(0, 0, XGM_NONE, 0);
	if (was_init && !was_visible) {
		XGR_MouseHide();
	}

	vangers::legacy::mouse_x() = XGR_MouseObj.PosX + XGR_MouseObj.SpotX;
	vangers::legacy::mouse_y() = XGR_MouseObj.PosY + XGR_MouseObj.SpotY;
	vangers::legacy::mouse_l_press_flag() = 0;
	vangers::legacy::mouse_r_press_flag() = 0;
}

void set_mouse(void) {
	set_mouse_impl(false);
}

// TEST stalkerg
void iPreInitFirst() {
	if (!vangers::legacy::first_init()) {
		vangers::legacy::act_int_dispatcher()->i_init();
	}
	iSecondInit();

	iScreen *p;
	if (vangers::legacy::act_int_log()) {
		p = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(aci_iScreenID);
		if (!p)
			ErrH.Abort("Bad aci_iScreenID...");
		vangers::legacy::iscreen_dispatcher()->curScr = p;
		if (vangers::legacy::network_on()) {
			iEscaveTimer = -1;
			iEndGameFlag = 0;
		}
	} else {
#ifndef _ACI_SKIP_MAINMENU_
		vangers::legacy::ev_line_id() = 0;
		vangers::legacy::iscreen_dispatcher()->init_texts();
		if (iMultiFlag) {
			vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("MultiGame Results screen");
			iPrepareResults();
			iMultiFlag = 0;
			iEndGameFlag = 1;
		} else
			vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(vangers::legacy::iscreen_dispatcher()->t_scrID);
#endif
	}
	iInitControls();

	vangers::legacy::screen_offs() = vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs;

#ifdef _ACI_SKIP_MAINMENU_
	if (vangers::legacy::act_int_log()) {
#endif
		init_hfonts();
		if (!vangers::legacy::act_int_log())
			vangers::legacy::iscreen_dispatcher()->prepare();
		vangers::legacy::iscreen_dispatcher()->curScr->prepare();
		vangers::legacy::iscreen_dispatcher()->alloc_mem();

#ifdef _ACI_SKIP_MAINMENU_
	}
#endif

	if (!vangers::legacy::first_init()) {
		RegisterValues();
		iPrepareOptions();
	}
}

void iQuantFirst(void) {
	init_hfonts();

	if (!vangers::legacy::first_init()) {
		RegisterValues();
		iPrepareOptions();

#ifndef _ACI_SKIP_MAINMENU_
		iSetOptionValueCHR(iPLAYER_NAME2, (lang() == RUSSIAN ? "‚ ­ЈҐа" : "Vanger"));
		iSetOptionValueCHR(iPLAYER_PASSWORD, iSTR_DefaultPassword);
		iSetOptionValueCHR(iHOST_NAME, "v5.vangers.net");
		iSetOptionValueCHR(iSERVER_NAME, iSTR_NONE);
		iSetOptionValueCHR(iPROXY_SERVER, "192.1.1.1");
		iSetOptionValueCHR(iPROXY_PORT, "1080");
		iSetOptionValueCHR(iSERVER_PORT, "2197");
		iGetIP();
#endif
		iInitMultiGames();

		CurServerName = iGetOptionValueCHR(iSERVER_NAME);
		CurPlayerName = iGetOptionValueCHR(iPLAYER_NAME2);
	}

	iScreen *p;
	if (vangers::legacy::act_int_log()) {
		p = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(aci_iScreenID);
		if (!p)
			ErrH.Abort("Bad aci_iScreenID...");
		vangers::legacy::iscreen_dispatcher()->curScr = p;
		if (vangers::legacy::network_on()) {
			iEscaveTimer = -1;
			iEndGameFlag = 0;
		}
	} else {
#ifndef _ACI_SKIP_MAINMENU_
		vangers::legacy::ev_line_id() = 0;
		vangers::legacy::iscreen_dispatcher()->init_texts();
		if (iMultiFlag) {
			vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("MultiGame Results screen");
			iPrepareResults();
			iMultiFlag = 0;
			iEndGameFlag = 1;
		} else if (autoconnect) {
			vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("iSearch server screen");
			iArmConnectCancel();
			avaible_servers.find_servers_in_the_internet(autoconnectHost, autoconnectPort);
			iDisarmConnectCancel();
			if (avaible_servers.size() > 0) {
				iFirstServerPtr = avaible_servers.first();
				iCurServer = 0;
				iInitServersList();
				if (autoconnectJoinGame) {
					auto serverPtr = iFirstServerPtr;
					int serverId = 0;
					while (serverPtr) {
						if (serverPtr->game_ID == autoconnectGameID)
							break; // game match or new game
						if (serverPtr->game_ID && autoconnectGameID < 0)
							break; // first existent game
						serverPtr = serverPtr->next;
						serverId++;
					}
					if (serverPtr) {
						vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen");
						iLoadData();
						iHandleExtEvent(iEXT_CHOOSE_SERVER, serverId);
						iHandleExtEvent(iEXT_CONNECT, 0);
						if (vangers::legacy::ev_line_id() == 1) {
							vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Failed screen");
						} else if (vangers::legacy::ev_line_id() == 2) {
							iHandleExtEvent(iEXT_CHECK_SERVER_CONFIG, 0);
							if (vangers::legacy::ev_line_id() == 3) {
								vangers::legacy::iscreen_dispatcher()->curScr =
									(iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Server Info screen");
							} else if (vangers::legacy::ev_line_id() == 4) {
								vangers::legacy::iscreen_dispatcher()->curScr =
									(iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Server Config screen");
							}
						} else if (vangers::legacy::ev_line_id() == 100) {
							vangers::legacy::iscreen_dispatcher()->curScr =
								(iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen");
						}
					}
				}
			}
		} else
			vangers::legacy::iscreen_dispatcher()->curScr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object(vangers::legacy::iscreen_dispatcher()->t_scrID);
#endif
	}
	iInitControls();

	vangers::legacy::screen_offs() = vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs;

#ifdef _ACI_SKIP_MAINMENU_
	if (vangers::legacy::act_int_log()) {
#endif
		if (!vangers::legacy::act_int_log())
			vangers::legacy::iscreen_dispatcher()->prepare();
		vangers::legacy::iscreen_dispatcher()->curScr->prepare();
		vangers::legacy::iscreen_dispatcher()->alloc_mem();

#ifdef _ACI_SKIP_MAINMENU_
	}
#endif

	aciSet_iMouse();

	KBD_init();
	MS_init();
	XGR_MouseHide();

#ifdef _ACI_SKIP_MAINMENU_
	if (vangers::legacy::act_int_log()) {
#endif

		if (!vangers::legacy::act_int_log()) {
			iLoadData();
		}

		iStartupLog = 1;
		vangers::legacy::iscreen_dispatcher()->redraw();
		put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
		iStartupLog = 0;

#ifdef _ACI_SKIP_MAINMENU_
	}
#endif
	if (!vangers::legacy::first_init()) {
		iLoadControls();
		iInitControlObjects();
	}

	vangers::legacy::first_init() = 1;
	vangers::legacy::screen_active() = 1;
}

void iQuantPrepare(void) {
	if (vangers::legacy::act_int_log()) {
		vangers::legacy::ml_dispatcher()->redraw_items();
		iForcedExitFlag = 0;
	} else {
#ifndef _ACI_SKIP_MAINMENU_
		iLoadData();
#endif
	}

	if (vangers::legacy::iscreen_dispatcher()->ActiveEv) {
		vangers::legacy::iscreen_dispatcher()->ActiveEv->flags &= ~EV_ACTIVE;
		vangers::legacy::iscreen_dispatcher()->ActiveEv = NULL;
	}
}

#ifdef VANGERS_SCRIPTING
namespace {

int escave_pause_test_frames = -1;
bool escave_pause_test_captured = false;
bool escave_pause_exit_requested = false;
bool escave_pause_layout_tried = false;
bool escave_pause_layout_active = false;
bool escave_save_layout_active = false;

bool EscavePauseTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_PAUSE") != nullptr;
	return enabled;
}

bool escave_game_pause_test_requested = false;
bool escave_inventory_test_requested = false;

void EscaveGamePauseTestBegin() {
	if (std::getenv("VANGERS_UI_TEST_GAME_PAUSE") == nullptr || escave_game_pause_test_requested) {
		return;
	}
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr)
		return;
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr)
		return;

	escave_game_pause_test_requested = true;
	vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
	vangers::legacy::iscreen_dispatcher()->ret_val = 1;
}

void EscaveInventoryTestBegin() {
	if (std::getenv("VANGERS_UI_TEST_INVENTORY") == nullptr || escave_inventory_test_requested) {
		return;
	}
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr)
		return;
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr)
		return;

	escave_inventory_test_requested = true;
	vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
	vangers::legacy::iscreen_dispatcher()->ret_val = 1;
}

// ---------------------------------------------------------------------------
// Shop baseline helper (TEST-13/UI-14).
//
// The shop page is the iscreen page at ScreenOffs 800. Its ten bitmap buttons
// already come from ui/layouts/escave_shop_chrome; the ActInt overlay still
// owns the AVI preview, the item/mech matrices, the shop list and the
// Price/InfoPanels. This helper enters the shop through the original Button04
// event, enables the iscreen inventory mode and dumps the native overlay.
// ---------------------------------------------------------------------------

int shop_test_phase = 0;
int shop_test_frames = 0;

bool ShopTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_SHOP") != nullptr;
	return enabled;
}

void DumpShopMatrix(std::ofstream &stream, const char *kind, invMatrix *matrix) {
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

void DumpShopMenus(std::ofstream &stream, iList *menus) {
	if (menus == nullptr) {
		return;
	}
	int index = 0;
	fncMenu *menu = (fncMenu *)menus->last;
	while (menu != nullptr) {
		stream << "menu=" << index << ",type=" << menu->type << ",fnc=" << menu->fncCode
			   << ",x=" << menu->PosX << ",y=" << menu->PosY << ",sx=" << menu->SizeX
			   << ",sy=" << menu->SizeY << ",items=" << menu->items->Size
			   << ",vitems=" << menu->VItems << ",cur_function=" << menu->curFunction
			   << ",flags=" << menu->flags << ",cur_item="
			   << (menu->curItem != nullptr && !menu->curItem->ID_ptr.empty()
						  ? menu->curItem->ID_ptr
						  : std::string("none"))
			   << '\n';
		fncMenuItem *item = (fncMenuItem *)menu->items->first;
		int row = 0;
		while (item != nullptr && row < 256) {
			stream << "menu_row=" << index << "," << row
				   << ",name=" << (item->name != nullptr ? item->name : "")
				   << ",fnc=" << item->fnc_code << ",flags=" << item->flags << '\n';
			item = (fncMenuItem *)item->next;
			row++;
		}
		menu = (fncMenu *)menu->prev;
		index++;
	}
}

void DumpShopPanels(std::ofstream &stream, iList *panels, const char *kind) {
	if (panels == nullptr) {
		return;
	}
	int index = 0;
	InfoPanel *panel = (InfoPanel *)panels->last;
	while (panel != nullptr) {
		// Some per-screen panels are never initialized in this mode; skip the
		// uninitialized entries so the dump is stable.
		if (panel->SizeX > 0 && panel->SizeY > 0 && panel->PosX >= 0 && panel->PosX <= 2000 &&
			panel->PosY >= 0 && panel->PosY <= 1000) {
			stream << kind << "=" << index << ",type=" << panel->type
				   << ",interf=" << panel->interf_type << ",x=" << panel->PosX
				   << ",y=" << panel->PosY << ",sx=" << panel->SizeX << ",sy=" << panel->SizeY
				   << ",maxstr=" << panel->MaxStr << ",flags=" << panel->flags << '\n';
			InfoPanelItem *item = (InfoPanelItem *)panel->items->first;
			int row = 0;
			while (item != nullptr && row < 256) {
				stream << kind << "_row=" << index << "," << row << ",text=" << item->ID_ptr
					   << ",font=" << item->font << ",color=" << item->color << '\n';
				item = (InfoPanelItem *)item->next;
				row++;
			}
		}
		panel = (InfoPanel *)panel->prev;
		index++;
	}
}

void DumpShopAvi(std::ofstream &stream) {
	iScreenObject *object = nullptr;
	if (vangers::legacy::iscreen_dispatcher() != nullptr && vangers::legacy::iscreen_dispatcher()->curScr != nullptr) {
		object = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Avi00");
	}
	if (object == nullptr) {
		stream << "avi=none\n";
		return;
	}
	stream << "avi=x=" << object->PosX << ",y=" << object->PosY << ",sx=" << object->SizeX
		   << ",sy=" << object->SizeY << ",flags=" << object->flags;
	iScreenElement *element = (iScreenElement *)object->ElementList->last;
	if (element != nullptr) {
		stream << ",element=" << element->type;
		if (element->type == I_AVI_ELEM) {
			iAVIElement *avi = (iAVIElement *)element;
			stream << ",name=" << (avi->avi_name != nullptr ? avi->avi_name : "")
				   << ",ids=" << avi->avi_ids->Size;
		}
	}
	stream << '\n';
}

void ShopTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "shop snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/shop" + suffix_text + ".bmp", &error)) {
		std::cerr << "shop snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/shop" + suffix_text + ".raw", &error)) {
		std::cerr << "shop snapshot: " << error << '\n';
		std::exit(1);
	}
	std::ofstream stream(base + "/shop" + suffix_text + ".txt", std::ios::binary);
	if (!stream) {
		std::cerr << "shop snapshot: cannot write dump\n";
		std::exit(1);
	}
	stream << "mode=" << (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE ? "shop" : "info") << '\n';
	stream << "flags=" << vangers::legacy::act_int_dispatcher()->flags << '\n';
	stream << "cur_mode=" << vangers::legacy::act_int_dispatcher()->curMode << '\n';
	stream << "cur_screen=" << vangers::legacy::act_int_dispatcher()->curScrMode << ",prev_screen=" << vangers::legacy::act_int_dispatcher()->prevScrMode
		   << '\n';
	stream << "screen_offs=" << vangers::legacy::screen_offs()
		   << ",page_offs=" << (vangers::legacy::iscreen_dispatcher()->curScr != nullptr ? vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs : -1)
		   << '\n';
	stream << "shop_item=" << (vangers::legacy::shop_item() != nullptr ? "present" : "none") << '\n';
	stream << "layout=" << (iShopActIntLayoutActive() ? "active" : "inactive") << '\n';
	DumpShopMatrix(stream, "cur_matrix", vangers::legacy::act_int_dispatcher()->i_curMatrix);
	DumpShopMatrix(stream, "second_matrix", vangers::legacy::act_int_dispatcher()->secondMatrix);
	invMatrix *matrix = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
	int matrix_index = 0;
	while (matrix != nullptr) {
		const std::string kind = "matrix" + std::to_string(matrix_index);
		DumpShopMatrix(stream, kind.c_str(), matrix);
		matrix = (invMatrix *)matrix->prev;
		matrix_index++;
	}
	DumpShopMenus(stream, vangers::legacy::act_int_dispatcher()->i_menuList);
	DumpShopMenus(stream, vangers::legacy::act_int_dispatcher()->menuList);
	DumpShopPanels(stream, vangers::legacy::act_int_dispatcher()->i_infoPanels, "i_panel");
	DumpShopPanels(stream, vangers::legacy::act_int_dispatcher()->infoPanels, "panel");
	if (vangers::legacy::act_int_dispatcher()->iP != nullptr) {
		InfoPanel *panel = vangers::legacy::act_int_dispatcher()->iP;
		stream << "active_panel=type=" << panel->type << ",interf=" << panel->interf_type
			   << ",x=" << panel->PosX << ",y=" << panel->PosY << ",sx=" << panel->SizeX
			   << ",sy=" << panel->SizeY << ",maxstr=" << panel->MaxStr << ",flags=" << panel->flags
			   << '\n';
		InfoPanelItem *item = (InfoPanelItem *)panel->items->first;
		int row = 0;
		while (item != nullptr && row < 256) {
			stream << "active_panel_row=" << row << ",text=" << item->ID_ptr
				   << ",font=" << item->font << ",color=" << item->color << '\n';
			item = (InfoPanelItem *)item->next;
			row++;
		}
	}
	DumpShopAvi(stream);
}

// ---------------------------------------------------------------------------
// Dialog baseline helper (TEST-13/UI-14).
//
// The escave dialog is the native ActInt answer InfoPanel plus the qMenu
// fncMenuSet. The phrase text and the prefix/answer/postfix grouping already
// come from ui/panels/dialog_answers through the live bridge. This helper
// advances the first phrase until a question menu is populated, dumps the
// native panel/menu state plus the 800x600 BMP/raw frame, selects another
// answer, asks it, advances to the next phrase and leaves the escave so the
// same run can capture an in-game world message.
// ---------------------------------------------------------------------------

int dialog_test_phase = 0;
int dialog_test_frames = 0;
int dialog_test_clicks = 0;

bool DialogTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_DIALOG") != nullptr;
	return enabled;
}

void DialogTestSendAction(ActIntAction action) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	vangers::legacy::act_int_dispatcher()->send_event(action);
}

void DumpDialogPanel(std::ofstream &stream, const char *kind, InfoPanel *panel) {
	if (panel == nullptr) {
		stream << kind << "=none\n";
		return;
	}
	stream << kind << "=type=" << panel->type << ",interf=" << panel->interf_type
		   << ",x=" << panel->PosX << ",y=" << panel->PosY << ",sx=" << panel->SizeX
		   << ",sy=" << panel->SizeY << ",maxstr=" << panel->MaxStr
		   << ",rows=" << (panel->items != nullptr ? panel->items->Size : -1)
		   << ",flags=" << panel->flags << '\n';
	// The panel keeps a bounded MaxStr; stale next pointers can survive
	// free_list(), so walk only the current row count.
	int limit = panel->items != nullptr ? panel->items->Size : 0;
	if (limit < 0 || limit > 64) {
		limit = panel->MaxStr > 0 && panel->MaxStr <= 64 ? panel->MaxStr : 16;
	}
	InfoPanelItem *item = (InfoPanelItem *)panel->items->first;
	int row = 0;
	while (item != nullptr && row < limit) {
		stream << kind << "_row=" << row << ",text=" << item->ID_ptr << ",font=" << item->font
			   << ",color=" << item->color << '\n';
		item = (InfoPanelItem *)item->next;
		row++;
	}
}

void DumpDialogMenu(std::ofstream &stream, fncMenuSet *set) {
	if (set == nullptr) {
		stream << "menu=none\n";
		return;
	}
	stream << "menu=x=" << set->ScreenX << ",y=" << set->ScreenY << ",sx=" << set->ScreenSizeX
		   << ",sy=" << set->ScreenSizeY << ",posx=" << set->PosX
		   << ",data_init=" << ((set->flags & FMC_DATA_INIT) != 0) << '\n';
	// The fncMenu rows are only valid after init()/build(); the initial
	// f1init state can still hold stale owner pointers.
	if ((set->flags & FMC_DATA_INIT) == 0 || set->items == nullptr) {
		return;
	}
	stream << "menu_selected="
		   << (set->qMenu != nullptr && set->qMenu->curItem != nullptr &&
						  set->qMenu->curItem->name != nullptr
					  ? set->qMenu->curItem->name
					  : "")
		   << '\n';
	const int group_count = set->items->Size >= 0 && set->items->Size <= 8 ? set->items->Size : 0;
	stream << "menu_groups=" << group_count << '\n';
	int group_index = 0;
	fncMenu *group = (fncMenu *)set->items->first;
	while (group != nullptr && group_index < group_count) {
		stream << "menu_group=" << group_index << ",x=" << group->PosX << ",y=" << group->PosY
			   << ",sx=" << group->SizeX << ",sy=" << group->SizeY
			   << ",items=" << group->items->Size << ",vitems=" << group->VItems
			   << ",fnc=" << group->curFunction << ",flags=" << group->flags << ",selected="
			   << (group->curItem != nullptr && group->curItem->name != nullptr
						  ? group->curItem->name
						  : "")
			   << '\n';
		const int row_count =
			group->items->Size >= 0 && group->items->Size <= 32 ? group->items->Size : 0;
		fncMenuItem *item = (fncMenuItem *)group->items->first;
		int row = 0;
		while (item != nullptr && row < row_count) {
			stream << "menu_row=" << group_index << "," << row
				   << ",name=" << (item->name != nullptr ? item->name : "")
				   << ",fnc=" << item->fnc_code << ",x=" << item->PosX << ",y=" << item->PosY
				   << ",sx=" << item->SizeX << ",sy=" << item->SizeY << ",flags=" << item->flags
				   << '\n';
			item = (fncMenuItem *)item->next;
			row++;
		}
		group = (fncMenu *)group->next;
		group_index++;
	}
}

void DialogTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "dialog snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}
	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/dialog" + suffix_text + ".bmp", &error)) {
		std::cerr << "dialog snapshot: " << error << '\n';
		std::exit(1);
	}
	if (!vangers::ui::SaveScreenIndexed(base + "/dialog" + suffix_text + ".raw", &error)) {
		std::cerr << "dialog snapshot: " << error << '\n';
		std::exit(1);
	}
	std::ofstream stream(base + "/dialog" + suffix_text + ".txt", std::ios::binary);
	if (!stream) {
		std::cerr << "dialog snapshot: cannot write dump\n";
		std::exit(1);
	}
	stream << "mode=" << (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE ? "shop" : "info") << '\n';
	stream << "flags=" << vangers::legacy::act_int_dispatcher()->flags << '\n';
	stream << "cur_mode=" << vangers::legacy::act_int_dispatcher()->curMode << '\n';
	stream << "screen_offs=" << vangers::legacy::screen_offs() << '\n';
	stream << "layout=" << (iDialogActIntLayoutActive() ? "active" : "inactive") << '\n';
	stream << "question="
		   << (vangers::legacy::act_int_dispatcher()->qMenu != nullptr && (vangers::legacy::act_int_dispatcher()->qMenu->flags & FMC_DATA_INIT) != 0
					  ? "open"
					  : "closed")
		   << '\n';
	DumpDialogPanel(stream, "answer_panel", vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL));
	DumpDialogMenu(stream, vangers::legacy::act_int_dispatcher()->qMenu);
}

void DialogTestForceQuestionRoom() {
	static bool forced = false;
	if (forced || dgD == nullptr) {
		return;
	}
	forced = true;
	// The escave_pause fixture is the completed Podish introduction, which has
	// no answer variants left. Use the real Lampasso `Kernowar Waiting?`
	// molecule (the same compound question used in VigBoo) so the test
	// exercises the native qMenu and the @? answer variants without adding
	// synthetic menu rows. The Lua prefix/answer/postfix grouping itself is
	// covered by the ui/panels/dialog_answers unit tests. Only the dialog dispatcher
	// pointer/molecule are switched; do not call startSession(), because ending
	// the saved Podish session could run its queued cell commands and abort the
	// escave. The iscreen location art/panels stay the fixture's Podish.
	dgRoom *room = dgD->seekR("Lampasso");
	if (room == nullptr) {
		return;
	}
	dgMolecule *molecule = room->seekM("Kernowar Waiting?");
	if (molecule == nullptr) {
		return;
	}
	dgD->currentR = room;
	dgD->endSessionLog = 0;
	dgD->varAtom = nullptr;
	room->currentM = molecule;
	molecule->reset();
	aciDialogTestSuppressMlExit = true;
}

void DialogTestSelectAnswer() {
	fncMenuSet *set = vangers::legacy::act_int_dispatcher() != nullptr ? vangers::legacy::act_int_dispatcher()->qMenu : nullptr;
	if (set == nullptr || set->qMenu == nullptr || set->qMenu->items == nullptr) {
		return;
	}
	fncMenu *answers = set->qMenu;
	// Prefer the last answer so the selection moves away from the default
	// first row regardless of the dialog's group layout.
	fncMenuItem *item = (fncMenuItem *)answers->items->first;
	if (item != nullptr) {
		int rows = 0;
		while (item->next != nullptr && rows < 255) {
			item = (fncMenuItem *)item->next;
			rows++;
		}
		const int x = set->ScreenX + set->PosX + answers->PosX + item->PosX + item->SizeX / 2;
		const int y = set->ScreenY + answers->PosY + item->PosY + item->SizeY / 2;
		set->key_trap(x, y);
	}
}

void EscaveHudTestBegin() {
	static int frames = 0;
	static bool requested = false;
	if (std::getenv("VANGERS_UI_TEST_HUD") == nullptr || requested) {
		return;
	}
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	if (++frames < 30) {
		return;
	}
	requested = true;
	vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
	vangers::legacy::iscreen_dispatcher()->ret_val = 1;
}

void EscaveDialogTestBegin() {
	if (!DialogTestEnabled()) {
		return;
	}
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	if (dialog_test_phase == 0) {
		DialogTestForceQuestionRoom();
		// The harness actions stand in for live input; let the AML question
		// event through instead of treating it as the startup auto-open.
		aciEscaveEntryInput = 1;
		dialog_test_phase = 1;
		dialog_test_frames = 0;
		return;
	}
	if (dialog_test_phase == 1) {
		if (vangers::legacy::act_int_dispatcher()->qMenu != nullptr && (vangers::legacy::act_int_dispatcher()->qMenu->flags & FMC_DATA_INIT) != 0) {
			dialog_test_phase = 2;
			dialog_test_frames = 0;
			return;
		}
		if (++dialog_test_frames < 30) {
			return;
		}
		dialog_test_frames = 0;
		if (++dialog_test_clicks > 8) {
			InfoPanel *panel = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
			std::cerr << "dialog snapshot: question menu did not open"
					  << " offs=" << vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs << " iscreen_offs=" << vangers::legacy::screen_offs()
					  << " location="
					  << (vangers::legacy::act_int_dispatcher()->curLocData != nullptr &&
									 vangers::legacy::act_int_dispatcher()->curLocData->nameID2 != nullptr
								 ? vangers::legacy::act_int_dispatcher()->curLocData->nameID2
								 : "?")
					  << " room="
					  << (dgD != nullptr && dgD->currentR != nullptr &&
									 dgD->currentR->roomName != nullptr
								 ? dgD->currentR->roomName
								 : "?")
					  << " qmenu=" << (vangers::legacy::act_int_dispatcher()->qMenu != nullptr)
					  << " qflags=" << (vangers::legacy::act_int_dispatcher()->qMenu != nullptr ? vangers::legacy::act_int_dispatcher()->qMenu->flags : -1)
					  << " panel_rows=" << (panel != nullptr ? panel->items->Size : -1) << '\n';
			DialogTestWrite("_debug");
			std::exit(1);
		}
		DialogTestSendAction(ActIntAction::next_phrase);
		return;
	}
	if (dialog_test_phase == 2) {
		if (++dialog_test_frames < 16) {
			return;
		}
		DialogTestWrite("");
		const bool actions = std::getenv("VANGERS_UI_TEST_DIALOG_ACTIONS") != nullptr;
		if (!actions) {
			std::cout << "dialog snapshot written" << std::endl;
			std::exit(0);
		}
		dialog_test_phase = 3;
		dialog_test_frames = 0;
		return;
	}
	if (dialog_test_phase == 3) {
		dialog_test_frames++;
		if (dialog_test_frames == 1) {
			DialogTestSelectAnswer();
		} else if (dialog_test_frames == 2) {
			DialogTestWrite("_actions");
		} else if (dialog_test_frames == 8) {
			DialogTestSendAction(ActIntAction::ask_quest);
		} else if (dialog_test_frames == 18) {
			DialogTestSendAction(ActIntAction::next_phrase);
		} else if (dialog_test_frames == 30) {
			DialogTestWrite("_advance");
			if (std::getenv("VANGERS_UI_TEST_DIALOG_EXIT") == nullptr) {
				std::cout << "dialog action snapshots written" << std::endl;
				std::exit(0);
			}
			// Close the escave through the same SD_EXIT path the pause/inventory
			// fixtures use; the RTO transition then starts the world message part.
			vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
			vangers::legacy::iscreen_dispatcher()->ret_val = 1;
			dialog_test_phase = 5;
		}
	}
}

void EscaveShopTestBegin() {
	if (!ShopTestEnabled()) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr || !vangers::legacy::act_int_log()) {
		return;
	}
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr) {
		return;
	}
	if (shop_test_phase == 0) {
		iScreenObject *shop = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button04");
		if (shop == nullptr) {
			return;
		}
		vangers::legacy::mouse_x() = shop->PosX + shop->SizeX / 2;
		vangers::legacy::mouse_y() = shop->PosY + shop->SizeY / 2;
		vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(-1);
		shop_test_phase = 1;
	} else if (shop_test_phase == 1 && vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs == 800) {
		if ((vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE) == 0) {
			vangers::legacy::act_int_dispatcher()->send_event(ActIntAction::activate_iinv);
		} else {
			shop_test_phase = 2;
			shop_test_frames = 0;
		}
	} else if (shop_test_phase == 2) {
		shop_test_frames++;
		const bool actions = std::getenv("VANGERS_UI_TEST_SHOP_ACTIONS") != nullptr;
		if (shop_test_frames == 16) {
			ShopTestWrite("");
			if (!actions) {
				std::cout << "shop snapshot written" << std::endl;
				std::exit(0);
			}
			return;
		}
		if (!actions) {
			return;
		}
		if (shop_test_frames == 17) {
			iScreenObject *items = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button08");
			if (items != nullptr) {
				vangers::legacy::mouse_x() = items->PosX - vangers::legacy::screen_offs() + items->SizeX / 2;
				vangers::legacy::mouse_y() = items->PosY + items->SizeY / 2;
				vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(-1);
			}
		} else if (shop_test_frames == 30) {
			ShopTestWrite("_actions");
			if (std::getenv("VANGERS_UI_TEST_SHOP_EXIT") == nullptr) {
				std::cout << "shop action snapshot written" << std::endl;
				std::exit(0);
			}
		} else if (shop_test_frames == 31) {
			iScreenObject *leave = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button09");
			if (leave != nullptr) {
				vangers::legacy::mouse_x() = leave->PosX - vangers::legacy::screen_offs() + leave->SizeX / 2;
				vangers::legacy::mouse_y() = leave->PosY + leave->SizeY / 2;
				vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(-1);
			}
		} else if (shop_test_frames == 45) {
			const char *output = std::getenv("VANGERS_UI_TEST_OUT");
			if (output == nullptr || vangers::legacy::screen_offs() != 0) {
				std::cerr << "shop leave path did not return to offset 0\n";
				std::exit(1);
			}
			std::ofstream stream(std::string(output) + "/shop_exit.txt", std::ios::binary);
			if (stream) {
				stream << "exit=leave\n";
			}
			std::cout << "shop leave path completed" << std::endl;
			std::exit(0);
		}
	}
}

void EscavePauseTestBegin() {
	if (!EscavePauseTestEnabled() || escave_pause_test_frames >= 0)
		return;
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr)
		return;
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr)
		return;

	iPause = 1;
	acsScreenID = ACS_PAUSE_SCREEN2;
	XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	escave_pause_test_frames = 0;
}

void EscavePauseTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "pause snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}

	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/escave_pause" + suffix_text + ".bmp", &error)) {
		std::cerr << "pause snapshot: " << error << '\n';
		std::exit(1);
	}
	acsDumpScreenState((base + "/escave_pause" + suffix_text + ".txt").c_str());
}

void EscavePauseTestCapture() {
	if (escave_pause_test_frames < 0 || escave_pause_test_captured)
		return;
	escave_pause_test_frames++;

	const bool actions = std::getenv("VANGERS_UI_TEST_PAUSE_ACTIONS") != nullptr;
	if (escave_pause_test_frames == 16) {
		EscavePauseTestWrite("");
		if (!actions) {
			escave_pause_test_captured = true;
			std::cout << "pause snapshot written" << std::endl;
			std::exit(0);
		}
		return;
	}
	if (!actions)
		return;

	// Exercise the layout actions after the initial golden frame: toggle the
	// sound mode, move the sound scroller, then press S (all four toggles).
	if (escave_pause_test_frames == 17) {
		iPauseTestClick(380, 250);
	} else if (escave_pause_test_frames == 18) {
		iPauseTestClick(450, 250);
	} else if (escave_pause_test_frames == 19) {
		iPauseTestKey(SDL_SCANCODE_S);
	} else if (escave_pause_test_frames == 24) {
		EscavePauseTestWrite("_actions");
		const char *exit_mode = std::getenv("VANGERS_UI_TEST_PAUSE_EXIT");
		if (exit_mode == nullptr) {
			escave_pause_test_captured = true;
			std::cout << "pause action snapshot written" << std::endl;
			std::exit(0);
		}
	} else if (escave_pause_test_frames == 25) {
		const char *exit_mode = std::getenv("VANGERS_UI_TEST_PAUSE_EXIT");
		if (exit_mode != nullptr && std::strcmp(exit_mode, "abort") == 0) {
			iPauseTestClick(400, 405);
		} else if (exit_mode != nullptr) {
			iPauseTestClick(400, 230);
		}
		escave_pause_exit_requested = true;
	}
}

void EscavePauseTestFinishIfReady() {
	if (!escave_pause_exit_requested || iPause)
		return;

	const char *exit_mode = std::getenv("VANGERS_UI_TEST_PAUSE_EXIT");
	if (exit_mode == nullptr)
		return;
	if (std::strcmp(exit_mode, "abort") == 0 &&
		(vangers::legacy::iscreen_dispatcher() == nullptr || (vangers::legacy::iscreen_dispatcher()->flags & SD_EXIT) == 0))
		return;

	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr)
		return;
	const std::string path = std::string(output) + "/escave_pause_exit.txt";
	std::ofstream stream(path, std::ios::binary);
	if (stream)
		stream << "exit=" << exit_mode << '\n';
	stream.close();
	std::cout << "pause " << exit_mode << " path completed" << std::endl;
	std::exit(0);
}

// ---------------------------------------------------------------------------
// Save-screen baseline helper.
//
// The save screens are reached from the escave. This helper opens the
// location's SaveScreenID, lets the layout editor run, optionally edits an
// empty slot and confirms/cancels with the same native helpers as the game.
// ---------------------------------------------------------------------------

int escave_save_test_frames = -1;
bool escave_save_test_captured = false;
bool escave_save_test_exit_requested = false;

bool EscaveSaveTestEnabled() {
	static const bool enabled = std::getenv("VANGERS_UI_TEST_SAVE") != nullptr;
	return enabled;
}

void EscaveSaveTestBegin() {
	if (!EscaveSaveTestEnabled() || escave_save_test_frames >= 0)
		return;
	if (!vangers::legacy::act_int_log() || vangers::legacy::iscreen_dispatcher() == nullptr || vangers::legacy::iscreen_dispatcher()->curScr == nullptr)
		return;
	if (vangers::legacy::iscreen_dispatcher()->curScr->ScreenOffs != vangers::legacy::screen_offs() || vangers::legacy::iscreen_dispatcher()->ActiveEv != nullptr)
		return;

	iPause = 1;
	acsScreenID = vangers::legacy::act_int_dispatcher()->curLocData->SaveScreenID;
	XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
	XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
	escave_save_test_frames = 0;
}

void EscaveSaveTestWrite(const char *suffix) {
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr) {
		std::cerr << "save snapshot: VANGERS_UI_TEST_OUT is not set\n";
		std::exit(1);
	}

	const std::string base(output);
	const std::string suffix_text = suffix != nullptr ? suffix : "";
	std::string error;
	if (!vangers::ui::SaveScreenBmp(base + "/save_screen" + suffix_text + ".bmp", &error)) {
		std::cerr << "save snapshot: " << error << '\n';
		std::exit(1);
	}
	acsDumpScreenState((base + "/save_screen" + suffix_text + ".txt").c_str());
}

void EscaveSaveTestCapture() {
	if (escave_save_test_frames < 0 || escave_save_test_captured)
		return;
	escave_save_test_frames++;

	const bool actions = std::getenv("VANGERS_UI_TEST_SAVE_ACTIONS") != nullptr;
	if (escave_save_test_frames == 16) {
		EscaveSaveTestWrite("");
		if (!actions) {
			escave_save_test_captured = true;
			std::cout << "save snapshot written" << std::endl;
			std::exit(0);
		}
		return;
	}
	if (!actions)
		return;

	if (escave_save_test_frames == 17) {
		// Move from slot 0 to the first empty slot.
		iSaveTestClick(400, 208);
	} else if (escave_save_test_frames == 18) {
		iSaveTestText("MY SAVE");
	} else if (escave_save_test_frames == 20) {
		EscaveSaveTestWrite("_named");
		const char *exit_mode = std::getenv("VANGERS_UI_TEST_SAVE_EXIT");
		if (exit_mode != nullptr && std::strcmp(exit_mode, "cancel") == 0) {
			iSaveTestKey(SDL_SCANCODE_ESCAPE);
		} else {
			iSaveTestKey(SDL_SCANCODE_RETURN);
		}
		escave_save_test_exit_requested = true;
	}
}

void EscaveSaveTestFinishIfReady() {
	if (!escave_save_test_exit_requested || iPause)
		return;

	const char *exit_mode = std::getenv("VANGERS_UI_TEST_SAVE_EXIT");
	if (exit_mode == nullptr)
		return;
	const char *output = std::getenv("VANGERS_UI_TEST_OUT");
	if (output == nullptr)
		return;
	const std::string path = std::string(output) + "/save_exit.txt";
	std::ofstream stream(path, std::ios::binary);
	if (stream)
		stream << "exit=" << exit_mode << '\n';
	stream.close();
	std::cout << "save " << exit_mode << " path completed" << std::endl;
	std::exit(0);
}

} // namespace
#endif

int iQuantSecond(void) {
	SDL_Event *k;
#ifdef VANGERS_SCRIPTING
	if (!iPause) {
		if (escave_pause_layout_active) {
			iStopPauseLayoutUI();
		}
		escave_pause_layout_active = false;
		escave_save_layout_active = false;
		escave_pause_layout_tried = false;
	}
	EscaveGamePauseTestBegin();
	EscaveInventoryTestBegin();
	EscavePauseTestBegin();
	EscaveSaveTestBegin();
	EscavePauseTestFinishIfReady();
	EscaveSaveTestFinishIfReady();
#endif
#ifdef _LEGACY_VS_DEBUG
	int cr;
	int count = 0;
	XBuffer *XBufBMP, *XBufPAL;
#endif
#ifdef _ACI_SKIP_MAINMENU_
	if (!vangers::legacy::act_int_log()) {
		vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
		vangers::legacy::iscreen_dispatcher()->ret_val = 1;
#	ifdef _ACI_STARTUP_LOAD_GAME_
		vangers::legacy::iscreen_dispatcher()->ret_val = ACI_LOAD_CODE;
#	endif
	}
#endif
	if (!iPause) {
		if (vangers::legacy::act_int_log() && vangers::legacy::network_on()) {
			if (iEscaveTimer == -1)
				iEscaveTimer = iGetEscaveTime();

			iEscaveTimer--;
			if (iEscaveTimer < 0) {
				vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
				iScrExitCode = 1;
				vangers::legacy::act_int_dispatcher()->events->clear();
			}
		}
		if (iForcedExitFlag && vangers::legacy::iscreen_dispatcher()->ActiveEv && vangers::legacy::iscreen_dispatcher()->ActiveEv->cur_time <= 1) {
			vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
			iForcedExitFlag = 0;
			if (iTheEND) {
				vangers::legacy::dead() = 1;
				acsHandleExtEvent(ACS_GLOBAL_EXIT);
			}
		}
		if (!(vangers::legacy::iscreen_dispatcher()->flags & SD_EXIT)) {
			if (iKeyPressed(iKEY_EXIT)) {
				i_slake_pal(iscrPal, 32);
				if (!vangers::legacy::act_int_log()) {
					iSaveControls();
					iSaveData();
				}
				if (vangers::legacy::act_int_log())
					acsHandleExtEvent(ACS_GLOBAL_EXIT);
				aciPrepareEndImage();
				iScrExitCode = 0;
				XGR_MouseHide();
				return 1;
			}
			if (!(vangers::legacy::iscreen_dispatcher()->flags & SD_INPUT_STRING)) {
				while (KeyBuf->size) {
					k = KeyBuf->get();
					if (k->type == SDL_EVENT_KEY_DOWN) {
						aciEscaveEntryInput = 1;
					}
					if (vangers::legacy::chat_on())
						iChatKeyQuant(k);
					if ((k->type == SDL_EVENT_KEY_DOWN && k->key.scancode == SDL_SCANCODE_ESCAPE) &&
						vangers::legacy::act_int_log()) {
						if (!iPause)
							ipal_iter(vangers::legacy::screen_offs());
						iPause ^= 1;
						acsScreenID = ACS_PAUSE_SCREEN2;
						if (iPause) {
							XGR_Obj.fill(0, XGR_Obj.get_2d_render_buffer());
							XGR_Obj.fill(0, XGR_Obj.get_2d_rgba_render_buffer());
						}
					}

					//					if(k->type == SDL_EVENT_KEY_DOWN && k->key.scancode ==
					// SDL_SCANCODE_F11) {
					if (iKeyPressed(iKEY_SCREENSHOT)) {
						shotFlush();
					}

					if (k->type == SDL_EVENT_KEY_DOWN || k->type == SDL_EVENT_KEY_UP) {
						if (k->type == SDL_EVENT_KEY_DOWN && XGamepadGeneratedKeyEvent(*k) &&
							k->key.scancode == SDL_SCANCODE_RETURN && gamepad_shop_active() &&
							!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) && !gamepad_shop_menu_active() &&
							!vangers::legacy::iscreen_dispatcher()->ActiveEv) {
							iScreenObject *preview =
								(iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Avi00");
							if (!vangers::legacy::iscreen_dispatcher()->curScr->HandlePrimaryAction(preview))
								iKeyTrap(k->key.scancode);
						} else {
							iKeyTrap(k->key.scancode);
						}
					} else if (k->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
							   k->type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
						const auto button = static_cast<SDL_GamepadButton>(k->gbutton.button);
						int code = button | SDLK_GAMEPAD_BUTTON_MASK;
						if (k->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
							XGamepadIsControllingCursor() &&
							!SDL_TextInputActive(XGR_Obj.get_window())) {
							if (XGamepadButtonMatchesAction("menu_cancel", button)) {
								if (gamepad_shop_active() &&
									!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM)) {
									code = gamepad_shop_back_code();
								} else if (!vangers::legacy::act_int_log()) {
									code = SDL_SCANCODE_ESCAPE;
								}
							} else if (gamepad_shop_active() &&
									   !(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) &&
									   button == SDL_GAMEPAD_BUTTON_DPAD_LEFT) {
								code = gamepad_shop_back_code();
							} else if (gamepad_shop_active() &&
									   !(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) &&
									   button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
								// The shop is the rightmost Escave screen. Item browsing uses
								// the vertical list, so Right has no second spatial destination.
								code = button | SDLK_GAMEPAD_BUTTON_MASK;
							} else if (gamepad_shop_active() &&
									   !(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) &&
									   (button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER ||
										   button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
								code = gamepad_shop_category_code(button);
								XGamepadUseFocusNavigation();
							} else if (gamepad_shop_active() &&
									   !(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) &&
									   !gamepad_shop_menu_active() &&
									   (button == SDL_GAMEPAD_BUTTON_DPAD_UP ||
										   button == SDL_GAMEPAD_BUTTON_DPAD_DOWN)) {
								code = SDL_SCANCODE_RETURN;
							} else {
								code = gamepad_menu_navigation_code(button);
							}
						}
						iKeyTrap(code);
					}
				}
			}
			if (vangers::legacy::iscreen_dispatcher()->flags & MS_LEFT_PRESS) {
				vangers::legacy::iscreen_dispatcher()->flags &= ~MS_LEFT_PRESS;
				aciEscaveEntryInput = 1;
				iKeyTrap(iMOUSE_LEFT_PRESS_CODE);
				if (vangers::legacy::chat_on())
					iChatMouseQuant(vangers::legacy::mouse_x(), vangers::legacy::mouse_y(), 1);
			}
			if (vangers::legacy::iscreen_dispatcher()->flags & MS_RIGHT_PRESS) {
				vangers::legacy::iscreen_dispatcher()->flags &= ~MS_RIGHT_PRESS;
				aciEscaveEntryInput = 1;
				iKeyTrap(iMOUSE_RIGHT_PRESS_CODE);
				if (vangers::legacy::chat_on())
					iChatMouseQuant(vangers::legacy::mouse_x(), vangers::legacy::mouse_y(), 1);
			}
			if (vangers::legacy::iscreen_dispatcher()->flags & MS_MOVED) {
				vangers::legacy::iscreen_dispatcher()->flags &= ~MS_MOVED;
				iKeyTrap(iMOUSE_MOVE_CODE);
				if (vangers::legacy::mouse_l_press_flag())
					iKeyTrap(iMOUSE_LEFT_MOVE);
				if (vangers::legacy::mouse_r_press_flag())
					iKeyTrap(iMOUSE_RIGHT_MOVE);
			}

#ifdef iMOVE_MOUSE_OBJECTS
			vangers::legacy::moved_object() = iGetScreenObj(vangers::legacy::mouse_x() + vangers::legacy::screen_offs(), vangers::legacy::mouse_y());
			iShowObjCoords(vangers::legacy::moved_object());
#endif
			if (!iPause && vangers::legacy::act_int_log())
				uvsQuant();

			if (vangers::legacy::network_on())
				void_network_quant();

			if (!iPause) {
				iFrameCount++;
				if (iFrameCount >= iFRAME_CYCLE) {
					vangers::legacy::frame_flag() = 1;
					iFrameCount = 0;
				}

				if (vangers::legacy::act_int_log())
					aci_iScreenQuant();
				vangers::legacy::iscreen_dispatcher()->EventQuant();
				if (vangers::legacy::act_int_log() && !vangers::legacy::screen_offs())
					vangers::legacy::ml_dispatcher()->flush();

				if (vangers::legacy::act_int_log())
					ipal_iter(vangers::legacy::screen_offs());

				if (vangers::legacy::act_int_log() && !vangers::legacy::screen_offs() && aciBreathFlag) {
					iSoundQuant();
				}

				if (vangers::legacy::event_flag()) {
					i_postExtQuant();
					vangers::legacy::event_flag() = 0;
				}
				if (vangers::legacy::chat_on())
					iChatQuant(1);
			}
#ifdef VANGERS_SCRIPTING
			EscaveShopTestBegin();
			EscaveDialogTestBegin();
			EscaveHudTestBegin();
#endif
			return 0;
		}
		if (vangers::legacy::iscreen_dispatcher()->ret_val == ACI_LOAD_CODE)
			aciLoadLog = 1;
		if (!vangers::legacy::act_int_log()) {
			iSaveControls();
			iSaveData();
		}
		return 1;
	} else {
		if (vangers::legacy::act_int_log() && !vangers::legacy::screen_offs() && vangers::legacy::screen_dispatcher()->curScrID >= 3)
			ipal_iter(0);
#ifdef VANGERS_SCRIPTING
		if (escave_pause_layout_active) {
			const bool save_layout = escave_save_layout_active;
			const int command = save_layout ? iQuantSaveLayoutUI() : iQuantPauseLayoutUI();
			if (command != 0) {
				if (save_layout) {
					iStopSaveLayoutUI();
				} else {
					iStopPauseLayoutUI();
				}
				escave_pause_layout_active = false;
				escave_save_layout_active = false;
				if (!save_layout && command == 2)
					acsHandleExtEvent(ACS_GLOBAL_EXIT);
				else
					iRestartEscaveLayoutUI();
				acsClosePauseScreen();
				iPause = 0;
				put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
				XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
				return 0;
			}
			EscavePauseTestCapture();
			EscaveSaveTestCapture();
			return 0;
		}
#endif
		if (acsQuant()) {
			iPause = 0;
			if (vangers::legacy::screen_dispatcher()->curScrID >= 3) {
				aciCloseGate();
			}
			put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
			if (vangers::legacy::screen_dispatcher()->curScrID >= 3) {
				aciOpenGate();
			} else
				XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		}
#ifdef VANGERS_SCRIPTING
		else {
			if (!escave_pause_layout_tried) {
				escave_pause_layout_tried = true;
				if (vangers::legacy::screen_dispatcher()->curScrID >= 3) {
					if (iStartSaveLayoutUI()) {
						escave_pause_layout_active = true;
						escave_save_layout_active = true;
					}
				} else if (iStartPauseLayoutUI()) {
					escave_pause_layout_active = true;
				}
			}
			if (!escave_pause_layout_active) {
				EscavePauseTestCapture();
				EscaveSaveTestCapture();
			}
		}
#endif
		return 0;
	}
}

void iFinitQuant(void) {
	if (vangers::legacy::act_int_log()) {
		aciHideLocation();
	} else {
		iSaveData();
	}

#ifdef _ACI_SKIP_MAINMENU_
	if (vangers::legacy::act_int_log()) {
#endif
		free_hfonts();
		vangers::legacy::iscreen_dispatcher()->free_mem();

#ifdef _ACI_SKIP_MAINMENU_
	}
#endif
	ivMap->finit();

	if (!vangers::legacy::act_int_log())
		vangers::legacy::iscreen_dispatcher()->finit_texts();

	XGR_MouseSetPromptData(NULL);
	XGR_MouseObj.PromptDeltaX = 0;

	XGR_MouseHide();
	vangers::legacy::screen_active() = 0;

	//	iHandleExtEvent(iEXT_UPDATE_MUSIC_MODE);
	iHandleExtEvent(iEXT_UPDATE_MUSIC_VOLUME);
}

void iOutEscaveInit(void) {
	if (vangers::legacy::act_int_log() && !(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE)) {
		aciML_SendEvent(AML_SHUTDOWN_EV);
	}
}

int iOutEscaveQuant(void) {
#ifndef _ACI_NO_SHOP_ANIMATION_
	if (vangers::legacy::act_int_log() && !(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE)) {
		if (!(vangers::legacy::ml_dispatcher()->flags & AML_END_SHUTDOWN) && !(vangers::legacy::ml_dispatcher()->flags & AML_PAUSE)) {
			vangers::legacy::ml_dispatcher()->quant();
			vangers::legacy::ml_dispatcher()->flush();
			return 0;
		}
	}
#endif
	return 1;
}

void iOutEscaveFinit(void) {
	if (vangers::legacy::act_int_log()) {
		vangers::legacy::ml_dispatcher()->flags &= ~AML_END_SHUTDOWN;
	}
}

void restore_mouse_cursor(void) {
	XGR_MouseSetCursor(MouseSizeX, MouseSizeY, MouseSize, MouseFrames);
	XGR_MouseSetSpot(MouseSizeX / 2, 0);
	XGR_MouseSetSeq(0, 0, XGM_NONE, 0);

	XGR_MouseRedraw();
}

void set_mouse_cursor(char *p, int sx, int sy) {
	XGR_MouseSetCursor(sx, sy, 1, p);
	XGR_MouseSetSpot(sx / 2, sy / 2);
	XGR_MouseSetSeq(0, 0, XGM_NONE, 0);

	XGR_MouseRedraw();
}

void MS_init(void) {
	set_mouse();

	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, iMS_LeftPress);
	XGR_MouseSetUnPressHandler(XGM_LEFT_BUTTON, iMS_LeftUnpress);

	XGR_MouseSetPressHandler(XGM_RIGHT_BUTTON, iMS_RightPress);
	XGR_MouseSetUnPressHandler(XGM_RIGHT_BUTTON, iMS_RightUnpress);

	XGR_MouseSetMoveHandler(iMS_Movement);
}

void iMS_LeftPress(int fl, int x, int y) {
	vangers::legacy::iscreen_dispatcher()->flags |= MS_LEFT_PRESS;
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_l_press_flag() = 1;
	aciML_ToolzerON = 1;

	if (vangers::legacy::act_int_log())
		aMS_LeftPress(0, x, y);

	XGR_MouseSetSeq(0, 1, XGM_PLAY_ONCE, 1);
}

void iMS_LeftUnpress(int fl, int x, int y) {
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	aciML_ToolzerON = 0;
	vangers::legacy::mouse_l_press_flag() = 0;

	if (vangers::legacy::act_int_log())
		aMS_LeftUnpress(0, x, y);

	XGR_MouseSetSeq(XGR_MouseCurFrame, XGR_MouseNumFrames - 1, XGM_PLAY_ONCE, 1);
}

void iMS_RightPress(int fl, int x, int y) {
	vangers::legacy::iscreen_dispatcher()->flags |= MS_RIGHT_PRESS;
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_r_press_flag() = 1;

	if (vangers::legacy::act_int_log())
		aMS_RightPress(0, x, y);

	XGR_MouseSetSeq(0, 1, XGM_PLAY_ONCE, 1);
}

void iMS_RightUnpress(int fl, int x, int y) {
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_r_press_flag() = 0;

	if (vangers::legacy::act_int_log())
		aMS_RightUnpress(0, x, y);

	XGR_MouseSetSeq(XGR_MouseCurFrame, XGR_MouseNumFrames - 1, XGM_PLAY_ONCE, 1);
}

void InitScreenFonts(void) {
	int i, sz;
	XBuffer XBuf;
	XStream fh;

	char *buf;
	vangers::legacy::iscreen_font_table() = new iScreenFont *[I_FONT_SIZE];
	for (i = 0; i < I_FONT_SIZE; i++) {
		XBuf.init();
		XBuf < "resource/iscreen/fonts/sfont";
		if (i < 10)
			XBuf < "0";
		XBuf <= i < ".fnt";

		fh.open(XBuf.GetBuf(), XS_IN);
		sz = fh.size();

		buf = new char[sz];
		fh.read(buf, sz);
		fh.close();

		vangers::legacy::iscreen_font_table()[i] = new iScreenFont(buf, sz);
	}
}

iScreen *iCreateScreen(const char *id, iScreen *tpl) {
	iScreen *p = new iScreen;
	p->init_id(id);
	if (tpl)
		tpl->copy(p);
	return p;
}

iScreenObject *iCreateScreenObject(const char *id, iScreenObject *tpl) {
	iTriggerObject *trg;
	iScreenObject *p;
	if (tpl && tpl->flags & OBJ_TRIGGER) {
		trg = new iTriggerObject;
		p = (iScreenObject *)trg;
	} else
		p = new iScreenObject;

	p->init_id(id);

	if (tpl)
		tpl->copy(p);
	return p;
}

iTriggerObject *iCreateTriggerObject(const char *id, iScreenObject *tpl) {
	iTriggerObject *trg;
	iScreenObject *p;

	trg = new iTriggerObject;
	p = (iScreenObject *)trg;

	p->init_id(id);

	if (tpl)
		tpl->copy(p);

	trg->flags |= OBJ_TRIGGER;

	return trg;
}

iScreenElement *iCreateScreenElement(int tp, const char *id, iScreenElement *tpl) {
	iScreenElement *p = NULL;
	iStringElement *str;
	iBitmapElement *bmp;
	iScrollerElement *scr;
	iTerrainElement *tr;
	iS_StringElement *sstr;
	iAVIElement *avi;
	iAVIBorderElement *avi_b;

	switch (tp) {
	case I_STRING_ELEM:
		str = new iStringElement;
		p = (iScreenElement *)str;
		break;
	case I_BITMAP_ELEM:
		bmp = new iBitmapElement;
		p = (iScreenElement *)bmp;
		break;
	case I_SCROLLER_ELEM:
		scr = new iScrollerElement;
		p = (iScreenElement *)scr;
		break;
	case I_TERRAIN_ELEM:
		tr = new iTerrainElement;
		p = (iScreenElement *)tr;
		break;
	case I_S_STRING_ELEM:
		sstr = new iS_StringElement;
		p = (iScreenElement *)sstr;
		break;
	case I_AVI_ELEM:
		avi = new iAVIElement;
		p = (iScreenElement *)avi;
		break;
	case I_AVI_BORDER_ELEM:
		avi_b = new iAVIBorderElement;
		p = (iScreenElement *)avi_b;
		break;
	}
	if (!p)
		ErrH.Abort("Error creating element...");
	if (id)
		p->init_id(id);
	if (tpl)
		tpl->copy(p);
	return p;
}

iScreenEvent *iCreateScreenEvent(iScreenEvent *tpl) {
	iScreenEvent *p = new iScreenEvent;
	if (tpl)
		tpl->copy(p);
	return p;
}

iScreenEventCommand *iCreateEventCommand(iScreenEventCommand *tpl) {
	iScreenEventCommand *p = new iScreenEventCommand;
	if (tpl)
		tpl->copy(p);
	return p;
}

void iInitText(iScreenObject *obj, char *text, int text_len, int font, int space, int null_level) {
	int i, y = 0, t_sz;
	char *buf;
	iStringElement *p;
	buf = new char[text_len];
	memcpy(buf, text, text_len);

	for (i = 0; i < text_len; i++) {
		if (buf[i] == '\r' || buf[i] == '\n') {
			buf[i] = 0;
		}
	}
	i = 0;
	while (i < text_len) {
		while (!buf[i]) {
			i++;
		}
		if (i < text_len) {
			p = new iStringElement;
			t_sz = strlen(buf + i) + 1;
			if (t_sz) {
				p->string = new char[t_sz];
				strcpy(p->string, buf + i);
				p->flags |= EL_TEXT_STRING;

				p->font = font;
				p->null_level = null_level;
				p->space = space;

				p->lY = y;
				y += vangers::legacy::hfont_table()[p->font]->SizeY + p->space;
				obj->add_element((iListElement *)p);
			}
			while (buf[i]) {
				i++;
			}
		}
	}
	delete[] buf;
}

void iInitS_Text(
	iScreenObject *obj,
	char *text,
	int text_len,
	int font,
	int space,
	int null_level
) {
	int i, y = 0, t_sz;
	char *buf;
	iS_StringElement *p;
	buf = new char[text_len];
	memcpy(buf, text, text_len);

	for (i = 0; i < text_len; i++) {
		if (buf[i] == '\r' || buf[i] == '\n')
			buf[i] = 0;
	}
	i = 0;
	while (i < text_len) {
		while (!buf[i])
			i++;
		if (i < text_len) {
			t_sz = strlen(buf + i) + 1;
			if (t_sz) {
				p = new iS_StringElement;
				p->string = new char[t_sz];
				strcpy(p->string, buf + i);
				p->flags |= EL_TEXT_STRING;

				p->font = font;
				p->null_level = null_level;
				p->space = space;

				p->lY = y;
				y += vangers::legacy::iscreen_font_table()[p->font]->SizeY + p->space;
				obj->add_element((iListElement *)p);
			}
			while (buf[i])
				i++;
		}
	}
}

void i_change_res(void) {
	int emode = ExclusiveLog ? XGR_EXCLUSIVE : 0;

	/*if(actintLowResFlag){
		if(XGR_ReInit(640,480,emode)) ErrH.Abort("Error video initialization");
	}*/
	XGR_Flip();
	set_mouse_impl(true);
}

void iSecondInit(void) {
	ivMapPrepare();
	map_init();
	if (vangers::legacy::act_int_log())
		aciVMapPrepare();

	vangers::legacy::iscreen_dispatcher()->flags &= ~SD_EXIT;
}

void iScrQuantPrepare(void) {
	vangers::legacy::act_int_log() = 1;

	if (iScreenLog) {
		iSecondInit();
		iQuantFirst();
		iQuantPrepare();
	}
}

void iScrQuantFinit(void) {
	static unsigned char pal_buf[768];
	if (iScreenLog) {
		iFinitQuant();
		set_key_handlers(&KeyCenter, NULL);

		i_slake_pal(iscrPal, 16);

		if (actintActiveFlag) {
			i_getpal(pal_buf);
			i_change_res();
		}

		aciSendEvent2actint(EV_EVINCE_PALETTE, NULL);
	}
	vangers::legacy::act_int_log() = 0;
}

void i_getpal(unsigned char *p) {
	XGR_GetPal(p);
}

void i_slake_pal(unsigned char *p, int delta) {
	int i, col, scale = 256;

	unsigned char *buf = new unsigned char[768];

	i_getpal(p);

	while (scale > 0) {
		for (i = 0; i < 768; i++) {
			col = p[i];
			buf[i] = (col * scale) >> 8;
		}
		XGR_SetPal(buf, 0, 255);

		SDL_Delay(10);
		scale -= delta;
	}

	memset(buf, 0, 768);
	XGR_SetPal(buf, 0, 255);
	XGR_Fill(0);

	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	delete[] buf;
}

void i_evince_pal(unsigned char *p, int delta) {
	int i, col, scale = 0;

	unsigned char *buf = new unsigned char[768];

	while (scale < 256) {
		for (i = 0; i < 768; i++) {
			col = p[i];
			buf[i] = (col * scale) >> 8;
		}
		XGR_SetPal(buf, 0, 255);

		SDL_Delay(10);
		scale += delta;
	}

	XGR_SetPal(p, 0, 255);

	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	delete[] buf;
}

void aci_setMatrixBorder(void) {
	int id, i, t, sz;
	XBuffer XBuf;
	iBitmapElement *p = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MATRIX_BORDER_ID];
	if (!p)
		return;

	short sx, sy;
	if (vangers::legacy::act_int_dispatcher()->curMatrix) {
		id = vangers::legacy::act_int_dispatcher()->curMatrix->internalID;

		XBuf < "resource/actint/iscreen/matrix/mt";
		if (id < 10)
			XBuf < "0";
		XBuf <= id < ".bmp";

		XStream fh(XBuf.GetBuf(), XS_IN);
		fh > sx > sy;
		fh.read(p->fdata, sx * sy);
		fh.close();

		sz = sx * sy;
		for (i = 0; i < sz; i++) {
			t = ((unsigned char *)p->fdata)[i];
			if (t)
				t += p->bmp_null_level;
			else
				t = HFONT_NULL_LEVEL;

			p->fdata[i] = t;
		}
	} else {
		memset(p->fdata, HFONT_NULL_LEVEL, p->SizeX * p->SizeY);
	}
}

void aci_setScMatrixBorder(void) {
	XBuffer XBuf;
	//	if(!aScrDisp -> secondMatrix) return;
	iBitmapElement *p = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_SMATRIX_BORDER_ID];
	if (!p)
		return;

	if (!vangers::legacy::act_int_dispatcher()->secondMatrix) {
		memset(p->fdata, HFONT_NULL_LEVEL, p->bSizeX * p->bSizeY);
		return;
	}

	short sx, sy;
	int id = vangers::legacy::act_int_dispatcher()->secondMatrix->internalID;

	XBuf < "resource/actint/iscreen/matrix/mt";
	if (id < 10)
		XBuf < "0";
	XBuf <= id < ".bmp";

	XStream fh(XBuf.GetBuf(), XS_IN);
	fh > sx > sy;
	fh.read(p->fdata, sx * sy);
	fh.close();

	int i, t, sz = sx * sy;

	for (i = 0; i < sz; i++) {
		t = ((unsigned char *)p->fdata)[i];
		if (t)
			t += p->bmp_null_level;
		else
			t = HFONT_NULL_LEVEL;

		p->fdata[i] = t;
	}
}

void aciSwapMatrices(void) {
	_iSTORE_OFFS_;

	int i, max_timer, num1, num2, timer = 0;

	iScreenObject *m_owner = NULL, *m2_owner = NULL;
	iBitmapElement *b, *b1;

	b = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MATRIX_BORDER_ID];
	b1 = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_SMATRIX_BORDER_ID];
	if (b)
		m_owner = (iScreenObject *)b->owner;
	if (b1)
		m2_owner = (iScreenObject *)b1->owner;

	unsigned char *fon_buf;

	int v_flag = XGR_MouseVisible();
	if (v_flag)
		XGR_MouseHide();

#ifndef _ACI_NO_SHOP_ANIMATION_
	num1 = vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters1;
	num2 = vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters2;
	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters1 + vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters2;
	for (i = 0; i < num1; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->prepare(ACI_SHUTTER_CLOSE);
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->loadData();
	}
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_CLOSE);
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->loadData();
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	SOUND_GATE();

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < num1; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->Quant();
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num1; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->Redraw();
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}
#endif

	vangers::legacy::act_int_dispatcher()->swap_matrices();

	aci_setMatrixBorder();
	aci_setScMatrixBorder();

	if (m_owner) {
		m_owner->putfon();
		m_owner->redraw();
	}
	if (m2_owner) {
		m2_owner->curHeightScale = 0;
		m2_owner->putfon();
		m2_owner->redraw();
	}

	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
	vangers::legacy::act_int_dispatcher()->curMatrix->redraw();

#ifdef _ACI_NO_SHOP_ANIMATION_
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
#else
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	for (i = 0; i < num1; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->prepare(ACI_SHUTTER_OPEN);
	}
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_OPEN);
	}

	SOUND_GATE();

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < num1; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->Quant();
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num1; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->Redraw();
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}

	for (i = 0; i < num1; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters1[i]->freeData();
	}
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->freeData();
	}
	delete[] fon_buf;
#endif

	if (v_flag)
		XGR_MouseShow();
}

#define FADE_SPEED 60
void aciCancelMatrix(void) {
	_iSTORE_OFFS_;

	int i, num2, timer = 0;

	iScreenObject *m_owner = NULL, *m2_owner = NULL;
	iBitmapElement *b, *b1;

	b = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MATRIX_BORDER_ID];
	b1 = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_SMATRIX_BORDER_ID];
	if (b)
		m_owner = (iScreenObject *)b->owner;
	if (b1)
		m2_owner = (iScreenObject *)b1->owner;

	unsigned char *fon_buf;

	int v_flag = XGR_MouseVisible();
	if (v_flag)
		XGR_MouseHide();

#ifndef _ACI_NO_SHOP_ANIMATION_
	num2 = vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters2;
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_CLOSE);
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->loadData();
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	SOUND_GATE();

	timer = 0;
	while (timer < num2) {
		timer = 0;
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}
#endif

	vangers::legacy::act_int_dispatcher()->cancel_matrix();

	aci_setMatrixBorder();
	aci_setScMatrixBorder();

	if (m_owner) {
		m_owner->putfon();
		m_owner->redraw();
	}
	if (m2_owner) {
		m2_owner->curHeightScale = 0;
		m2_owner->putfon();
		m2_owner->redraw();
	}

	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);

	if (vangers::legacy::act_int_dispatcher()->curMatrix)
		vangers::legacy::act_int_dispatcher()->curMatrix->redraw();

#ifdef _ACI_NO_SHOP_ANIMATION_
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
#else
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_OPEN);
	}

	SOUND_GATE();

	timer = 0;
	while (timer < num2) {
		timer = 0;
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->freeData();
	}
	delete[] fon_buf;
#endif

	if (v_flag)
		XGR_MouseShow();

	_iRESTORE_OFFS_;
}

void aciShowScMatrix(void) {
	_iSTORE_OFFS_;

	int i, num2, timer = 0;

	SOUND_GATE();

	iScreenObject *m_owner = NULL;
	iBitmapElement *b;

	b = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_SMATRIX_BORDER_ID];
	if (b)
		m_owner = (iScreenObject *)b->owner;

	unsigned char *fon_buf;

	int v_flag = XGR_MouseVisible();
	if (v_flag)
		XGR_MouseHide();

#ifndef _ACI_NO_SHOP_ANIMATION_
	num2 = vangers::legacy::act_int_dispatcher()->curLocData->numMatrixShutters2;
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_CLOSE);
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->loadData();
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	timer = 0;
	while (timer < num2) {
		timer = 0;
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}
#endif

	aci_setScMatrixBorder();

	if (m_owner) {
		m_owner->curHeightScale = 256;
		m_owner->putfon();
		m_owner->redraw();
	}

	put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);

	if (vangers::legacy::act_int_dispatcher()->curMatrix)
		vangers::legacy::act_int_dispatcher()->curMatrix->redraw();

	vangers::legacy::act_int_dispatcher()->secondMatrix->redraw();

#ifdef _ACI_NO_SHOP_ANIMATION_
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
#else
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->prepare(ACI_SHUTTER_OPEN);
	}

	SOUND_GATE();

	timer = 0;
	while (timer < num2) {
		timer = 0;
		for (i = 0; i < num2; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Quant();
		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
		for (i = 0; i < num2; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->Redraw();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		xtClearMessageQueue();
	}
	for (i = 0; i < num2; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->MatrixShutters2[i]->freeData();
	}
	delete[] fon_buf;
#endif

	if (v_flag)
		XGR_MouseShow();

	_iRESTORE_OFFS_;
}

#define ACI_DOOR_DELAY 10
void aciShowLocation(void) {
	int i, timer, max_timer = 0;

	//	  StopCDTRACK();
	SlowCDTRACK();

	_iSTORE_OFFS_;

	unsigned char *fon_buf;

	aciAutoSave();

#ifdef _ACI_NO_SHOP_ANIMATION_
	vangers::legacy::ml_dispatcher()->quant();
	vangers::legacy::ml_dispatcher()->flush();
	XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
	XGR_SetPal(iscrPal, 0, 255);
	XGR_MouseShow();
	return;
#endif

	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numGateShutters;

	if (!max_timer) {
		vangers::legacy::ml_dispatcher()->quant();
		vangers::legacy::ml_dispatcher()->flush();
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		i_evince_pal(iscrPal, 8);
		XGR_MouseShow();
		return;
	}

	if (XGR_MouseVisible())
		XGR_MouseHide();
	/*
		for(i = 0; i < max_timer; i ++){
			aScrDisp -> curLocData -> GateShutters[i] -> loadData();
			aScrDisp -> curLocData -> GateShutters[i] -> prepare(ACI_SHUTTER_OPEN);
		}
	*/
	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	vangers::legacy::ml_dispatcher()->quant();
	vangers::legacy::ml_dispatcher()->flush(0);
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	// TODO: stalkerg Створки сломаны тут!
	for (i = 0; i < max_timer; i++)
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

	XGR_Flip();
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	// i_evince_pal(iscrPal,8);

	Uint64 door_timer = CLOCK();
	for (i = 0; i < ACI_DOOR_DELAY; i++) {
		while (CLOCK() < door_timer + I_TIME_DELTA) {
			xtClearMessageQueue();
		}
		SlowCDTRACK();
		door_timer = CLOCK();
	}

	SOUND_GATE();

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < max_timer; i++) {
			timer += vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Quant();
			SlowCDTRACK();
		}

		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

		for (i = 0; i < max_timer; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

		// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		XGR_Flip();

		xtClearMessageQueue();
	}

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->freeData();
	}
	delete[] fon_buf;

	StopCDTRACK();
	XGR_MouseShow();

	_iRESTORE_OFFS_;
}

void aciOpenGate(void) {
	int i, timer, max_timer = 0;

	_iSTORE_OFFS_;

	unsigned char *fon_buf;

#ifdef _ACI_NO_SHOP_ANIMATION_
	XGR_MouseShow();
	return;
#endif
	SOUND_GATE();

	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numGateShutters;

	if (!max_timer) {
		XGR_MouseShow();
		return;
	}

	if (XGR_MouseVisible())
		XGR_MouseHide();

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->loadData();
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->prepare(ACI_SHUTTER_OPEN);
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

	for (i = 0; i < max_timer; i++)
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < max_timer; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Quant();

		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

		for (i = 0; i < max_timer; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

		// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		xtClearMessageQueue();
	}

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->freeData();
	}
	delete[] fon_buf;

	XGR_MouseShow();
	iKeyClear();

	_iRESTORE_OFFS_;
}

void aciHideLocation(void) {
	int i, timer, max_timer = 0;

	_iSTORE_OFFS_;

	unsigned char *fon_buf;

#ifdef _ACI_NO_SHOP_ANIMATION_
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	return;
#endif

	SOUND_GATE();

	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numGateShutters;

	if (!max_timer) {
		XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		return;
	}

	int v_flag = XGR_MouseVisible();
	if (v_flag)
		XGR_MouseHide();

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->loadData();
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->prepare(ACI_SHUTTER_CLOSE);
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	vangers::legacy::ml_dispatcher()->quant();
	vangers::legacy::ml_dispatcher()->flush();
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < max_timer; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Quant();

		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

		for (i = 0; i < max_timer; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

		// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		xtClearMessageQueue();
	}

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->freeData();
	}
	delete[] fon_buf;

	if (v_flag)
		XGR_MouseShow();

	_iRESTORE_OFFS_;

	//	StartWTRACK();
}

void aciCloseGate(void) {
	int i, timer, max_timer = 0;

	_iSTORE_OFFS_;

	unsigned char *fon_buf;

#ifdef _ACI_NO_SHOP_ANIMATION_
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	return;
#endif

	SOUND_GATE();

	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numGateShutters;

	if (!max_timer) {
		// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		return;
	}

	int v_flag = XGR_MouseVisible();

	if (v_flag)
		XGR_MouseHide();

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->loadData();
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->prepare(ACI_SHUTTER_CLOSE);
	}

	fon_buf = new unsigned char[XGR_MAXX * XGR_MAXY];
	i_get_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);

	timer = 0;
	while (timer < max_timer) {
		timer = 0;
		for (i = 0; i < max_timer; i++)
			timer += vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Quant();

		i_put_scrfon(0, 0, XGR_MAXX, XGR_MAXY, fon_buf);

		for (i = 0; i < max_timer; i++)
			vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();

		// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		xtClearMessageQueue();
	}

	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->freeData();
	}
	delete[] fon_buf;

	_iRESTORE_OFFS_;
}

void i_get_scrfon(int x, int y, int sx, int sy, unsigned char *buf) {
	int i, index, s_index;
	unsigned char *p = (unsigned char *)XGR_VIDEOBUF;

	index = 0;
	s_index = x + y * XGR_MAXX;

	for (i = 0; i < sy; i++) {
		memcpy(buf + index, p + s_index, sx);
		index += sx;
		s_index += XGR_MAXX;
	}
}

void i_put_scrfon(int x, int y, int sx, int sy, unsigned char *buf) {
	int i, index, s_index;
	unsigned char *p = (unsigned char *)XGR_VIDEOBUF;

	index = 0;
	s_index = x + y * XGR_MAXX;

	for (i = 0; i < sy; i++) {
		memcpy(p + s_index, buf + index, sx);
		index += sx;
		s_index += XGR_MAXX;
	}
}

void iShopForcedExit(void) {
	/*
		if(iScrDisp -> ActiveEv){
			iScrDisp -> ActiveEv -> flags &= ~EV_ACTIVE;
			iScrDisp -> ActiveEv = NULL;
		}
		iScrDisp -> key_trap(AML_FORCED_EXIT_CODE);
	*/
	iForcedExitFlag = 1;
}

void iLockShop(void) {
	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button04");
	if (p)
		p->flags |= OBJ_LOCKED;
}

void iUnlockShop(void) {
	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button04");
	if (p)
		p->flags &= ~OBJ_LOCKED;
}

void iLockExit(void) {
	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button01");
	if (p)
		p->flags |= OBJ_LOCKED;
}

void iUnlockExit(void) {
	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->get_object("Button01");
	if (p)
		p->flags &= ~OBJ_LOCKED;
}

void iSaveData(void) {
#ifndef _ACI_SKIP_MAINMENU_
	vangers::settings::capture_settings_from_interface();
	vangers::settings::save_settings();
#endif
}

void iLoadData(void) {
	vangers::settings::apply_settings_to_interface();

	vangers::legacy::auto_run() = iGetOptionValue(iAUTO_ACCELERATION);

	iHandleExtEvent(iEXT_UPDATE_SOUND_MODE);
	iHandleExtEvent(iEXT_UPDATE_MUSIC_MODE);
	iHandleExtEvent(iEXT_UPDATE_TUTORIAL_MODE);
	iHandleExtEvent(iEXT_UPDATE_SOUND_VOLUME);
	iHandleExtEvent(iEXT_UPDATE_MUSIC_VOLUME);

	iHandleExtEvent(iEXT_UPDATE_FPS_MODE);

	iHandleExtEvent(iEXT_INIT_KEEP_OPTIONS);

	iHandleExtEvent(iEXT_INIT_JOYSTICK);
	iHandleExtEvent(iEXT_INIT_PROXY);
	iHandleExtEvent(iEXT_INIT_PORT);
}

void iMS_Movement(int v, int x, int y) {
	vangers::legacy::iscreen_dispatcher()->flags |= MS_MOVED;

	vangers::legacy::mouse_prev_x() = vangers::legacy::mouse_x();
	vangers::legacy::mouse_prev_y() = vangers::legacy::mouse_y();

	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	if (vangers::legacy::act_int_log())
		aMS_Movement(v, x, y);
}

void iKeyTrap(int k) {
	if (!iPause) {
		if (!vangers::legacy::iscreen_dispatcher()->ActiveEv) {
			if (!vangers::legacy::act_int_log()) {
				vangers::legacy::iscreen_dispatcher()->CheckScanCode(k);
			} else {
				vangers::legacy::ml_dispatcher()->key_trap(k, AML_KEY);
				vangers::legacy::act_int_dispatcher()->iKeyTrap(k);
			}

			if (!(vangers::legacy::iscreen_dispatcher()->flags & SD_LOCK_EVENTS)) {
				if (vangers::legacy::layout_escave_input_hook() == nullptr ||
					!vangers::legacy::layout_escave_input_hook()(k, vangers::legacy::mouse_x(), vangers::legacy::mouse_y())) {
					vangers::legacy::iscreen_dispatcher()->curScr->CheckScanCode(k);
				}
			}
		}
	}
}

static int gamepad_menu_navigation_code(SDL_GamepadButton button) {
	switch (button) {
	case SDL_GAMEPAD_BUTTON_DPAD_UP:
		return SDL_SCANCODE_UP;
	case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
		return SDL_SCANCODE_DOWN;
	case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
		return SDL_SCANCODE_LEFT;
	case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
		return SDL_SCANCODE_RIGHT;
	default:
		return button | SDLK_GAMEPAD_BUTTON_MASK;
	}
}

static bool gamepad_shop_active() {
	return vangers::legacy::act_int_log() && vangers::legacy::act_int_dispatcher() && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN_INV_MODE);
}

static bool gamepad_shop_menu_active() {
	if (!gamepad_shop_active())
		return false;
	fncMenu *menu = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	return menu && (menu->flags & FM_ACTIVE);
}

static int gamepad_shop_back_code() {
	return gamepad_shop_menu_active() ? SDL_SCANCODE_RETURN : SDL_SCANCODE_TAB;
}

static int gamepad_shop_category_code(SDL_GamepadButton button) {
	int category;
	switch (vangers::legacy::ev_line_id()) {
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
	case CHANGE_2_WEAPONS_MODE:
		category = 0;
		break;
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
	case CHANGE_2_MECHOS_MODE:
		category = 1;
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
	case CHANGE_2_ITEMS_MODE:
		category = 2;
		break;
	default:
		return button | SDLK_GAMEPAD_BUTTON_MASK;
	}

	if (button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
		category = (category + 2) % 3;
	else if (button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
		category = (category + 1) % 3;
	else
		return button | SDLK_GAMEPAD_BUTTON_MASK;

	switch (category) {
	case 0:
		return SDL_SCANCODE_F1;
	case 1:
		return SDL_SCANCODE_F2;
	default:
		return SDL_SCANCODE_F3;
	}
}

void i_mem_putspr(int x, int y, int sx, int sy, unsigned char *ptr) {
	int i, j, _x, _y, _x1, _y1, _sx, _sy, dx = 0, dy = 0;
	unsigned char *scrBuf, *memBuf;

	_x = (x > 0) ? x : 0;
	_y = (y > 0) ? y : 0;

	dx = _x - x;
	dy = _y - y;

	_x1 = (x + sx < XGR_MAXX) ? (x + sx) : XGR_MAXX;
	_y1 = (y + sy < XGR_MAXY) ? (y + sy) : XGR_MAXY;

	_sx = _x1 - _x;
	_sy = _y1 - _y;

	if (_sx <= 0 || _sy <= 0)
		return;

	scrBuf = (unsigned char *)XGR_VIDEOBUF + _y * XGR_MAXX + _x;
	memBuf = ptr + dy * sx + dx;

	for (i = 0; i < _sy; i++) {
		for (j = 0; j < _sx; j++) {
			if (memBuf[j]) {
				scrBuf[j] = memBuf[j];
			}
		}
		scrBuf += XGR_MAXX;
		memBuf += sx;
	}
}

void iKeyClear(void) {
	KeyBuf->clear();
}

// Polls SDL input while the game is blocked in a synchronous network wait.
// Returns true when the user pressed Escape to cancel the operation.
static bool iConnectCancelPoll(void) {
	SDL_PumpEvents();

	bool cancelled = false;
	SDL_Event event;
	// Drain queued key presses: none of them are meaningful until the network
	// operation finishes, and leaving Escape in the queue would trigger the
	// "back" action right after we return to the menu.
	while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_DOWN) > 0) {
		if (event.key.scancode == SDL_SCANCODE_ESCAPE)
			cancelled = true;
	}
	return cancelled;
}

static void iArmConnectCancel(void) {
	XSocketResetCancel();
	XSocketSetWaitCallback(&iConnectCancelPoll);
}

static void iDisarmConnectCancel(void) {
	XSocketSetWaitCallback(nullptr);
	XSocketResetCancel();
}

static void iSetCancelHint(iScreen *screen) {
	if (!screen)
		return;
	iStringElement *el = (iStringElement *)screen->get_object("CancelHintStr");
	if (!el)
		return;
	if (!vangers::legacy::hfont_table() || el->font < 0 || el->font >= vangers::legacy::num_fonts())
		return;
	const char *text = (lang() == RUSSIAN) ? "ESC - ОТМЕНА" : "ESC - CANCEL";
	const std::string encoded = vangers::settings::utf8_to_cp866(text);
	el->init_string(encoded.c_str());
	el->init_size();
	el->init_align();
	iScreenObject *obj = (iScreenObject *)el->owner;
	if (obj)
		obj->flags |= OBJ_REINIT | OBJ_MUST_REDRAW;
}

static void iShowConnectError(void) {
	if (network_last_connect_error.empty())
		return;
	SDL_ShowSimpleMessageBox(
		SDL_MESSAGEBOX_ERROR, "Vangers", network_last_connect_error.c_str(), XGR_Obj.get_window()
	);
	ErrH.Log(network_last_connect_error.c_str());
	network_last_connect_error.clear();
}

static void iInitCancelHints(void) {
	iSetCancelHint((iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen"));
	iSetCancelHint((iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Identification screen2"));
	iSetCancelHint((iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Searching screen"));
}

void iHandleExtEvent(int code, int data) {
	int mode;
	switch (code) {
	case iEXT_INIT_SOCKETS:
		XSocketInit();
		iInitCancelHints();
		iGetIP();
		break;
	case iEXT_INIT_PORT:
		iServerPort = atoi(iGetOptionValueCHR(iSERVER_PORT));
		break;
	case iEXT_RESTORE_PORT:
		iSetOptionValueCHR(iSERVER_PORT, "2197");
		iServerPort = 2197;
		break;
	case iEXT_SELECT_HALL:
		vangers::legacy::cur_hall() = data;
		iPrepareHallOfFame();
		break;
	case iEXT_INIT_PROXY:
		iInitProxyOptions();
		break;
	case iEXT_INIT_JOYSTICK_OBJ:
		iBlockGamepadOption(XGamepadIsAvailable());
		break;
	case iEXT_INIT_JOYSTICK: {
		auto &manager = vangers::settings::settings_manager();
		if (!manager.is_loaded())
			manager.load();
		manager.get_mutable().input.controller.enabled = iGetOptionValue(iJOYSTICK_TYPE) != 0;
		break;
	}
	case iEXT_UPDATE_SOUND_MODE:
		if (!iGetOptionValue(iSOUND_ON)) {
			vangers::legacy::effect_in_use_priory() = 1;
			EffectsOn(!vangers::legacy::screen_active());
			vangers::legacy::mute_log() = 0;
		} else {
			EffectsOff();
		}
		break;
	case iEXT_UPDATE_TUTORIAL_MODE:
		if (iGetOptionValue(iTUTORIAL_ON))
			XGR_MouseObj.DisablePrompt();
		else
			XGR_MouseObj.EnablePrompt();
		break;
	case iEXT_UPDATE_FPS_MODE:
		iSetFPS(iGetOptionValue(iFPS_60));
		break;
	case iEXT_UPDATE_MUSIC_MODE:
#ifndef _NO_CDAUDIO_
		//			mode = xsGetStatusCD();
		mode = xsGetStatusMusic();
		if (!iGetOptionValue(iMUSIC_ON)) {
			vangers::legacy::music_on() = 1;
			if (vangers::legacy::current_world() != -1) {
				if (mode != XCD_PLAYING) {
					vangers::legacy::is_main_menu() ? StartCDTRACK() : StartWTRACK();
				}
			}
		} else {
			if (mode == XCD_PLAYING) {
				StopCDTRACK();
			}
			vangers::legacy::music_on() = 0;
		}
		//			SoundVolumeCD = xsGetVolumeCD();
		vangers::legacy::sound_volume_cd() = xsGetVolumeMusic();
#endif
		break;
	case iEXT_UPDATE_MUSIC_VOLUME:
#ifndef _NO_CDAUDIO_
		//			xsSetVolumeCD(iGetOptionValue(iMUSIC_VOLUME_CUR)*256/iGetOptionValue(iMUSIC_VOLUME_MAX));
		xsSetVolumeMusic(
			iGetOptionValue(iMUSIC_VOLUME_CUR) * 256 / iGetOptionValue(iMUSIC_VOLUME_MAX)
		);
		//			SoundVolumeCD = xsGetVolumeCD();
		vangers::legacy::sound_volume_cd() = xsGetVolumeMusic();
#endif
		break;
	case iEXT_UPDATE_SOUND_VOLUME:
		if (!vangers::legacy::mute_log() && vangers::legacy::effect_in_use_priory()) {
			if (!iGetOptionValue(iSOUND_ON)) {
				SetSoundVolume(
					iGetOptionValue(iSOUND_VOLUME_CUR) * 256 / iGetOptionValue(iSOUND_VOLUME_MAX)
				);
			}
		}
		break;
	case iEXT_PREPARE_SLOTS:
		iPrepareSaveNames();
		break;
	case iEXT_SET_SLOT:
		iSlotNumber = data;
		break;
		//		case iEXT_INIT_SERVERS_LIST:
		//			iFirstServerPtr = avaible_servers.first();
		//			iInitServersList();
		//			break;
	case iEXT_INIT_iSERVERS_LIST:
		iFirstServerPtr = avaible_servers.first();
		iInitServersList();
		break;
		//		case iEXT_UPDATE_SERVERS_LIST:
		//			iUpdateServersList();
		//			break;
	case iEXT_UPDATE_iSERVERS_LIST:
		iUpdateServersList();
		break;
		//		case iEXT_UP_SERVERS_LIST:
		//			iServersListUp();
		//			break;
	case iEXT_UP_iSERVERS_LIST:
		iServersListUp();
		break;
		//		case iEXT_DN_SERVERS_LIST:
		//			iServersListDown();
		//			break;
	case iEXT_DN_iSERVERS_LIST:
		iServersListDown();
		break;
	case iEXT_SAVE_GAME:
		if (vangers::legacy::act_int_log() && !iPause && !vangers::legacy::network_on()) {
			if (!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM)) {
				iPause = 1;
				acsScreenID = vangers::legacy::act_int_dispatcher()->curLocData->SaveScreenID;
			}
		}
		break;
	case iEXT_CHOOSE_SERVER:
		iCurServer = data;
		break;
	case iEXT_CHECK_SERVER_CONFIG: {
		// The response fetch below can block for a long time as well, so keep
		// Escape cancellation active while it runs.
		iArmConnectCancel();
		const int configured = is_current_server_configured(
			iGetOptionValueCHR(iSERVER_NAME),
			&vangers::legacy::my_server_data(),
			&z_my_server_data,
			vangers::legacy::runtime().network_session
		);
		iDisarmConnectCancel();
		if (configured < 0) {
			vangers::legacy::ev_line_id() = 100; // cancelled: stay on the connection screen
			break;
		}
		if (configured) {
			iUpdateOptionValue(iSERVER_NAME);
			iSetMultiGameParameters();
			iUpdateMultiGameName();
			vangers::legacy::ev_line_id() = 3;
		} else {
			iUpdateMultiGameName();
			vangers::legacy::ev_line_id() = 4;
		}
		// #ifdef ZMOD_BETA
		vangers::legacy::net_rnd().Init(vangers::legacy::my_server_data().InitialRND);
		// #endif
		break;
	}
	case iEXT_CHECK_END_FLAG:
		if (iEndGameFlag) {
			vangers::legacy::ev_line_id() = 1;
			iEndGameFlag = 0;
		} else
			vangers::legacy::ev_line_id() = 3;
		break;
	case iEXT_CONNECT:
		iConnect2Server();
		break;
	case iEXT_FIRST_SEARCH:
		if (!iFirstServerSearch) {
			//				  iFirstServerSearch = 1;
			vangers::legacy::ev_line_id() = 1;
		} else
			vangers::legacy::ev_line_id() = 2;
		break;
	case iEXT_INIT_CONTROL:
		iInitControlKey(data & 0xFF, (data >> 8) & 0xFF);
		break;
	case iEXT_DELETE_CONTROL:
		iDeleteControlKey(data & 0xFF, (data >> 8) & 0xFF);
		break;
	case iEXT_RESET_CONTROLS:
		iResetControls();
		iInitControlObjects();
		break;
	case iEXT_UPDATE_OPTION:
		iUpdateOptionValue(data);
		break;
	case iEXT_SELECT_GAME:
		vangers::legacy::cur_multi_game() = data;
		iUpdateMultiGameName();
		break;
	case iEXT_SEND_CONFIG_DATA: {
		iGetMultiGameParameters();
		iArmConnectCancel();
		const int sent = send_server_data(
			iGetOptionValueCHR(iSERVER_NAME),
			&vangers::legacy::my_server_data(),
			&z_my_server_data,
			vangers::legacy::runtime().network_session
		);
		iDisarmConnectCancel();
		if (sent < 0) {
			vangers::legacy::ev_line_id() = 100; // cancelled: return to the connection screen
			break;
		}
		if (!sent) {
			iUpdateOptionValue(iSERVER_NAME);
			iUpdateMultiGameName();
			iSetMultiGameParameters();
			vangers::legacy::ev_line_id() = 3;
		} else {
			iUpdateOptionValue(iSERVER_NAME);
			iUpdateMultiGameName();
			vangers::legacy::ev_line_id() = 4;
		}
		// #ifdef ZMOD_BETA
		vangers::legacy::net_rnd().Init(vangers::legacy::my_server_data().InitialRND);
		// #endif
		break;
	}
	case iEXT_CHOOSE_PARAMS_SCREEN:
		vangers::legacy::ev_line_id() = vangers::legacy::cur_multi_game() + 1;
		break;
	case iEXT_ACTIVATE_CHAT:
		if (!vangers::legacy::chat_on()) {
			vangers::legacy::screen_chat() = 1;
			iChatInit();
		}
		break;
	case iEXT_DEACTIVATE_CHAT:
		if (vangers::legacy::chat_on()) {
			iChatFinit();
			put_map(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y);
			// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
		}
		break;
	case iEXT_LOCK_PARAMS:
		iLockMultiGameParameters();
		break;
	case iEXT_UNLOCK_PARAMS:
		iUnlockMultiGameParameters();
		break;
	case iEXT_DISCONNECT:
		disconnect_from_server(vangers::legacy::runtime().network_session);
		vangers::legacy::network_on() = 0;
		break;
	case iEXT_INIT_KEEP_OPTIONS:
		iInitKeepOptions();
		break;
	case iEXT_KEEP_CLEAN_UP:
		iKeepCleanUp();
		break;
	case iEXT_INIT_RESULT:
		iPreparePlayerResults(data);
		break;
	case iEXT_CREATE_SERVER:
		iCreateServer();
		break;
	case iEXT_PREPARE_MP_RESULTS:
		iPrepareResults();
		break;
		// case iFULLSCREEN:
		//	std::cout<<"iFULLSCREEN"<<std::endl;
		//	break;
	}
}

void iPrepareSaveNames(void) {
	int i, len, time_len;
	XBuffer XBuf;
	XBuffer XBufStr;
	XStream fh(0);

	iScreen *scr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("Loading screen");
	iScreenObject *obj, *obj1;
	if (!scr)
		return;
	iStringElement *el, *el1;

	for (i = 0; i <= ACS_NUM_SLOTS; i++) {
		XBuf.init();
		XBufStr.init();
		XBuf < "savegame/save";
		if (i < 10)
			XBuf < "0";
		XBuf <= i < ".dat";

		XBufStr < "SlotStr" <= i;
		el = (iStringElement *)scr->get_object(XBufStr.address());

		XBufStr.init();
		XBufStr < "SlotStrTime" <= i;
		el1 = (iStringElement *)scr->get_object(XBufStr.address());

		if (el) {
			obj = (iScreenObject *)el->owner;
			if (el1) {
				obj1 = (iScreenObject *)el1->owner;
			}
			if (fh.open(XBuf.address(), XS_IN)) {
				fh > len;

				time_len = (len >> 16) & 0xFF;
				len &= 0xFF;

				fh.read(el->string, len);
				el->string[len] = 0;

				if (el1) {
					if (time_len) {
						fh.read(el1->string, time_len);
						el1->string[time_len] = 0;
						obj1->flags &= ~OBJ_LOCKED;
					} else {
						el1->string[0] = 0;
						obj1->flags |= OBJ_LOCKED;
					}
				}
				fh.close();
				obj->flags &= ~OBJ_LOCKED;
			} else {
				strcpy(el->string, iSTR_EMPTY_SLOT);
				obj->flags |= OBJ_LOCKED;
				if (el1) {
					el1->string[0] = 0;
					obj1->flags |= OBJ_LOCKED;
				}
			}
			el->init_size();
			el->init_align();
			obj->flags |= OBJ_REINIT;
			if (el1) {
				el1->init_size();
				el1->init_align();
				obj1->flags |= OBJ_REINIT;
			}
		}
	}
}

void iUpdateServersList() {
	vangers::legacy::ev_line_id() = 1;
	iArmConnectCancel();
	avaible_servers.find_servers_in_the_internet(iGetOptionValueCHR(iHOST_NAME), iServerPort);
	const bool cancelled = XSocketWasCancelled();
	iDisarmConnectCancel();
	iFirstServerPtr = avaible_servers.first();
	iInitServersList();
	if (cancelled) {
		// Return to the connection screen instead of an empty server list.
		vangers::legacy::ev_line_id() = 101;
		return;
	}
	if (!network_last_connect_error.empty()) {
		iShowConnectError();
		vangers::legacy::ev_line_id() = 101;
	}
}

void iInitServersList() {
	int i, sz;
	iScreen *scr;
	iStringElement *el;
	iScreenObject *obj;
	XBuffer XBuf;
	ServerFindChain *p;

	scr = (iScreen *)vangers::legacy::iscreen_dispatcher()->get_object("iSearch server screen");
	if (!scr)
		return;

	p = iFirstServerPtr;

	for (i = 0; i < ACI_NUM_SERVERS; i++) {
		XBuf.init();
		XBuf < "ServerStr" <= i;
		el = (iStringElement *)scr->get_object(XBuf.address());
		if (el) {
			obj = (iScreenObject *)el->owner;
			memset(el->string, 0, ACI_SERVER_NAME_LEN + 1);
			if (p) {
				sz = strlen(p->name);
				if (sz > ACI_SERVER_NAME_LEN)
					memcpy(el->string, p->name, ACI_SERVER_NAME_LEN);
				else
					strcpy(el->string, p->name);
				p = p->next;
				obj->flags &= ~OBJ_LOCKED;
			} else
				obj->flags |= (OBJ_LOCKED | OBJ_NOT_UNLOCK);
			el->init_size();
			el->init_align();
			obj->flags |= OBJ_MUST_REDRAW;
		}
	}
}

void iServersListUp() {
	int i;
	ServerFindChain *p = iFirstServerPtr;
	for (i = 0; i < ACI_NUM_SERVERS; i++) {
		if (p)
			p = p->prev;
	}
	if (p) {
		iFirstServerPtr = p;
		iInitServersList();
	}
}

void iServersListDown() {
	int i;
	ServerFindChain *p = iFirstServerPtr;
	for (i = 0; i < ACI_NUM_SERVERS; i++) {
		if (p)
			p = p->next;
	}
	if (p) {
		iFirstServerPtr = p;
		iInitServersList();
	}
}

void iConnect2Server(void) {
	int i;
	ServerFindChain *p = iFirstServerPtr;
	for (i = 0; i < iCurServer; i++) {
		p = p->next;
	}
	if (!p)
		vangers::legacy::ev_line_id() = 1;
	else {
		iArmConnectCancel();
		const int result = NetInit(p);
		iDisarmConnectCancel();
		if (result > 0) {
			vangers::legacy::ev_line_id() = 2;
		} else if (result < 0) {
			vangers::legacy::ev_line_id() = 100; // cancelled by the user
		} else {
			if (!network_last_connect_error.empty()) {
				iShowConnectError();
				// Stay on the connection screen so the player can retry.
				vangers::legacy::ev_line_id() = 100;
			} else {
				vangers::legacy::ev_line_id() = 1; // ordinary connection failure -> Failed screen
			}
		}
	}
}

ServerFindChain *iGetCurServer(void) {
	int i;
	ServerFindChain *p = iFirstServerPtr;
	for (i = 0; i < iCurServer; i++) {
		p = p->next;
	}
	return p;
}

#ifdef _LEGACY_VS_DEBUG
int iMapShotCount = 0;
void iMapShot(void) {
	unsigned char *p;
	XBuffer XBuf;
	XStream fh;

	XBuf < "imapshot";
	if (iMapShotCount < 10)
		XBuf < "0";

	XBuf <= iMapShotCount < ".bmp";
	fh.open(XBuf.address(), XS_OUT);

	p = new unsigned char[I_RES_X * I_RES_Y];
	get_buf(vangers::legacy::screen_offs(), 0, I_RES_X, I_RES_Y, p);

	fh < (short)I_RES_X < (short)I_RES_Y;
	fh.write(p, I_RES_X * I_RES_Y);

	fh.close();
	iMapShotCount++;
	delete p;
}
#endif

void iSoundQuant(int value) {
	switch (value) {
	case ACI_NOISE_SOUND:
		SOUND_NOISE();
		break;
	case ACI_SPEECH0_SOUND:
		SOUND_TALK0();
		break;
	case ACI_SPEECH1_SOUND:
		SOUND_TALK1();
		break;
	case ACI_SPEECH2_SOUND:
		SOUND_TALK2();
		break;
	case ACI_SPEECH3_SOUND:
		SOUND_TALK2();
		break;
	case ACI_WND_SOUND:
		SOUND_WINDOW();
		break;
	case ACI_GATE_SOUND:
		SOUND_GATE();
		break;
	case ACI_L0_OUTIN_SOUND:
	case ACI_L2_OUTIN_SOUND:
		SOUND_OUTIN();
		break;
	case ACI_L0_SWARM_SOUND:
	case ACI_L1_SWARM_SOUND:
		SOUND_SWARM();
		break;
	case ACI_L0_ANGRY_SOUND:
	case ACI_L1_ANGRY_SOUND:
	case ACI_L5_ANGRY_SOUND:
		SOUND_ANGRY();
		break;
	case ACI_L1_STEP0_SOUND:
	case ACI_L2_STEP_SOUND:
	case ACI_L3_STEP_SOUND:
	case ACI_L4_STEP_SOUND:
		SOUND_STEP();
		break;
	case ACI_L2_GETOUT_SOUND:
	case ACI_L3_GETOUT_SOUND:
	case ACI_L5_GETOUT_SOUND:
	case ACI_L6_GETOUT_SOUND:
		SOUND_GETOUT();
		break;
	case ACI_L4_HAND_SOUND:
		SOUND_HAND();
		break;
	case ACI_L5_SCRATCH_SOUND:
	case ACI_L6_SCRATCH_SOUND:
		SOUND_SCRATCH();
		break;
	case ACI_L5_CLAP_SOUND:
	case ACI_L6_CLAP_SOUND:
		SOUND_CLAP();
		break;
	}
}

void iInitControlKey(int id, int num) {
	// Stalkerg
	if (vangers::legacy::screen_last_input() == SDL_SCANCODE_ESCAPE) {
		return;
	}
	// std::cout<<"iInitControlKey id:"<<id<<" num:"<<num<<std::endl;
	iSetControlCode(id, vangers::legacy::screen_last_input(), num);
	iDeleteControl(vangers::legacy::screen_last_input(), id * iKEY_OBJECT_SIZE + num);
}

void iDeleteControlKey(int id, int num) {
	// std::cout<<"iDeleteControlKey"<<std::endl;
	int index;
	iScreenObject *obj;
	iResetControlCode(id, num);

	index = id * iKEY_OBJECT_SIZE + num;

	if (iControlsStr && iControlsStr[index]) {
		strcpy(iControlsStr[index]->string, iSTR_NONE);
		obj = (iScreenObject *)iControlsStr[index]->owner;
		obj->flags |= OBJ_REINIT;
		obj->flags |= OBJ_MUST_REDRAW;
	}
}

int getWID(void) {
	return vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->curLocData->WorldID]->uvsID;
}

void iInitKeepOptions(void) {
	int sz;
	iScreenObject *p;
	if (iGetOptionValue(iKEEP_MODE)) {
		sz = GetKeepSpace();
		iResBuf->init();
		*iResBuf < iSTR_SpaceInUse < " " <= sz < " " < iSTR_MBytes;
		iSetOptionValueCHR(iKEEP_IN_USE, iResBuf->address());
		iSetOptionValueCHR(iKEEP_CLEAN_UP, iSTR_CleanUp);
		p = (iScreenObject *)iGetObject("Graphics screen", "CleanUpObj");
		if (p)
			p->flags &= ~OBJ_LOCKED;
		vangers::legacy::keep_on() = 1;
	} else {
		iSetOptionValueCHR(iKEEP_IN_USE, "");
		iSetOptionValueCHR(iKEEP_CLEAN_UP, "");
		p = (iScreenObject *)iGetObject("Graphics screen", "CleanUpObj");
		if (p)
			p->flags |= OBJ_LOCKED;
		vangers::legacy::keep_on() = 0;
	}
}

void iKeepCleanUp(void) {
	KeepCleanUp();
	iInitKeepOptions();
}

void iCreateServer(void) {
	if (KDWIN::create_server(iServerPort)) {
		vangers::legacy::ev_line_id() = 2;
		iFirstServerPtr = avaible_servers.first();
		iCurServer = 0;
	} else {
		vangers::legacy::ev_line_id() = 1;
	}
}

void iInitStrings(void) {
	if (lang() == RUSSIAN) {
		iSTR_WORLD_NONE_CHAR = iSTR_WORLD_NONE_CHAR2;
		iSTR_WORLD_FOSTRAL_CHAR = iSTR_WORLD_FOSTRAL_CHAR2;
		iSTR_WORLD_GLORX_CHAR = iSTR_WORLD_GLORX_CHAR2;
		iSTR_WORLD_NECROSS_CHAR = iSTR_WORLD_NECROSS_CHAR2;
		iSTR_WORLD_XPLO_CHAR = iSTR_WORLD_XPLO_CHAR2;
		iSTR_WORLD_KHOX_CHAR = iSTR_WORLD_KHOX_CHAR2;
		iSTR_WORLD_BOOZEENA_CHAR = iSTR_WORLD_BOOZEENA_CHAR2;
		iSTR_WORLD_WEEXOW_CHAR = iSTR_WORLD_WEEXOW_CHAR2;
		iSTR_WORLD_HMOK_CHAR = iSTR_WORLD_HMOK_CHAR2;
		iSTR_WORLD_THREALL_CHAR = iSTR_WORLD_THREALL_CHAR2;
		iSTR_WORLD_ARK_A_ZNOY_CHAR = iSTR_WORLD_ARK_A_ZNOY_CHAR2;
		iSTR_COLOR_GREEN_CHAR = iSTR_COLOR_GREEN_CHAR2;
		iSTR_COLOR_ORANGE_CHAR = iSTR_COLOR_ORANGE_CHAR2;
		iSTR_COLOR_BLUE_CHAR = iSTR_COLOR_BLUE_CHAR2;
		iSTR_COLOR_YELLOW_CHAR = iSTR_COLOR_YELLOW_CHAR2;
		iSTR_COLOR_RED_CHAR = iSTR_COLOR_RED_CHAR2;
		iSTR_COLOR_WHITE_CHAR = iSTR_COLOR_WHITE_CHAR2;
		iSTR_COLOR_GRAY_CHAR = iSTR_COLOR_GRAY_CHAR2;
		iSTR_COLOR_BLACK_CHAR = iSTR_COLOR_BLACK_CHAR2;
		iSTR_COLOR_CAMOUFLAGE_CHAR = iSTR_COLOR_CAMOUFLAGE_CHAR2;
		iSTR_COLOR_PATROL_CHAR = iSTR_COLOR_PATROL_CHAR2;
		iSTR_MUTE_ALL = iSTR_MUTE_ALL2;
		iSTR_CLEAR_LOG = iSTR_CLEAR_LOG2;
		iSTR_BACKGROUND = iSTR_BACKGROUND2;
		iSTR_LEAVE_CHAT = iSTR_LEAVE_CHAT2;
		iSTR_All = iSTR_All2;
		iSTR_Yellow = iSTR_Yellow2;
		iSTR_Orange = iSTR_Orange2;
		iSTR_Blue = iSTR_Blue2;
		iSTR_Green = iSTR_Green2;
		iSTR_Red = iSTR_Red2;
		iSTR_White = iSTR_White2;
		iSTR_Gray = iSTR_Gray2;
		iSTR_Black = iSTR_Black2;
		iSTR_Camouflage = iSTR_Camouflage2;
		iSTR_Patrol = iSTR_Patrol2;
		iSTR_CleanUp = iSTR_CleanUp2;
		iSTR_SpaceInUse = iSTR_SpaceInUse2;
		iSTR_MBytes = iSTR_MBytes2;

		iSTR_MP_Kills = iSTR_MP_Kills2;
		iSTR_MP_Deaths = iSTR_MP_Deaths2;
		iSTR_MP_DeathTimeMin = iSTR_MP_DeathTimeMin2;
		iSTR_MP_DeathTimeMax = iSTR_MP_DeathTimeMax2;
		iSTR_MP_Kills_rate = iSTR_MP_Kills_rate2;
		iSTR_MP_Deaths_rate = iSTR_MP_Deaths_rate2;
		iSTR_MP_Ware01_Delivery = iSTR_MP_Ware01_Delivery2;
		iSTR_MP_Ware02_Delivery = iSTR_MP_Ware02_Delivery2;
		iSTR_MP_Min_delivery_time = iSTR_MP_Min_delivery_time2;
		iSTR_MP_Max_delivery_time = iSTR_MP_Max_delivery_time2;
		iSTR_MP_StolenWares = iSTR_MP_StolenWares2;
		iSTR_MP_Wares_lost = iSTR_MP_Wares_lost2;
		iSTR_MP_Total_time = iSTR_MP_Total_time2;
		iSTR_MP_Min_checkpoint_time = iSTR_MP_Min_checkpoint_time2;
		iSTR_MP_Max_checkpoint_time = iSTR_MP_Max_checkpoint_time2;
		iSTR_MP_1st_part_delivery = iSTR_MP_1st_part_delivery2;
		iSTR_MP_2nd_part_delivery = iSTR_MP_2nd_part_delivery2;
		iSTR_MP_Mechos_frame = iSTR_MP_Mechos_frame2;
		iSTR_MP_Mechos_assembled_in = iSTR_MP_Mechos_assembled_in2;
		iSTR_NONE = iSTR_NONE2;
		iSTR_EMPTY_SLOT = iSTR_EMPTY_SLOT2;
		iSTR_Checkpoints_Number = iSTR_Checkpoints_Number2;
		iSTR_DefaultPassword = iSTR_DefaultPassword2;
	} else {
		iSTR_WORLD_NONE_CHAR = iSTR_WORLD_NONE_CHAR1;
		iSTR_WORLD_FOSTRAL_CHAR = iSTR_WORLD_FOSTRAL_CHAR1;
		iSTR_WORLD_GLORX_CHAR = iSTR_WORLD_GLORX_CHAR1;
		iSTR_WORLD_NECROSS_CHAR = iSTR_WORLD_NECROSS_CHAR1;
		iSTR_WORLD_XPLO_CHAR = iSTR_WORLD_XPLO_CHAR1;
		iSTR_WORLD_KHOX_CHAR = iSTR_WORLD_KHOX_CHAR1;
		iSTR_WORLD_BOOZEENA_CHAR = iSTR_WORLD_BOOZEENA_CHAR1;
		iSTR_WORLD_WEEXOW_CHAR = iSTR_WORLD_WEEXOW_CHAR1;
		iSTR_WORLD_HMOK_CHAR = iSTR_WORLD_HMOK_CHAR1;
		iSTR_WORLD_THREALL_CHAR = iSTR_WORLD_THREALL_CHAR1;
		iSTR_WORLD_ARK_A_ZNOY_CHAR = iSTR_WORLD_ARK_A_ZNOY_CHAR1;
		iSTR_COLOR_GREEN_CHAR = iSTR_COLOR_GREEN_CHAR1;
		iSTR_COLOR_ORANGE_CHAR = iSTR_COLOR_ORANGE_CHAR1;
		iSTR_COLOR_BLUE_CHAR = iSTR_COLOR_BLUE_CHAR1;
		iSTR_COLOR_YELLOW_CHAR = iSTR_COLOR_YELLOW_CHAR1;
		iSTR_COLOR_RED_CHAR = iSTR_COLOR_RED_CHAR1;
		iSTR_COLOR_WHITE_CHAR = iSTR_COLOR_WHITE_CHAR1;
		iSTR_COLOR_GRAY_CHAR = iSTR_COLOR_GRAY_CHAR1;
		iSTR_COLOR_BLACK_CHAR = iSTR_COLOR_BLACK_CHAR1;
		iSTR_COLOR_CAMOUFLAGE_CHAR = iSTR_COLOR_CAMOUFLAGE_CHAR1;
		iSTR_COLOR_PATROL_CHAR = iSTR_COLOR_PATROL_CHAR1;
		iSTR_MUTE_ALL = iSTR_MUTE_ALL1;
		iSTR_CLEAR_LOG = iSTR_CLEAR_LOG1;
		iSTR_BACKGROUND = iSTR_BACKGROUND1;
		iSTR_LEAVE_CHAT = iSTR_LEAVE_CHAT1;
		iSTR_All = iSTR_All1;
		iSTR_Yellow = iSTR_Yellow1;
		iSTR_Orange = iSTR_Orange1;
		iSTR_Blue = iSTR_Blue1;
		iSTR_Green = iSTR_Green1;
		iSTR_Red = iSTR_Red1;
		iSTR_White = iSTR_White1;
		iSTR_Gray = iSTR_Gray1;
		iSTR_Black = iSTR_Black1;
		iSTR_Camouflage = iSTR_Camouflage1;
		iSTR_Patrol = iSTR_Patrol1;
		iSTR_CleanUp = iSTR_CleanUp1;
		iSTR_SpaceInUse = iSTR_SpaceInUse1;
		iSTR_MBytes = iSTR_MBytes1;

		iSTR_MP_Kills = iSTR_MP_Kills1;
		iSTR_MP_Deaths = iSTR_MP_Deaths1;
		iSTR_MP_DeathTimeMin = iSTR_MP_DeathTimeMin1;
		iSTR_MP_DeathTimeMax = iSTR_MP_DeathTimeMax1;
		iSTR_MP_Kills_rate = iSTR_MP_Kills_rate1;
		iSTR_MP_Deaths_rate = iSTR_MP_Deaths_rate1;
		iSTR_MP_Ware01_Delivery = iSTR_MP_Ware01_Delivery1;
		iSTR_MP_Ware02_Delivery = iSTR_MP_Ware02_Delivery1;
		iSTR_MP_Min_delivery_time = iSTR_MP_Min_delivery_time1;
		iSTR_MP_Max_delivery_time = iSTR_MP_Max_delivery_time1;
		iSTR_MP_StolenWares = iSTR_MP_StolenWares1;
		iSTR_MP_Wares_lost = iSTR_MP_Wares_lost1;
		iSTR_MP_Total_time = iSTR_MP_Total_time1;
		iSTR_MP_Min_checkpoint_time = iSTR_MP_Min_checkpoint_time1;
		iSTR_MP_Max_checkpoint_time = iSTR_MP_Max_checkpoint_time1;
		iSTR_MP_1st_part_delivery = iSTR_MP_1st_part_delivery1;
		iSTR_MP_2nd_part_delivery = iSTR_MP_2nd_part_delivery1;
		iSTR_MP_Mechos_frame = iSTR_MP_Mechos_frame1;
		iSTR_MP_Mechos_assembled_in = iSTR_MP_Mechos_assembled_in1;
		iSTR_NONE = iSTR_NONE1;
		iSTR_EMPTY_SLOT = iSTR_EMPTY_SLOT1;
		iSTR_Checkpoints_Number = iSTR_Checkpoints_Number1;
		iSTR_DefaultPassword = iSTR_DefaultPassword1;
	}
}

#ifdef iMOVE_MOUSE_OBJECTS

#	define iMOVED_OBJ_COUNT 10
int iMovedObjCount = 0;
iScreenObject *iGetScreenObj(int x, int y) {
	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->objList->last;
	iMovedObjCount++;

	if (iMovedObjCount < iMOVED_OBJ_COUNT) {
		return vangers::legacy::moved_object();
	} else {
		iMovedObjCount = 0;

		if (vangers::legacy::moved_object() && vangers::legacy::moved_object()->CheckXY(x, y))
			return vangers::legacy::moved_object();
		while (p) {
			if (p->CheckXY(x, y))
				return p;
			p = (iScreenObject *)p->prev;
		}
		return NULL;
	}
}

#	define iMOVED_OBJ_X 750
#	define iMOVED_OBJ_Y 550

#	define iMOVED_OBJ_SX 40
#	define iMOVED_OBJ_SY 40

void iShowObjCoords(iScreenObject *p) {
	int x, y, sx, sy;

	XGR_Rectangle(iMOVED_OBJ_X, iMOVED_OBJ_Y, iMOVED_OBJ_SX, iMOVED_OBJ_SY, 0, 0, XGR_FILLED);

	if (vangers::legacy::moved_object()) {
		x = vangers::legacy::moved_object()->PosX - vangers::legacy::screen_offs();
		y = vangers::legacy::moved_object()->PosY;

		iResBuf->init();
		*iResBuf <= x < "\n" <= y;

		sx = XGR_TextWidth(iResBuf->address());
		sy = XGR_TextHeight(iResBuf->address());
		XGR_OutText(
			iMOVED_OBJ_X + (iMOVED_OBJ_SX - sx) / 2,
			iMOVED_OBJ_Y + (iMOVED_OBJ_SY - sy) / 2,
			255,
			iResBuf->address()
		);
	}
	XGR_Flush(iMOVED_OBJ_X, iMOVED_OBJ_Y, iMOVED_OBJ_SX, iMOVED_OBJ_SY);
}

void iMoveMouseObj(int dx, int dy) {
	if (!vangers::legacy::moved_object())
		return;

	vangers::legacy::moved_object()->putfon();
	iregRender(
		vangers::legacy::moved_object()->PosX,
		vangers::legacy::moved_object()->PosY,
		vangers::legacy::moved_object()->PosX + vangers::legacy::moved_object()->SizeX,
		vangers::legacy::moved_object()->PosY + vangers::legacy::moved_object()->SizeY
	);
	put_map(vangers::legacy::moved_object()->PosX, vangers::legacy::moved_object()->PosY, vangers::legacy::moved_object()->SizeX, vangers::legacy::moved_object()->SizeY);
	vangers::legacy::moved_object()->flush();

	vangers::legacy::moved_object()->PosX += dx;
	vangers::legacy::moved_object()->PosY += dy;

	vangers::legacy::moved_object()->nPosX += dx;
	vangers::legacy::moved_object()->nPosY += dy;

	vangers::legacy::moved_object()->getfon();
	vangers::legacy::moved_object()->redraw();
	vangers::legacy::moved_object()->flush();
}

int iSummaryLog = 0;
void iWriteScreenSummary(void) {
	int i, sz;
	char *ptr;

	XStream fh;
	if (!iSummaryLog) {
		fh.open("screen.txt", XS_OUT);
		iSummaryLog = 1;
	} else {
		fh.open("screen.txt", XS_OUT | XS_APPEND | XS_NOREPLACE);
	}

	iScreenObject *p = (iScreenObject *)vangers::legacy::iscreen_dispatcher()->curScr->objList->last;
	fh < "\r\n// ------------ Screen: \"" < vangers::legacy::iscreen_dispatcher()->curScr->ID_ptr < "\" ------------\r\n\r\n";

	while (p) {
		iResBuf->init();
		*iResBuf < vangers::legacy::iscreen_dispatcher()->curScr->ID_ptr < "_" < p->ID_ptr;
		ptr = iResBuf->address();
		sz = strlen(ptr);
		for (i = 0; i < sz; i++) {
			if (ptr[i] == ' ')
				ptr[i] = '_';
		}
		*iResBuf < "_Pos";

		fh < "#define " < iResBuf->address() < "X\t" <= p->nPosX < "\r\n";
		fh < "#define " < iResBuf->address() < "Y\t" <= p->nPosY < "\r\n";

		p = (iScreenObject *)p->prev;
	}
	fh.close();
}
#endif

void iBlockGamepadOption(int mode) {
	iScreenObject *obj = (iScreenObject *)iGetObject("Controls screen2", "Joystick Option");
	if (obj) {
		if (mode)
			obj->flags &= ~OBJ_LOCKED;
		else
			obj->flags |= OBJ_LOCKED;
	}
}

void iInitProxyOptions(void) {
	int mode;
	iScreenObject *obj;
	iStringElement *p1, *p2, *p3, *p4;

	p1 = (iStringElement *)iGetOptionObj(iPROXY_SERVER_STR);
	p2 = (iStringElement *)iGetOptionObj(iPROXY_SERVER);
	p3 = (iStringElement *)iGetOptionObj(iPROXY_PORT_STR);
	p4 = (iStringElement *)iGetOptionObj(iPROXY_PORT);

	if (!iProxyTerrFlag) {
		iProxyTerrFlag = 1;
		iProxyServerStrTerr = p1->terrainNum;
		iProxyServerTerr = p2->terrainNum;
		iProxyPortStrTerr = p3->terrainNum;
		iProxyPortTerr = p4->terrainNum;
	}

	mode = iGetOptionValue(iPROXY_USAGE);

	if (mode) {
		p1->terrainNum = iProxyServerStrTerr;
		p2->terrainNum = iProxyServerTerr;
		p3->terrainNum = iProxyPortStrTerr;
		p4->terrainNum = iProxyPortTerr;
	} else {
		p1->terrainNum = -1;
		p2->terrainNum = -1;
		p3->terrainNum = -1;
		p4->terrainNum = -1;
	}
	obj = (iScreenObject *)p1->owner;
	obj->flags |= OBJ_REINIT;
	obj->flags |= OBJ_MUST_REDRAW;
	if (!mode)
		obj->flags |= OBJ_LOCKED;
	else
		obj->flags &= ~OBJ_LOCKED;

	obj = (iScreenObject *)p2->owner;
	obj->flags |= OBJ_REINIT;
	obj->flags |= OBJ_MUST_REDRAW;
	if (!mode)
		obj->flags |= OBJ_LOCKED;
	else
		obj->flags &= ~OBJ_LOCKED;

	obj = (iScreenObject *)p3->owner;
	obj->flags |= OBJ_REINIT;
	obj->flags |= OBJ_MUST_REDRAW;
	if (!mode)
		obj->flags |= OBJ_LOCKED;
	else
		obj->flags &= ~OBJ_LOCKED;

	obj = (iScreenObject *)p4->owner;
	obj->flags |= OBJ_REINIT;
	obj->flags |= OBJ_MUST_REDRAW;
	if (!mode)
		obj->flags |= OBJ_LOCKED;
	else
		obj->flags &= ~OBJ_LOCKED;

	iProxyUsage = iGetOptionValue(iPROXY_USAGE);
	iProxyServer = iGetOptionValueCHR(iPROXY_SERVER);
	iProxyPort = atoi(iGetOptionValueCHR(iPROXY_PORT));
}

void aciShowLocationPicture(void) {
	int i, max_timer = 0;

	max_timer = vangers::legacy::act_int_dispatcher()->curLocData->numGateShutters;

	if (!max_timer)
		return;

	if (XGR_MouseVisible())
		XGR_MouseHide();

	XGR_Fill(0);
	for (i = 0; i < max_timer; i++) {
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->loadData();
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->prepare(ACI_SHUTTER_OPEN);
		vangers::legacy::act_int_dispatcher()->curLocData->GateShutters[i]->Redraw();
	}
	// XGR_Flush(0,0,XGR_MAXX,XGR_MAXY);
	i_evince_pal(iscrPal, 8);
}

void iGetIP(void) {
	iSetOptionValueCHR(iIP_ADDRESS, XSocketLocalHostExternalAddress.c_str());
}
