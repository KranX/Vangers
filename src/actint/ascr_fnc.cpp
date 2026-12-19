/* ---------------------------- INCLUDE SECTION ----------------------------- */

#include "../global.h"
#include "lang.h"
#include <zlib.h>

#include <algorithm>
#include <fstream>
#include <iostream>

#if defined(__APPLE__) || (defined(__GNUC__) && __GNUC__ < 9)
#	include <sys/stat.h>
#else
#	include <filesystem>
#endif

#include "../runtime.h"

#include "../network.h"

#include "../terra/world.h"

#include "../iscreen/hfont.h"
#include "../iscreen/iml.h"
#include "../iscreen/iscreen.h"
#include "../ui/acs_source_screens.h"
#include "../ui/actint_bitmap_source.h"
#include "../ui/actint_button_source.h"
#include "../ui/actint_counter_source.h"
#include "../ui/actint_indicator_source.h"
#include "../ui/actint_item_source.h"
#include "../ui/actint_location_source.h"
#include "../ui/actint_matrix_source.h"
#include "../ui/actint_menu_source.h"
#include "../ui/actint_panel_source.h"
#include "../ui/actint_prm_source.h"
#include "../ui/actint_surface_source.h"
#include "../ui/actint_world_source.h"
#include "../ui/ml_source.h"
#include "../ui/ui_content.h"

#include "../units/magnum.h"
#include "../units/uvsapi.h"
#include "item_api.h"

#include "../settings/text_encoding.h"
#include "../uvs/diagen.h"
#include "../uvs/univang.h"
#ifdef VANGERS_SCRIPTING
#	include <string>
#	include <utility>
#	include <vector>

#	include "../uvs/live_bridge.h"
#endif

#include "a_consts.h"

#include "aci_str.h"
#include "actint.h"
#include "credits.h"

#include "mlconsts.h"
#include "mlstruct.h"

#include "../iscreen/ikeys.h"
#include "../iscreen/zip.h"

#include "../iscreen/ext_evnt.h"

#include "../sound/hsound.h"

#include "aci_evnt.h"
#include "aci_scr.h"
#include "acsconst.h"
#include "chtree.h"

#if defined(__APPLE__) || (defined(__GNUC__) && __GNUC__ < 9)
#else
namespace fs = std::filesystem;
#endif

/* ----------------------------- STRUCT SECTION ----------------------------- */
/* ----------------------------- EXTERN SECTION ----------------------------- */

#ifdef _DEMO_
extern int aciCompleteGameFlag;
#endif

extern PlayerData **iPlayers;

extern int dgMood;
extern int iMultiFlag;


extern char *acsBackupStr;

extern int RAM16;


extern int iNumPlayers;

extern int prevWorld;

extern uvsActInt *GCharItem;

extern unsigned char *iscrPal;

extern int iSlotNumber;
extern int iPause;

extern int ShowImageKeyFlag;
extern int ShowImageMouseFlag;



extern int curMatrixID;
extern int ChangeEnergy, ChangeArmor;


int acs_is_legacy_caller(void) {
	return vangers::legacy::act_int_dispatcher() && (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN);
}
extern char *aImageBmp;


extern int beebos;




extern int curMatrix;



extern short aMouseSizeX;
extern short aMouseSizeY;
extern short aMouseSize;
extern unsigned char *aMouseFrames;

extern short MouseSizeX;
extern short MouseSizeY;
extern short MouseSize;
extern unsigned char *MouseFrames;

extern int aciTeleportEvent;


extern int MouseSize2;




#ifdef _ACTINT_MEMSTAT_
extern void *memPtr[];
extern int memIndex;
#endif


/* --------------------------- PROTOTYPE SECTION ---------------------------- */

void uvsChangeCycle(void);
void iSortPlayers(int mode = 0);

void aciInitEndGame(int id);
int aciTextQuant(void);

void aciAddTabutask(int num);
void aciCompleteTabutask(void);
void aciDisableParametersMenu(void);

void uvsTabuComplete(int i);
void uvsTabuCreate(uvsActInt *pa, int num);

void aciReadItmText(void);

char *uvsGetNameByID(int type, int &ID);
char *aciGetItemEscave(int p2);

void acsChangeStrState(int id);
void acsSetStrState(int id, int state);
int acsGetStrState(int id);

int uvsReturnWorldGamerVisit(int where);

void uvsChangeLuck(void);
void uvsChangeDominance(void);

void iSoundQuant(int value = 0);

void i_slake_pal(unsigned char *p, int delta);
void i_evince_pal(unsigned char *p, int delta);

void aWriteHelpString(
	int count,
	int *x,
	int *y,
	int font,
	unsigned char **pstr,
	int timer,
	int color,
	int space,
	unsigned int *pcolor
);

void EffectsOff(void);

void iSaveData(void);
void iLoadData(void);

void acsSaveData(void);
void acsLoadData(void);
void acsCompressData(char *p);
void acsDecompressData(char *p);

void aciShowFrags(void);

void aciRedrawParamsPanel(int x, int y, int sx, int sy);

void aciSaveUVSList(XStream &fh, uvsActInt *p);
void aciLoadUVSList(XStream &fh, uvsActInt **p, int list_type = 0);
void aciFreeUVSList(uvsActInt *p);

void aciFreeUVS(void);

void aciPutTreasureItem(void);
void aciStealItem(int type);

void acsPrepareSlotName(int id, int slot_num);
void acsPrepareSlotNameInput(int id, int slot_num);

int acsQuant(void);
void acsHandleExtEvent(int code, int data0 = 0, int data1 = 0, int data2 = 0);

void GeneralSystemLoad(XStream &in);
void GeneralSystemSave(XStream &out);

void load_map_bmp(int num);
void set_map_to_ibs(ibsObject *ibs);
void set_mouse_cursor(char *p, int sx, int sy);
void restore_mouse_cursor(void);

void aciInitAviObject(void);
void aciFreeAll(void);
void loadMouseFrames(void);

void build_cell_frame(void);
void free_cell_frame(void);

void swap_buf_col(int src, int dest, int sx, int sy, unsigned char *buf);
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
void mem_rectangle(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int col_in,
	int col_out,
	int mode,
	void *buf
);
void aciChangeWorld(int w_id);
void aciInitWorldIDs(void);
void aciPrepareWorldsMenu(void);

void aciInitPanel(InfoPanel *p, unsigned char *str);
void aciClearQuestMenu(void);

void aciInitShopButtons(void);

void aciSet_aMouse(void);
void aciSet_iMouse(void);

void aInit(void);
void aRedraw(void);
void aLoadFonts(void);
void aFreeFonts(void);

void aKeyInit(void);
void aKeyTrap(SDL_Event *k);
void aKeyQuant(void);
void actIntQuant(void);
void aci_iScreenQuant(void);

void aciSetCameraMenu(void);
void aciHandleCameraEvent(int code, int data);

void aci_setMatrixBorder(void);
void aci_setScMatrixBorder(void);
void aciAutoMoveItems(void);
void aciSetMechName(void);
void aciSellMoveItem(void);
void aciRemoveUvsItem(uvsActInt *ptr);
void aciSell_Item(invItem *p);
void aciSell_Matrix(invMatrix *p);
void aciInitInfoPanels(void);
int aciCheckSellItem(void);
void aciSetTimePanel(void);
void aciInitEvLineID(void);
void aciChangeList(void);
void aciChangeLineID(void);
void aciInitShopItems(void);

void aciCloseShopMenu(void);
void aciShopMenuUp(void);
void aciShopMenuDown(void);
void aciBuildShopList(void);
void aciInitShopList(void);
void aciChooseShopItem(void);
void aciSetShopItem(int id);

void aciNextPhrase(void);
void aciStartSpeech(void);

void aciEscaveKickOut(void);

void aciInitMechosInfo(invMatrix *p, InfoPanel *ip);

void aciOfferEleech(void);
void aciWaitNextPeriod(void);
void aciOfferWeezyk(void);
void aciGetEleech(void);

void aciNextShopItem(void);
void aciPrevShopItem(void);
void aciInitShopAvi(void);
void aciBuyItem(void);

void aciOpenGate(void);
void aciCloseGate(void);

void SelectCompasTarget(const char *n);
char *GetCompasTarget(void);

int aciCheckCredits(void);

void aciShowCamerasMenu(int x, int y, int sx, int sy);
void aciHandleSubmenuEvent(int id, fncMenuItem *p);

int aciGetCurCycle(void);

void aciInitAviID(void);
void aciChangeAviIndex(void);

void aciBuildQuestList(void);

char *aciGetItemLoad(invItem *p, int mode);
char *aciGetPrice(iListElement *p, int mode, int sell_mode);
void aciInitPricePanel(InfoPanel *ip, iListElement *p, int mode, int sell_mode);
int aciGetCurMatrixPrice(void);

void aciCHandler(int key);

int aciCheckSlot(void);

void iScrQuantPrepare(void);
void iScrQuantFinit(void);

void show_map(int x, int y, int sx, int sy);

void set_mouse(void);

void a_calc_tables(void);
void a_buf_line(int x1, int y1, int x2, int y2, int col, int sx, int sy, unsigned char *buf);

void aMS_init(void);

void aci_SendEvent(int cd, int dt = 0);

void aciPackFile(char *fname);
void aciUnPackFile(char *fname);

void aMS_LeftPress(int, int, int);
void aMS_LeftUnpress(int, int, int);
void aMS_RightPress(int, int, int);
void aMS_RightUnpress(int, int, int);
void aMS_Movement(int, int, int);

void aciShowRacingPlace(void);

#ifdef _GENERATE_IND_SHAPE_
void smooth_shape_quant(int sx, int sy, unsigned char *buf, int src, int dest, int cnd);
#endif

#ifdef _ACTINT_MEMSTAT_
void aciDetectLeaks(void);
#endif

void aciPutBufSpr(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	void *src,
	void *dest,
	int col,
	int col_sz
);
void aciPutSpr32(int x, int y, int sx, int sy, void *buf, int col, int col_sz);
void aciPutSpr32clip(int x, int y, int sx, int sy, void *buf, int col, int col_sz);
void aOutText32(int x, int y, int color, void *text, int font, int hspace, int vspace);
void aOutText32clip(int x, int y, int color, void *text, int font, int hspace, int vspace);
int aTextWidth32(void *text, int font, int hspace);
int aTextHeight32(void *text, int font, int vspace);

void aciInitStrings(void);

void aciInitItmTextQueue(void);

/* --------------------------- DEFINITION SECTION --------------------------- */

#define ACI_ITEM_QUEUE_MAX 5

// #define _ACI_CHECK_PHRASES_
#define _GENERATE_EXIT_
// #define _ACI_MAP_TESTING_

aciFont **aScrFonts32 = NULL;

#ifdef _ACI_BML_FONTS_
aciFont **aScrFonts = NULL;
#else
iScreenFont **aScrFonts = NULL;
#endif

#ifdef _ACI_LOGFILE_
char *aciLogFileName = "actint/temp/actint.log";
#endif




int aInitFlag = 0;
int actintLowResFlag = 0;
int actintActiveFlag = 0;



int *aSinTable = NULL;
int *aCosTable = NULL;

bmlObject *aIndArrowBML = NULL;
bmlObject *aIndDataBML = NULL;
bmlObject *aIndBackBML = NULL;


XBuffer *aciXConv;

unsigned char *aciDgPrefix = NULL;
unsigned char *aciDgPostfix = NULL;

aciScreenText *aciImgText = NULL;

int aciCurAviIndex = 0;
int aciCurAviIndexDelta = 0;
int aciLoadLog = 0;
int aciShopMenuLog = 0;
int aciWorldIndex = -1;

int acsScreenID = ACS_PAUSE_SCREEN1;

int acsCurrentSlotID = ACS_SAVE_SLOT0;
int acsCurrentSlotNum = 0;

#ifdef _ACTINT_MEMSTAT_
XStream aMemStatFile("actint/temp/memstat.log", XS_OUT);
int aMemStartIndex = 0;
int aMemEndIndex = 0;
#endif

int acsAllocFlag = 0;

int aciSpeechStarted = 0;
int aciSpeechBegLocked = 0;
int aciSpeechEndLocked = 0;
int aciEndSpeech = 0;
int aciSpeechMode = 2;
int aciBreathFlag = 0;
int aciEscaveDead = 0;
int aciEscaveEmpty = 0;
// Set on the first real key/mouse event after entering the escave. The AML
// startup sequence must not open the question menu before the player acts.
int aciEscaveEntryInput = 0;
aciML_EventSeq *aciSpeechSeq = NULL;
aciCHTree *aciTreeData = NULL;


#ifdef _ACI_ESCAVE_DEBUG_
int aci_dgMoodNext = -1;
#endif

int aciAutoSaveFlag = 0;

const char *aciSTR_ON = aciSTR_ON1;
const char *aciSTR_OFF = aciSTR_OFF1;
const char *aciSTR_DAY = aciSTR_DAY1;
const char *aciSTR_UNDEFINED_PRICE = aciSTR_UNDEFINED_PRICE1;
const char *aciSTR_PRICE = aciSTR_PRICE1;
const char *aciSTR_EMPTY_SLOT = aciSTR_EMPTY_SLOT1;
const char *aciSTR_UNNAMED_SAVE = aciSTR_UNNAMED_SAVE1;
const char *aciSTR_AUTOSAVE = aciSTR_AUTOSAVE1;
const char *aciSTR_WINS = aciSTR_WINS1;
const char *aciSTR_LOSSES = aciSTR_LOSSES1;
const char *aciSTR_LUCK = aciSTR_LUCK1;
const char *aciSTR_DOMINANCE = aciSTR_DOMINANCE1;
const char *aciSTR_BROKEN = aciSTR_BROKEN1;
const char *aciSTR_ENERGY_SHIELD = aciSTR_ENERGY_SHIELD1;
const char *aciSTR_RESTORING_SPEED = aciSTR_RESTORING_SPEED1;
const char *aciSTR_MECHANIC_ARMOR = aciSTR_MECHANIC_ARMOR1;
const char *aciSTR_VELOCITY = aciSTR_VELOCITY1;
const char *aciSTR_SPIRAL_CAPACITY = aciSTR_SPIRAL_CAPACITY1;
const char *aciSTR_AIR_RESERVE = aciSTR_AIR_RESERVE1;
const char *aciSTR_DAMAGE = aciSTR_DAMAGE1;
const char *aciSTR_LOAD = aciSTR_LOAD1;
const char *aciSTR_SHOTS = aciSTR_SHOTS1;
const char *aciSTR_BURST = aciSTR_BURST1;
const char *aciSTR_WORKING_TIME = aciSTR_WORKING_TIME1;
const char *aciSTR_SECONDS = aciSTR_SECONDS1;
const char *aciSTR_IN_PACK = aciSTR_IN_PACK1;
const char *aciSTR_NO_CASH = aciSTR_NO_CASH1;
const char *aciSTR_PICKUP_ITEMS_OFF = aciSTR_PICKUP_ITEMS_OFF1;
const char *aciSTR_PICKUP_WEAPONS_OFF = aciSTR_PICKUP_WEAPONS_OFF1;
const char *aciSTR_PutThis = aciSTR_PutThis1;
const char *aciSTR_Ware1 = aciSTR_Ware11;
const char *aciSTR_Ware2 = aciSTR_Ware21;
const char *aciSTR_Checkpoints = aciSTR_Checkpoints1;

const char *aciSTR_RESTRICTIONS = aciSTR_RESTRICTIONS1;
const char *aciSTR_STATISTICS = aciSTR_STATISTICS1;
const char *aciSTR_MINUTES = aciSTR_MINUTES1;

int aciItmTextQueueSize = 0;
int aciItmTextQueueCur = 0;
invItem **aciItmTextQueue = NULL;

#ifdef _ACI_CHECK_PHRASES_
int aciPhraseStrLen = 0;
int aciPhraseNumStr = 0;
#endif


void aInit(void) {
	vangers::legacy::game_over_id() = 0;
	aciInitStrings();

	if (!aIndArrowBML) {
		aIndArrowBML = new bmlObject;
		aIndArrowBML->flags |= BML_NO_OFFSETS;
		if (actintLowResFlag)
			aIndArrowBML->load("resource/actint/640x480/ind_data/arrow.bml");
		else
			aIndArrowBML->load("resource/actint/800x600/ind_data/arrow.bml");
	}
	if (!aIndDataBML) {
		aIndDataBML = new bmlObject;
		aIndDataBML->flags |= BML_NO_OFFSETS;
		if (actintLowResFlag)
			aIndDataBML->load("resource/actint/640x480/ind_data/data.bml");
		else
			aIndDataBML->load("resource/actint/800x600/ind_data/data.bml");
	}
	if (!aIndBackBML) {
		aIndBackBML = new bmlObject;
		aIndBackBML->flags |= BMP_FLAG;
		if (actintLowResFlag)
			aIndBackBML->load("resource/actint/640x480/ind_data/back.bmp");
		else
			aIndBackBML->load("resource/actint/800x600/ind_data/back.bmp");
	}
	if (!aciSpeechSeq) {
		aciSpeechSeq = new aciML_EventSeq;
		aciSpeechSeq->alloc_mem(256);
	}

	if (!vangers::legacy::cur_race_type())
		vangers::legacy::cur_race_type() = new char[10];

	if (!vangers::legacy::cur_race_info())
		vangers::legacy::cur_race_info() = new char[10];

	if (!aciTreeData) {
		aciTreeData = new aciCHTree;
		aciTreeData->load("resource/iscreen/ldata/l7/border.xbm");
	}

	const bool russian = lang() == RUSSIAN;
	// The ActInt graph is built from the generated scripts/data TOML files.
	vangers::legacy::act_int_dispatcher() = new actIntDispatcher;
	vangers::legacy::ml_dispatcher() = new aciML_Dispatcher;

	const auto report_source =
		[](const char *name, bool ok, const std::string &error, const std::string &parity) {
			if (!ok) {
				std::cerr << "source ActInt " << name << " disabled: " << error << '\n';
			} else if (parity != "ok") {
				std::cerr << "source ActInt " << name << " parity mismatch: " << parity << '\n';
			}
		};

	// The source graph needs the prototypes and cell grids before the parameter
	// slots can be allocated and the item menus can be linked.
	std::string matrix_error;
	const bool matrix_ok =
		vangers::ui::LoadSourceActIntMatrices(russian, actintLowResFlag != 0, &matrix_error);
	report_source(
		"matrices",
		matrix_ok,
		matrix_error,
		matrix_ok ? vangers::ui::SourceActIntMatricesParityReport() : std::string()
	);
	std::string item_error;
	const bool item_ok =
		vangers::ui::LoadSourceActIntItems(russian, actintLowResFlag != 0, &item_error);
	report_source(
		"items",
		item_ok,
		item_error,
		item_ok ? vangers::ui::SourceActIntItemsParityReport() : std::string()
	);

	std::string prm_error;
	const bool prm_ok = vangers::ui::LoadSourceActIntParameters(&prm_error);
	report_source(
		"parameters",
		prm_ok,
		prm_error,
		prm_ok ? vangers::ui::SourceActIntParametersParityReport() : std::string()
	);
	std::string menu_error;
	const bool menu_ok =
		vangers::ui::LoadSourceActIntMenus(russian, actintLowResFlag != 0, &menu_error);
	report_source(
		"menus",
		menu_ok,
		menu_error,
		menu_ok ? vangers::ui::SourceActIntMenusParityReport() : std::string()
	);
	std::string bitmap_menu_error;
	const bool bitmap_menu_ok =
		vangers::ui::LoadSourceActIntBitmapMenus(actintLowResFlag != 0, &bitmap_menu_error);
	report_source(
		"bitmap menus",
		bitmap_menu_ok,
		bitmap_menu_error,
		bitmap_menu_ok ? vangers::ui::SourceActIntBitmapMenusParityReport() : std::string()
	);
	std::string location_error;
	const bool location_ok =
		vangers::ui::LoadSourceActIntLocations(russian, actintLowResFlag != 0, &location_error);
	report_source(
		"locations",
		location_ok,
		location_error,
		location_ok ? vangers::ui::SourceActIntLocationsParityReport() : std::string()
	);
	std::string indicator_error;
	const bool indicator_ok =
		vangers::ui::LoadSourceActIntIndicators(russian, actintLowResFlag != 0, &indicator_error);
	report_source(
		"indicators",
		indicator_ok,
		indicator_error,
		indicator_ok ? vangers::ui::SourceActIntIndicatorsParityReport() : std::string()
	);
	std::string counter_error;
	const bool counter_ok =
		vangers::ui::LoadSourceActIntCounters(russian, actintLowResFlag != 0, &counter_error);
	report_source(
		"counters",
		counter_ok,
		counter_error,
		counter_ok ? vangers::ui::SourceActIntCountersParityReport() : std::string()
	);
	std::string button_error;
	const bool button_ok =
		vangers::ui::LoadSourceActIntButtons(russian, actintLowResFlag != 0, &button_error);
	report_source(
		"buttons",
		button_ok,
		button_error,
		button_ok ? vangers::ui::SourceActIntButtonsParityReport() : std::string()
	);
	std::string panel_error;
	const bool panel_ok =
		vangers::ui::LoadSourceActIntPanels(russian, actintLowResFlag != 0, &panel_error);
	report_source(
		"panels",
		panel_ok,
		panel_error,
		panel_ok ? vangers::ui::SourceActIntPanelsParityReport() : std::string()
	);

	std::string world_error;
	const bool world_ok =
		vangers::ui::LoadSourceActIntWorld(russian, actintLowResFlag != 0, &world_error);
	report_source(
		"world",
		world_ok,
		world_error,
		world_ok ? vangers::ui::SourceActIntWorldParityReport() : std::string()
	);
	std::string surface_error;
	const bool surface_ok =
		vangers::ui::LoadSourceActIntSurfaces(russian, actintLowResFlag != 0, &surface_error);
	report_source(
		"surfaces",
		surface_ok,
		surface_error,
		surface_ok ? vangers::ui::SourceActIntSurfacesParityReport() : std::string()
	);
	std::string ml_error;
	const bool ml_ok = vangers::ui::LoadSourceMlDatasets(&ml_error);
	if (!ml_ok) {
		std::cerr << "source ML datasets failed: " << ml_error << '\n';
	} else if (vangers::ui::SourceMlParityReport() != "ok") {
		std::cerr << "source ML parity mismatch: " << vangers::ui::SourceMlParityReport() << '\n';
	}
	std::string acs_error;
	if (!vangers::ui::LoadSourceAcsScreens(&acs_error)) {
		std::cerr << "source ACS screens failed: " << acs_error << '\n';
		ErrH.Abort("source ACS screens failed");
	}
	a_calc_tables();

	if (!vangers::legacy::network_on()) {
		aciUpdateCurCredits(ACI_STARTUP_CREDITS + beebos);
	} else {
		aciDisableParametersMenu();
	}

#ifdef _ACI_LOGFILE_
	vangers::legacy::act_int_dispatcher()->logFile.open(aciLogFileName, XS_OUT);
	vangers::legacy::act_int_dispatcher()->logFile < "actIntDispatcher Log File...\r\n";
	vangers::legacy::act_int_dispatcher()->logFile.close();
#endif
	curMatrixID = 0;

	aciXConv = new XBuffer;

	aciInitWorldIDs();
	aLoadFonts();
	vangers::legacy::act_int_dispatcher()->init_prompt();
	vangers::legacy::act_int_dispatcher()->init();

	aInitFlag = 1;
	aMS_init();

#ifdef _GENERATE_MATRIX_SHAPES_
	invMatrix *p = (invMatrix *)vangers::legacy::act_int_dispatcher()->matrixList->last;
	while (p) {
		p->generate_shape();
		p->generate_floor();
		p = (invMatrix *)p->prev;
	}
#	ifdef _GENERATE_EXIT_
	ErrH.Abort("Done...");
#	endif
#endif
#ifdef _GENERATE_iMATRIX_SHAPES_
	vangers::legacy::saved_cell_size() = vangers::legacy::cell_size();
	vangers::legacy::cell_size() = vangers::legacy::iscreen_cell_size();
	build_cell_frame();
	invMatrix *p = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
	while (p) {
		p->generate_shape();
		p->generate_floor();
		p = (invMatrix *)p->prev;
	}
	vangers::legacy::cell_size() = vangers::legacy::saved_cell_size();
	build_cell_frame();
#	ifdef _GENERATE_EXIT_
	ErrH.Abort("Done...");
#	endif
#endif
	vangers::legacy::act_int_pal() = new unsigned char[768];
	if (!aciItmTextQueue)
		aciItmTextQueue = new invItem *[ACI_ITEM_QUEUE_MAX];

#ifdef _FULLSCREEN_MODE_
	vangers::legacy::act_int_dispatcher()->send_event(ActIntAction::fullscreen_change);
#endif

	/*
	#ifdef _GENERATE_ITEM_DATA_
		aScrDisp -> save_items();
	#ifdef _GENERATE_EXIT_
		ErrH.Abort("Done...");
	#endif
	#endif
	*/

#ifdef _ACTINT_MEMSTAT_
	aciDetectLeaks();
	aMemStatFile.close();
#endif
}

void aRedraw(void) {
	vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
	vangers::legacy::act_int_dispatcher()->redraw();
}

void actIntQuant(void) {
	actintActiveFlag = 1;
	vangers::legacy::act_int_dispatcher()->KeyQuant();
	vangers::legacy::act_int_dispatcher()->EventQuant();
}

void aLoadFonts(void) {
	int i;
	XBuffer XBuf;
	XStream fh;

#ifdef _ACI_BML_FONTS_
	if (!aScrFonts)
		aScrFonts = new aciFont *[AS_NUM_FONTS];
#else
	int sz;
	char *buf;
	if (!aScrFonts)
		aScrFonts = new iScreenFont *[AS_NUM_FONTS];
#endif

	for (i = 0; i < AS_NUM_FONTS; i++) {
		XBuf.init();
		XBuf < "resource/actint/fonts/sfont";
		if (i < 10)
			XBuf < "0";

#ifdef _ACI_BML_FONTS_
		XBuf <= i < ".bml";
		aScrFonts[i] = new aciFont;
		aScrFonts[i]->load(XBuf.GetBuf());
		aScrFonts[i]->calc_offs();
#else
		XBuf <= i < ".fnt";
		fh.open(XBuf, XS_IN);
		sz = fh.size();

		buf = new char[sz];
		fh.read(buf, sz);
		fh.close();

		aScrFonts[i] = new iScreenFont(buf, sz);
#endif
	}
}

void aLoadFonts32(void) {
	int i;
	XBuffer XBuf;
	XStream fh;

	if (!aScrFonts32)
		aScrFonts32 = new aciFont *[AS_NUM_FONTS_32];

	for (i = 0; i < AS_NUM_FONTS_32; i++) {
		XBuf.init();
		XBuf < "resource/actint/fonts/cfont";
		if (i < 10)
			XBuf < "0";

		XBuf <= i < ".bml";
		aScrFonts32[i] = new aciFont;
		aScrFonts32[i]->flags |= ACI_RANGE_FONT;

		aScrFonts32[i]->load(XBuf.GetBuf());
		aScrFonts32[i]->calc_offs();
	}
	XGR_SetTextOutFnc(aOutText32);
	XGR_SetTextXFnc(aTextWidth32);
	XGR_SetTextYFnc(aTextHeight32);
}

void aFreeFonts(void) {
	int i;
	for (i = 0; i < AS_NUM_FONTS; i++) {
		delete aScrFonts[i];
	}
	delete aScrFonts;
	aScrFonts = NULL;
	/*
		for(i = 0; i < AS_NUM_FONTS_32; i ++){
			delete aScrFonts32[i];
		}
		delete aScrFonts32;
		aScrFonts32 = NULL;
	*/
}

void aPutNum(int x, int y, int font, int color, int str, int bsx, unsigned char *buf, int space) {
	char *p;
	static XBuffer XBuf;

	XBuf.init();
	XBuf <= str;
	p = XBuf.GetBuf();

	aPutStr(x, y, font, color, (unsigned char *)p, bsx, buf, space);
}

int aStrLen(unsigned char *str, int font, int space) {
	int s, sz = strlen((char *)str), len = 0;
	for (s = 0; s < sz; s++)
		len += aScrFonts[font]->SizeX -
			   (aScrFonts[font]->LeftOffs[str[s]] + aScrFonts[font]->RightOffs[str[s]]) + space;
	return len;
}

int aStrLen32(void *str, int font, int space) {
	int s, sz, len = 0;

	unsigned char *str_buf = (unsigned char *)str;
	sz = strlen((char *)str_buf);
	for (s = 0; s < sz; s++)
		len +=
			aScrFonts32[font]->SizeX -
			(aScrFonts32[font]->LeftOffs[str_buf[s]] + aScrFonts32[font]->RightOffs[str_buf[s]]) +
			space;
	// printf("aStrLen32: %s %d %d %d -> %d\n", str_buf, sz, font, space, len);
	return len;
}

int aStrHeight(int font) {
	return aScrFonts[font]->SizeY;
}

int aStrHeight32(int font) {
	return aScrFonts32[font]->SizeY;
}

#ifdef _ACI_BML_FONTS_
#	define ACI_COLOR_MASK 0xFF
void aPutStr32(
	int x,
	int y,
	int font,
	int color,
	int color_size,
	void *str,
	int bsx,
	void *buf,
	int space
) {
	int s, xs, ys, offs = 0, sz = strlen((char *)str), X = 0, col, col_sz, col1, col2, col_sz1,
				   col_sz2;
	int buf_offs = 0;

	unsigned char *str_buf;

	if (aScrFonts32[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	col1 = color & 0xFF;
	col2 = (color >> 16) & 0xFF;

	col_sz1 = color_size & 0xFF;
	col_sz2 = (color_size >> 16) & 0xFF;

	unsigned char *p = aScrFonts32[font]->data;
	xs = aScrFonts32[font]->SizeX;
	ys = aScrFonts32[font]->SizeY;

	str_buf = (unsigned char *)str;

	X = x;

	for (s = 0; s < sz; s++) {
		buf_offs = 0;
		X -= aScrFonts32[font]->LeftOffs[str_buf[s]];

		offs = xs * ys * str_buf[s];
		if (col2) {
			if ((str_buf[s] >= 48 && str_buf[s] <= 57) || str_buf[s] == 36) {
				col = col2;
				col_sz = col_sz2;
			} else {
				col = col1;
				col_sz = col_sz1;
			}
		} else {
			col = col1;
			col_sz = col_sz1;
		}
		aciPutBufSpr(X, y, xs, ys, bsx, p + offs, buf, col, col_sz);
		X += xs + space - aScrFonts32[font]->RightOffs[str_buf[s]];
	}
}

void aPutStr(
	int x,
	int y,
	int font,
	int color,
	unsigned char *str,
	int bsx,
	unsigned char *buf,
	int space
) {
	int i, j, s, xs, ys, offs = 0, sz = strlen((char *)str), X = 0, col1, col2, col3, col4;
	int buf_index = 0, buf_offs = 0;

	col1 = color & ACI_COLOR_MASK;
	col2 = (color >> 8) & ACI_COLOR_MASK;

	col3 = (color >> 16) & ACI_COLOR_MASK;
	col4 = (color >> 24) & ACI_COLOR_MASK;

	if (aScrFonts[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	unsigned char *p = aScrFonts[font]->data;
	xs = aScrFonts[font]->SizeX;
	ys = aScrFonts[font]->SizeY;

	buf_index = x + y * bsx;

	if (col2) {
		for (s = 0; s < sz; s++) {
			buf_offs = 0;
			offs = ys * str[s];

			X -= aScrFonts[font]->LeftOffs[str[s]];

			offs = xs * ys * str[s];
			if ((col3 || col4) && ((str[s] >= 48 && str[s] <= 57) || str[s] == 36)) {
				for (i = 0; i < ys; i++) {
					for (j = 0; j < xs; j++) {
						switch (p[offs + j]) {
						case 1:
							buf[X + j + buf_index + buf_offs] = col3;
							break;
						case 2:
							buf[X + j + buf_index + buf_offs] = col4;
							break;
						}
					}
					offs += xs;
					buf_offs += bsx;
				}
			} else {
				for (i = 0; i < ys; i++) {
					for (j = 0; j < xs; j++) {
						switch (p[offs + j]) {
						case 1:
							buf[X + j + buf_index + buf_offs] = col1;
							break;
						case 2:
							buf[X + j + buf_index + buf_offs] = col2;
							break;
						}
					}
					offs += xs;
					buf_offs += bsx;
				}
			}
			X += xs + space - aScrFonts[font]->RightOffs[str[s]];
		}
	} else {
		for (s = 0; s < sz; s++) {
			buf_offs = 0;
			offs = ys * str[s];

			X -= aScrFonts[font]->LeftOffs[str[s]];

			offs = xs * ys * str[s];
			if (col3 && ((str[s] >= 48 && str[s] <= 57) || str[s] == 36)) {
				for (i = 0; i < ys; i++) {
					for (j = 0; j < xs; j++) {
						switch (p[offs + j]) {
						case 1:
							buf[X + j + buf_index + buf_offs] = col3;
							break;
						}
					}
					offs += xs;
					buf_offs += bsx;
				}
			} else {
				for (i = 0; i < ys; i++) {
					for (j = 0; j < xs; j++) {
						switch (p[offs + j]) {
						case 1:
							buf[X + j + buf_index + buf_offs] = col1;
							break;
						}
					}
					offs += xs;
					buf_offs += bsx;
				}
			}
			X += xs + space - aScrFonts[font]->RightOffs[str[s]];
		}
	}
}

void aOutStr(int x, int y, int font, int color, unsigned char *str, int space) {
	int i, j, s, xs, ys, offs = 0, sz = strlen((char *)str), X = 0, Y = 0, col1, col2;

	unsigned char *palBuf = vangers::legacy::palbuf();

	col1 = color & ACI_COLOR_MASK;
	col2 = (color >> 8) & ACI_COLOR_MASK;

	if (aScrFonts[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	unsigned char *p = aScrFonts[font]->data;
	xs = aScrFonts[font]->SizeX;
	ys = aScrFonts[font]->SizeY;

	X = x;

	if (col2) {
		for (s = 0; s < sz; s++) {
			offs = ys * str[s];

			X -= aScrFonts[font]->LeftOffs[str[s]];

			offs = xs * ys * str[s];
			for (i = 0; i < ys; i++) {
				Y = y + i;
				for (j = 0; j < xs; j++) {
					switch (p[offs + j]) {
					case 1:
						XGR_SetPixel(X + j, Y, col1);
						break;
					case 2:
						XGR_SetPixel(X + j, Y, col2);
						break;
					}
				}
				offs += xs;
			}
			X += xs + space - aScrFonts[font]->RightOffs[str[s]];
		}
	} else {
		for (s = 0; s < sz; s++) {
			offs = ys * str[s];

			X -= aScrFonts[font]->LeftOffs[str[s]];

			offs = xs * ys * str[s];
			for (i = 0; i < ys; i++) {
				Y = y + i;
				for (j = 0; j < xs; j++) {
					switch (p[offs + j]) {
					case 1:
						XGR_SetPixel(X + j, Y, col1);
						break;
					}
				}
				offs += xs;
			}
			X += xs + space - aScrFonts[font]->RightOffs[str[s]];
		}
	}
}

void aPutChar(int x, int y, int font, int color, int str, int bsx, int bsy, unsigned char *buf) {
	int i, j, xs, ys, offs = 0, X = 0, col1, col2;
	int buf_index = 0, buf_offs = 0;

	col1 = color & ACI_COLOR_MASK;
	col2 = (color >> 8) & ACI_COLOR_MASK;

	if (aScrFonts[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	unsigned char *p = aScrFonts[font]->data;
	xs = aScrFonts[font]->SizeX;
	ys = aScrFonts[font]->SizeY;

	buf_index = x + y * bsx;

	buf_offs = 0;
	offs = xs * ys * str;

	if (col2) {
		for (i = 0; i < ys; i++) {
			for (j = 0; j < xs; j++) {
				switch (p[offs + j]) {
				case 1:
					buf[X + j + buf_index + buf_offs] = col1;
					break;
				case 2:
					buf[X + j + buf_index + buf_offs] = col2;
					break;
				}
			}
			offs += xs;
			buf_offs += bsx;
		}
	} else {
		for (i = 0; i < ys; i++) {
			for (j = 0; j < xs; j++) {
				switch (p[offs + j]) {
				case 1:
					buf[X + j + buf_index + buf_offs] = col1;
					break;
				}
			}
			offs += xs;
			buf_offs += bsx;
		}
	}
}
#else
void aPutStr(
	int x,
	int y,
	int font,
	int color,
	unsigned char *str,
	int bsx,
	int bsy,
	unsigned char *buf,
	int space
) {
	int i, j, s, xs, ys, offs = 0, sz = strlen((char *)str), X = 0, col = color;
	int buf_index = 0, buf_offs = 0;

	if (aScrFonts[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	char *p = aScrFonts[font]->data;
	xs = aScrFonts[font]->SizeX;
	ys = aScrFonts[font]->SizeY;

	buf_index = x + y * bsx;

	for (s = 0; s < sz; s++) {
		buf_offs = 0;
		offs = ys * str[s];

		col = color;

		X -= aScrFonts[font]->LeftOffs[str[s]];

		offs = ys * str[s];
		for (i = 0; i < ys; i++) {
			for (j = 0; j < xs; j++) {
				if (p[offs] & (1 << (7 - j)))
					buf[X + j + buf_index + buf_offs] = col;
			}
			offs++;
			buf_offs += bsx;
		}
		X += xs + space - aScrFonts[font]->RightOffs[str[s]];
	}
}

void aPutChar(int x, int y, int font, int color, int str, int bsx, int bsy, unsigned char *buf) {
	int i, j, xs, ys, offs = 0, X = 0, col = color;
	int buf_index = 0, buf_offs = 0;

	if (aScrFonts[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	char *p = aScrFonts[font]->data;
	xs = aScrFonts[font]->SizeX;
	ys = aScrFonts[font]->SizeY;

	buf_index = x + y * bsx;

	buf_offs = 0;
	offs = ys * str;

	col = color;

	offs = ys * str;
	for (i = 0; i < ys; i++) {
		for (j = 0; j < xs; j++) {
			if (p[offs] & (1 << (7 - j)))
				buf[X + j + buf_index + buf_offs] = col;
		}
		offs++;
		buf_offs += bsx;
	}
}
#endif

void aKeyTrap(SDL_Event *k) {
	if (aInitFlag) {
		KeyBuf->put(k, CUR_KEY_PRESSED);
	}
}

void aKeyQuant(void) {
	vangers::legacy::act_int_dispatcher()->KeyQuant();
}

void aKeyInit(void) {
	loadMouseFrames();
	KeyBuf = new KeyBuffer;
	set_mouse();
}

void aMS_init(void) {
	XGR_MouseSetPressHandler(XGM_LEFT_BUTTON, aMS_LeftPress);
	XGR_MouseSetUnPressHandler(XGM_LEFT_BUTTON, aMS_LeftUnpress);

	XGR_MouseSetPressHandler(XGM_RIGHT_BUTTON, aMS_RightPress);
	XGR_MouseSetUnPressHandler(XGM_RIGHT_BUTTON, aMS_RightUnpress);

	XGR_MouseSetMoveHandler(aMS_Movement);

	vangers::legacy::mouse_l_flag() = vangers::legacy::mouse_r_flag() = 0;
}

void aMS_LeftPress(int fl, int x, int y) {
	if (vangers::legacy::act_int_dispatcher() == NULL) {
		return;
	}
	vangers::legacy::act_int_dispatcher()->flags |= aMS_LEFT_PRESS;
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_l_flag() = 1;

	XGR_MouseSetSeq(0, 1, XGM_PLAY_ONCE, 1);
}

void aMS_Movement(int fl, int x, int y) {
	if (vangers::legacy::act_int_dispatcher() == NULL) {
		return;
	}
	vangers::legacy::act_int_dispatcher()->flags |= aMS_MOVED;
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;
}

void aMS_LeftUnpress(int fl, int x, int y) {
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_l_flag() = 0;

	XGR_MouseSetSeq(XGR_MouseCurFrame, XGR_MouseNumFrames - 1, XGM_PLAY_ONCE, 1);
}

void aMS_RightPress(int fl, int x, int y) {
	if (vangers::legacy::act_int_dispatcher() == NULL) {
		return;
	}
	vangers::legacy::act_int_dispatcher()->flags |= aMS_RIGHT_PRESS;
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_r_flag() = 1;

	XGR_MouseSetSeq(0, 1, XGM_PLAY_ONCE, 1);
}

void aMS_RightUnpress(int fl, int x, int y) {
	vangers::legacy::mouse_x() = x;
	vangers::legacy::mouse_y() = y;

	vangers::legacy::mouse_r_flag() = 0;

	XGR_MouseSetSeq(XGR_MouseCurFrame, XGR_MouseNumFrames - 1, XGM_PLAY_ONCE, 1);
}

#define MAP_COLOR 200
#define MAP_COLOR1 166
#define MAP_COLOR2 143
#define MAP_COLOR3 111

#define MAP_PTR_X 3
#define MAP_PTR_X2 1
#define MAP_PTR_XL 6
#define MAP_PTR_XL2 3

#define MAP_CUR_VANGER 0
#define MAP_VANGER 1
#define MAP_INSECT 2

static int aciMapVngColors[11] = {254, 143, 156, 175, 200, 200, 239, 230, 224, 254, 156};

void show_map(int x, int y, int sx, int sy) {
	int i, index, m_index, cx, cy, y0, x_index = 0, _x = 0, _y = 0, vy, sx2, sy2;
	int scr_x, scr_y, dx, scr_x0;

	unsigned char *ptr;
	bmlObject *p = vangers::legacy::act_int_dispatcher()->mapObj;

	cx = (vangers::legacy::camera().view_x * p->SizeX) >> MAP_POWER_X;
	cy = (vangers::legacy::camera().view_y * p->SizeY) >> MAP_POWER_Y;

	sx2 = sx / 2;
	sy2 = sy / 2;

	vy = sy * ((1 << MAP_POWER_Y) / p->SizeY) / 2;

	y0 = cy - sy2;
	if (y0 < 0)
		y0 += p->SizeY;
	if (y0 >= p->SizeY)
		y0 -= p->SizeY;

	// Holes prevention: filling the back of the minimap with ones
	XGR_Obj.erase(x, y, sx, sy, 1);

	ptr = new unsigned char[sx * sy];
	memset(ptr, 0, sx * sy);

	if (cx < sx2) {
		dx = sx2 - cx;

		_y = y0;
		index = 0;
		m_index = y0 * p->SizeX + p->SizeX - dx;
		for (i = 0; i < sy; i++) {
			memcpy(ptr + index, p->frames + m_index, dx);

			index += sx;
			m_index += p->SizeX;

			_y++;
			if (_y >= p->SizeY) {
				m_index = p->SizeX - dx;
				_y = 0;
			}
		}

		_y = y0;
		index = dx;
		m_index = y0 * p->SizeX;
		for (i = 0; i < sy; i++) {
			memcpy(ptr + index, p->frames + m_index, sx - dx);

			index += sx;
			m_index += p->SizeX;

			_y++;
			if (_y >= p->SizeY) {
				m_index = 0;
				_y = 0;
			}
		}
	} else {
		if (p->SizeX - cx < sx2) {
			dx = sx2 - (p->SizeX - cx);

			_y = y0;
			index = 0;
			m_index = y0 * p->SizeX + p->SizeX - (sx - dx);
			for (i = 0; i < sy; i++) {
				memcpy(ptr + index, p->frames + m_index, sx - dx);

				index += sx;
				m_index += p->SizeX;

				_y++;
				if (_y >= p->SizeY) {
					m_index = p->SizeX - (sx - dx);
					_y = 0;
				}
			}

			_y = y0;
			index = sx - dx;
			m_index = y0 * p->SizeX;
			for (i = 0; i < sy; i++) {
				memcpy(ptr + index, p->frames + m_index, dx);

				index += sx;
				m_index += p->SizeX;

				_y++;
				if (_y >= p->SizeY) {
					m_index = 0;
					_y = 0;
				}
			}
		} else {
			_y = y0;
			index = 0;
			m_index = y0 * p->SizeX + cx - sx2;
			int max_frames_size = p->SizeX * p->SizeY * p->Size;
			for (i = 0; i < sy; i++) {
				if (m_index + sx >= max_frames_size) {
					memcpy(ptr + index, p->frames + m_index, max_frames_size - m_index);
				} else {
					memcpy(ptr + index, p->frames + m_index, sx);
				}

				index += sx;
				m_index += p->SizeX;

				_y++;
				if (_y >= p->SizeY) {
					m_index = cx - sx2;
					_y = 0;
				}
			}
		}
	}

	// Holes prevention: overriding only non-zero pixels
	XGR_PutSpr(x, y, sx, sy, ptr, XGR_HIDDEN_FON);
	delete[] ptr;

	_y = 0;

	scr_x = sx2;
	scr_y = sy2;

	/*
		if(scr_x > MAP_PTR_X && scr_x < sx - MAP_PTR_X && scr_y > MAP_PTR_X && scr_y < sy -
	   MAP_PTR_X) XGR_Rectangle(x + scr_x - MAP_PTR_X2,y + scr_y -
	   MAP_PTR_X2,MAP_PTR_X,MAP_PTR_X,aciMapVngColors[aciGamerColor],aciMapVngColors[aciGamerColor],XGR_FILLED);
	*/

#ifdef _ACI_MAP_TESTING_
	index = 2;
	for (_y = 0; _y < (1 << MAP_POWER_Y); _y += 256) {
		for (_x = 0; _x < (1 << MAP_POWER_X); _x += 256) {
			scr_x = -1;
			scr_x0 = ((_x * p->SizeX) >> MAP_POWER_X);

			if (cx < sx2) {
				if (p->SizeX - scr_x0 < dx)
					scr_x = scr_x0 - (p->SizeX - dx);
				else {
					if (scr_x0 < sx - dx)
						scr_x = scr_x0 + dx;
					else
						scr_x = -1;
				}
			} else {
				if (p->SizeX - cx < sx2) {
					if (p->SizeX - scr_x0 < sx - dx)
						scr_x = scr_x0 - (p->SizeX - (sx - dx));
					else {
						if (scr_x0 < dx)
							scr_x = scr_x0 + (sx - dx);
						else
							scr_x = -1;
					}
				} else {
					scr_x = scr_x0 - (cx - sx2);
				}
			}
			scr_y = ((_y * p->SizeY) >> MAP_POWER_Y) - y0;
			if (scr_y < 0)
				scr_y += p->SizeY;

			if (scr_x > MAP_PTR_X && scr_x < sx - MAP_PTR_X && scr_y > MAP_PTR_X &&
				scr_y < sy - MAP_PTR_X) {
				switch (index) {
				case 1:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						MAP_COLOR1,
						MAP_COLOR1,
						XGR_FILLED
					);
					break;
				case 2:
					XGR_SetPixel(x + scr_x, y + scr_y, (_y >> 8) & 255);
					break;
				case 3:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						MAP_COLOR3,
						MAP_COLOR3,
						XGR_FILLED
					);
					break;
				}
			}
		}
	}
#else
	index = getObjectPosition(_x, _y);
	while (index != -1) {
		if (index) {
			scr_x = -1;
			scr_x0 = ((_x * p->SizeX) >> MAP_POWER_X);

			if (cx < sx2) {
				if (p->SizeX - scr_x0 < dx)
					scr_x = scr_x0 - (p->SizeX - dx);
				else {
					if (scr_x0 < sx - dx)
						scr_x = scr_x0 + dx;
					else
						scr_x = -1;
				}
			} else {
				if (p->SizeX - cx < sx2) {
					if (p->SizeX - scr_x0 < sx - dx)
						scr_x = scr_x0 - (p->SizeX - (sx - dx));
					else {
						if (scr_x0 < dx)
							scr_x = scr_x0 + (sx - dx);
						else
							scr_x = -1;
					}
				} else {
					scr_x = scr_x0 - (cx - sx2);
				}
			}
			scr_y = ((_y * p->SizeY) >> MAP_POWER_Y) - y0;
			if (scr_y < 0)
				scr_y += p->SizeY;

			if (scr_x > MAP_PTR_X && scr_x < sx - MAP_PTR_X && scr_y > MAP_PTR_X &&
				scr_y < sy - MAP_PTR_X) {
				switch (index) {
				case 1:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						MAP_COLOR1,
						MAP_COLOR1,
						XGR_FILLED
					);
					break;
#	ifdef _ACI_SHOW_BUGS_ON_MAP_
				case 2:
					XGR_SetPixel(x + scr_x, y + scr_y, MAP_COLOR2);
					break;
#	endif
				case 3:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						MAP_COLOR3,
						MAP_COLOR3,
						XGR_FILLED
					);
					break;
				case 4:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[0],
						aciMapVngColors[0],
						XGR_FILLED
					);
					break;
				case 5:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[1],
						aciMapVngColors[1],
						XGR_FILLED
					);
					break;
				case 6:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[2],
						aciMapVngColors[2],
						XGR_FILLED
					);
					break;
				case 7:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[3],
						aciMapVngColors[3],
						XGR_FILLED
					);
					break;
				case 8:
					if (scr_x > MAP_PTR_XL && scr_x < sx - MAP_PTR_XL && scr_y > MAP_PTR_XL &&
						scr_y < sy - MAP_PTR_XL)
						XGR_Rectangle(
							x + scr_x - MAP_PTR_XL2,
							y + scr_y - MAP_PTR_XL2,
							MAP_PTR_XL,
							MAP_PTR_XL,
							aciMapVngColors[3],
							aciMapVngColors[0],
							XGR_FILLED
						);
					break;
				case 9:
					if (scr_x > MAP_PTR_XL && scr_x < sx - MAP_PTR_XL && scr_y > MAP_PTR_XL &&
						scr_y < sy - MAP_PTR_XL)
						XGR_Rectangle(
							x + scr_x - MAP_PTR_XL2,
							y + scr_y - MAP_PTR_XL2,
							MAP_PTR_XL,
							MAP_PTR_XL,
							aciMapVngColors[3],
							aciMapVngColors[1],
							XGR_FILLED
						);
					break;
				case 10:
					if (scr_x > MAP_PTR_XL && scr_x < sx - MAP_PTR_XL && scr_y > MAP_PTR_XL &&
						scr_y < sy - MAP_PTR_XL)
						XGR_Rectangle(
							x + scr_x - MAP_PTR_XL2,
							y + scr_y - MAP_PTR_XL2,
							MAP_PTR_XL,
							MAP_PTR_XL,
							aciMapVngColors[3],
							aciMapVngColors[2],
							XGR_FILLED
						);
					break;
				case 11:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[5],
						aciMapVngColors[5],
						XGR_FILLED
					);
					break;
				case 12:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[6],
						aciMapVngColors[6],
						XGR_FILLED
					);
					break;
				case 13:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[7],
						aciMapVngColors[7],
						XGR_FILLED
					);
					break;
				case 14:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[8],
						aciMapVngColors[8],
						XGR_FILLED
					);
					break;
				case 15:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[9],
						aciMapVngColors[9],
						XGR_FILLED
					);
					break;
				case 16:
					XGR_Rectangle(
						x + scr_x - MAP_PTR_X2,
						y + scr_y - MAP_PTR_X2,
						MAP_PTR_X,
						MAP_PTR_X,
						aciMapVngColors[10],
						aciMapVngColors[10],
						XGR_FILLED
					);
					break;
				}
			}
		}
		index = getObjectPosition(_x, _y);
	}
#endif
}

void load_map_bmp(int num) {
	vangers::legacy::act_int_dispatcher()->mapObj->free();
	if (vangers::legacy::act_int_dispatcher()->wMap->world_ids[num] == -1 ||
		!(vangers::legacy::act_int_dispatcher()->map_names[vangers::legacy::act_int_dispatcher()->wMap->world_ids[num]]))
		ErrH.Abort("Map BMP not present...");
	vangers::legacy::act_int_dispatcher()->mapObj->load(vangers::legacy::act_int_dispatcher()->map_names[vangers::legacy::act_int_dispatcher()->wMap->world_ids[num]], 1);
	vangers::legacy::act_int_dispatcher()->unlock();
	aciPrepareWorldsMenu();
	aciChangeWorld(num);
}

void change_screen(int mode) {
	vangers::legacy::act_int_dispatcher()->change_ibs(mode);
	vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
	set_map_to_ibs(vangers::legacy::act_int_dispatcher()->curIbs);
}

void aciSendEvent2actint(int code, actintItemData *p, int data) {
	vangers::legacy::act_int_dispatcher()->send_event(ActIntActionFromEventCode(code), data, p);
}

actintItemData *aciGetLast(void) {
	invItem *itm;
	invItem *p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	itm = p;
	while (p) {
		if (p->dropCount > itm->dropCount)
			itm = p;

		p = (invItem *)p->prev;
	}
	if (itm)
		return itm->item_ptr;
	return NULL;
}

const double _PI128 = 3.14 / 128.0;
void a_calc_tables(void) {
	int i;
	double phi;
	if (!aSinTable && !aCosTable) {
		aSinTable = new int[256];
		aCosTable = new int[256];

		for (i = 0; i < 256; i++) {
			phi = ((double)i) * _PI128;
			aSinTable[i] = (int)(sin(phi) * 256.0);
			aCosTable[i] = (int)(cos(phi) * 256.0);
		}
	}
}

void a_buf_setpixel(int x, int y, int sx, int sy, int col, unsigned char *buf) {
	buf[x + y * sx] = col;
}

void a_buf_line(int x1, int y1, int x2, int y2, int col, int sx, int sy, unsigned char *buf) {
	int dx, dy, xinc, yinc, err, cnt, index, i_xinc, i_yinc;

	dx = x2 - x1;
	dy = y2 - y1;

	xinc = (dx > 0) ? 1 : (dx < 0) ? (-1) : 0;
	yinc = (dy > 0) ? 1 : (dy < 0) ? (-1) : 0;

	i_xinc = xinc;
	i_yinc = (dy > 0) ? sx : (dy < 0) ? (-sx) : 0;

	dx = abs(dx);
	dy = abs(dy);
	index = x1 + y1 * sx;
	if (dx > dy) {
		err = dx / 2;
		cnt = dx + 1;
		while (cnt--) {
			buf[index] = col;
			x1 += xinc;
			index += i_xinc;

			err += dy;
			if (err >= dx) {
				if (cnt)
					buf[index] = col;
				err -= dx;
				y1 += yinc;
				index += i_yinc;
			}
		}
	} else {
		err = dy / 2;
		cnt = dy + 1;
		while (cnt--) {
			buf[index] = col;
			y1 += yinc;
			index += i_yinc;
			err += dx;
			if (err >= dy) {
				if (cnt)
					buf[index] = col;
				err -= dy;
				x1 += xinc;
				index += i_xinc;
			}
		}
	}
}

void a_buf_line2(int x1, int y1, int x2, int y2, int col, int sx, int sy, unsigned char *buf) {
	int dx, dy, xinc, yinc, err, cnt, index, i_xinc, i_yinc;

	dx = x2 - x1;
	dy = y2 - y1;

	xinc = (dx > 0) ? 1 : (dx < 0) ? (-1) : 0;
	yinc = (dy > 0) ? 1 : (dy < 0) ? (-1) : 0;

	i_xinc = xinc;
	i_yinc = (dy > 0) ? sx : (dy < 0) ? (-sx) : 0;

	dx = abs(dx);
	dy = abs(dy);
	index = x1 + y1 * sx;
	if (dx > dy) {
		err = dx / 2;
		cnt = dx + 1;
		while (cnt--) {
			buf[index] = col;
			x1 += xinc;
			index += i_xinc;

			err += dy;
			if (err >= dx) {
				err -= dx;
				y1 += yinc;
				index += i_yinc;
			}
		}
	} else {
		err = dy / 2;
		cnt = dy + 1;
		while (cnt--) {
			buf[index] = col;
			y1 += yinc;
			index += i_yinc;
			err += dx;
			if (err >= dy) {
				err -= dy;
				x1 += xinc;
				index += i_xinc;
			}
		}
	}
}

void fill_buf(int fx, int fy, int src_col, int dest_col, int sx, int sy, unsigned char *buf) {
	int x, y, flag = 1, index;

	buf[fx + fy * sx] = dest_col;

	while (flag) {
		index = 0;
		flag = 0;
		for (y = 0; y < sy; y++) {
			for (x = 0; x < sx; x++) {
				if (buf[index] == src_col) {
					if (x && buf[index - 1] == dest_col) {
						flag = 1;
						buf[index] = dest_col;
					}
					if (x < sx - 1 && buf[index + 1] == dest_col) {
						flag = 1;
						buf[index] = dest_col;
					}
					if (y && buf[index - sx] == dest_col) {
						flag = 1;
						buf[index] = dest_col;
					}
					if (y < sy - 1 && buf[index + sx] == dest_col) {
						flag = 1;
						buf[index] = dest_col;
					}
				}
				index++;
			}
		}
	}
}

void free_cell_frame(void) {
	delete[] vangers::legacy::cell_frame();
}

void build_cell_frame(void) {
	int dx = vangers::legacy::cell_size();
	int dxx = dx * dx;
	int dx2 = dx >> 1;
	int dx4 = dx >> 2;

	unsigned char *cell = new unsigned char[(dx + 1) * (dx + 1)];
	memset(cell, 0, (dx + 1) * (dx + 1));
	/*
		a_buf_line(dx2,0,dx,dx4,1,dx + 1,dx + 1,cell);
		a_buf_line(dx,dx4,dx,dx2 + dx4,1,dx + 1,dx + 1,cell);
		a_buf_line(dx,dx2 + dx4,dx2,dx,1,dx + 1,dx + 1,cell);
		a_buf_line(dx2,dx,0,dx2 + dx4,1,dx + 1,dx + 1,cell);
		a_buf_line(0,dx2 + dx4,0,dx4,1,dx + 1,dx + 1,cell);
		a_buf_line(0,dx4,dx2,0,1,dx + 1,dx + 1,cell);
	*/
	a_buf_line(dx2, 0, dx, dx4, 1, dx + 1, dx + 1, cell);
	a_buf_line(0, dx - dx4, dx2, dx, 1, dx + 1, dx + 1, cell);

	a_buf_line(dx, dx4, dx, dx - dx4, 1, dx + 1, dx + 1, cell);
	a_buf_line(0, dx - dx4, 0, dx4, 1, dx + 1, dx + 1, cell);

	a_buf_line(dx, dx - dx4, dx2, dx, 1, dx + 1, dx + 1, cell);
	a_buf_line(dx2, 0, 0, dx4, 1, dx + 1, dx + 1, cell);

	fill_buf(dx2, dx2, 0, 2, dx + 1, dx + 1, cell);

	vangers::legacy::cell_frame() = cell;
}

void swap_buf_col(int src, int dest, int sx, int sy, unsigned char *buf) {
	int i, j, index = 0;
	for (i = 0; i < sy; i++) {
		for (j = 0; j < sx; j++) {
			if (buf[index] == src)
				buf[index] = dest;
			index++;
		}
	}
}

void mem_putspr(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int bsy,
	unsigned char *src,
	unsigned char *dest
) {
	int i, j, index = 0, b_index = 0;

	index = x + y * bsx;
	for (i = 0; i < sy; i++) {
		for (j = 0; j < sx; j++) {
			if (src[b_index])
				dest[index + j] = src[b_index];
			b_index++;
		}
		index += bsx;
	}
}

void mem_putspr_h(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int bsy,
	unsigned char *src,
	unsigned char *dest
) {
	int i, j, index = x + y * bsx, b_index = 0;
	int h, h1;

	for (i = 0; i < sy; i++) {
		for (j = 0; j < sx; j++) {
			if (src[b_index]) {
				h1 = dest[index + j];
				h = src[b_index];
				if (h > h1)
					dest[index + j] = h;
			}
			b_index++;
		}
		index += bsx;
	}
}

void aci_iScreenQuant(void) {
	vangers::legacy::act_int_dispatcher()->iKeyQuant();
	vangers::legacy::act_int_dispatcher()->EventQuant();

	vangers::legacy::ml_dispatcher()->quant();

	vangers::legacy::act_int_dispatcher()->i_redraw();
	vangers::legacy::act_int_dispatcher()->i_flush();
}

void aci_SendEvent(int cd, int dt) {
	vangers::legacy::act_int_dispatcher()->send_event(ActIntActionFromEventCode(cd), dt);
}

static void SetDialogPanelVisible(int type, bool visible) {
	InfoPanel *panel = vangers::legacy::act_int_dispatcher() != nullptr ? vangers::legacy::act_int_dispatcher()->get_info_panel(type) : nullptr;
	if (panel == nullptr) {
		return;
	}
	if (panel->iScreenOwner != nullptr) {
		auto *object = static_cast<iScreenObject *>(panel->iScreenOwner->owner);
		if (object != nullptr) {
			if (visible) {
				object->curHeightScale = 256;
				object->flags &= ~OBJ_HIDE;
			} else {
				object->curHeightScale = 0;
				object->flags |= OBJ_HIDE;
			}
		}
	}
	if (visible) {
		panel->flags &= ~(IP_NO_REDRAW | IP_HIDDEN);
	} else {
		panel->free_list();
		panel->flags &= ~IP_REDRAW;
		panel->flags |= IP_NO_REDRAW | IP_HIDDEN;
	}
}

void aciResetDialogOverlay(void) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return;
	}
	// UI-only reset. Do not call dgD->endSession() here: on escave entry it
	// would consume the just-started dialog session, mark its cells done and
	// leave the Inquire answer list empty. The session is ended by i_finit
	// when the player actually leaves the escave.
	if (vangers::legacy::act_int_dispatcher()->qMenu != nullptr) {
		vangers::legacy::act_int_dispatcher()->qMenu->finit();
		vangers::legacy::act_int_dispatcher()->qMenu->flags &= ~(FMC_DATA_INIT | FMC_REDRAW);
	}
	const bool session_active = dgD != nullptr && dgD->currentR != nullptr && !dgD->isEnd();
	if (session_active) {
		// A real first-visit greeting is already running (end=0). Keep the
		// answer panel ready so aciNextPhrase can display it; only clear any
		// empty redraw so no black bar is painted before the first phrase.
		if (InfoPanel *answer = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL)) {
			SetDialogPanelVisible(ACI_ANSWER_PANEL, true);
			if (answer->items == nullptr || answer->items->Size == 0) {
				answer->flags &= ~IP_REDRAW;
			}
		}
	} else {
		// Escave started without a live conversation (re-entry or a finished
		// room): keep the counselor windows closed until Inquire opens them.
		SetDialogPanelVisible(ACI_QUEST_PANEL, false);
		SetDialogPanelVisible(ACI_ANSWER_PANEL, false);
	}
}

void aciShowDialogOverlay(void) {
	SetDialogPanelVisible(ACI_QUEST_PANEL, true);
	InfoPanel *answer = vangers::legacy::act_int_dispatcher() != nullptr ? vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL) : nullptr;
	const bool answer_has_text =
		answer != nullptr && answer->items != nullptr && answer->items->Size > 0;
	if (answer_has_text) {
		SetDialogPanelVisible(ACI_ANSWER_PANEL, true);
	} else {
		// A fresh question has no counselor answer yet. Keep the upper window
		// closed instead of showing an empty/stale phrase from the previous
		// visit; aciAskQuestion reopens it when a real answer arrives.
		SetDialogPanelVisible(ACI_ANSWER_PANEL, false);
	}
}

void aci_LocationQuantPrepare(void) {
	aciSpeechBegLocked = aciSpeechEndLocked = 0;
	aciSpeechStarted = aciEndSpeech = 0;
	aciEscaveDead = aciEscaveEmpty = 0;
	aciBreathFlag = 0;
	aciEscaveEntryInput = 0;

	vangers::legacy::act_int_dispatcher()->i_init();
	iScrQuantPrepare();
	iKeyClear();
}

static void aciFinishPauseScreen(void) {
	if (!acsAllocFlag || !vangers::legacy::screen_dispatcher())
		return;
	acsAllocFlag = 0;
	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) && vangers::legacy::screen_dispatcher()->curScr) {
		vangers::legacy::screen_dispatcher()->curScr->ChangeCoords(-(XGR_MAXX - 640) / 2, -(XGR_MAXY - 480) / 2);
	}
	vangers::legacy::screen_dispatcher()->free_mem();
	if (vangers::legacy::act_int_dispatcher()->flags & AS_FULLSCR && !(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)) {
		XGR_MouseHide();
	} else
		vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;

	vangers::legacy::iscreen_dispatcher()->flags &= ~MS_LEFT_PRESS;
	vangers::legacy::iscreen_dispatcher()->flags &= ~MS_RIGHT_PRESS;
	vangers::legacy::iscreen_dispatcher()->flags &= ~MS_MOVED;
	iHandleExtEvent(iEXT_UPDATE_TUTORIAL_MODE);
	iHandleExtEvent(iEXT_UPDATE_SOUND_MODE);
	iHandleExtEvent(iEXT_UPDATE_SOUND_VOLUME);

	if (vangers::legacy::network_on())
		vangers::legacy::keyboard_locked() = 0;

	acsScreenID = ACS_PAUSE_SCREEN1;
	iSaveData();
	if (KeyBuf)
		KeyBuf->clear();
}

void acsClosePauseScreen(void) {
	aciFinishPauseScreen();
}

static void aciResetLocationPauseState(void) {
	aciFinishPauseScreen();

	iPause = 0;
	if (vangers::legacy::network_on())
		vangers::legacy::keyboard_locked() = 0;
	acsScreenID = ACS_PAUSE_SCREEN1;
	if (KeyBuf)
		KeyBuf->clear();
}

void aci_LocationQuantFinit(void) {
	aciResetLocationPauseState();
	iScrQuantFinit();
	vangers::legacy::act_int_dispatcher()->i_finit();
	aciKillLinks();
	vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
	vangers::legacy::auto_run() = iGetOptionValue(iAUTO_ACCELERATION);
}

void loadMouseFrames(void) {
	XStream fh;
	if (actintLowResFlag)
		fh.open("resource/actint/640x480/mouse.bml", XS_IN);
	else
		fh.open("resource/actint/800x600/mouse.bml", XS_IN);
	fh > aMouseSizeX > aMouseSizeY > aMouseSize;
	aMouseFrames = new unsigned char[aMouseSizeX * aMouseSizeY * aMouseSize];
	fh.read(aMouseFrames, aMouseSizeX * aMouseSizeY * aMouseSize);
	fh.close();

	fh.open("resource/iscreen/mouse.bml");
	fh > vangers::legacy::mouse_size_x() > vangers::legacy::mouse_size_y() > vangers::legacy::mouse_size();
	vangers::legacy::mouse_frames() = new unsigned char[vangers::legacy::mouse_size_x() * vangers::legacy::mouse_size_y() * vangers::legacy::mouse_size()];
	fh.read(vangers::legacy::mouse_frames(), vangers::legacy::mouse_size_x() * vangers::legacy::mouse_size_y() * vangers::legacy::mouse_size());
	fh.close();

	MouseSize2 = vangers::legacy::mouse_size() / 2;
}

int aciReInitItem(actintItemData *p) {
	int id;
	invItem *it = vangers::legacy::act_int_dispatcher()->get_item_ptr(p->type);
	if (!it) {
		std::cout << "aciReInitItem !it p:" << p << std::endl;
		return 0;
	}
	it->item_ptr = p;
	p->actintOwner = it;

	if (it->slotType != -1) {
		id = vangers::legacy::act_int_dispatcher()->curMatrix->get_item_slot(it);
		if (id != -1)
			aciSendEvent2itmdsp(ACI_ACTIVATE_ITEM, p, id);
	}
	return 1;
}

int aciReInitItemXY(actintItemData *p, int x, int y) {
	int id;
	invItem *it = vangers::legacy::act_int_dispatcher()->get_item_ptr_xy(p->type, x, y);
	if (!it) {
		std::cout << "aciReInitItemXY !it p:" << p << std::endl;
		return 0;
	}
	it->item_ptr = p;
	p->actintOwner = it;

	if (it->slotType != -1) {
		id = vangers::legacy::act_int_dispatcher()->curMatrix->get_item_slot(it);
		if (id != -1)
			aciSendEvent2itmdsp(ACI_ACTIVATE_ITEM, p, id);
	}
	return 1;
}

void aciKillLinks(void) {
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	invItem *p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	while (p) {
		if (p->item_ptr)
			p->item_ptr->actintOwner = NULL;
		p->item_ptr = NULL;
		p = (invItem *)p->prev;
	}
}

void aciAutoMoveItems(void) {
	int i, x, y, sz;
	invItem *p, *p1;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix || !vangers::legacy::act_int_dispatcher()->secondMatrix)
		return;

	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	sz = vangers::legacy::act_int_dispatcher()->curMatrix->items->Size;
	for (i = 0; i < sz; i++) {
		p1 = (invItem *)p->prev;
		x = p->MatrixX;
		y = p->MatrixY;
		vangers::legacy::act_int_dispatcher()->curMatrix->remove_item(p);
		if (!vangers::legacy::act_int_dispatcher()->secondMatrix->auto_put_item(p)) {
			vangers::legacy::act_int_dispatcher()->curMatrix->put_item(x, y, p);
		} else {
			((uvsActInt *)p->uvsDataPtr)->pos_x = p->MatrixX;
			((uvsActInt *)p->uvsDataPtr)->pos_y = p->MatrixY;
		}
		p = p1;
	}
	SOUND_DROP();
	vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
}

void aciSetMechName(void) {
	iScreenObject *obj;
	iStringElement *str;
	if (!vangers::legacy::act_int_dispatcher()->secondMatrix)
		return;

	obj = (iScreenObject *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_ID_OBJ];
	str = (iStringElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_ID_STR];
	if (!obj || !str)
		return;

	if (vangers::legacy::act_int_dispatcher()->secondMatrix->mech_name)
		strcpy(str->string, vangers::legacy::act_int_dispatcher()->secondMatrix->mech_name);
	else
		strcpy(str->string, " ");

	str->SizeX = str->SizeY = 0;
	str->lX = str->lY = 0;
	obj->init();
}

uvsActInt *aciGetMechos(int id) {
	uvsActInt *p = vangers::legacy::g_mechos();

	while (p) {
		if (p->type == id)
			return p;
		p = (uvsActInt *)p->next;
	}
	return NULL;
}

uvsActInt *aciGetGamerItem(int id) {
	uvsActInt *p = vangers::legacy::g_gamer();

	while (p) {
		if (p->type == id)
			return p;
		p = (uvsActInt *)p->next;
	}
	return NULL;
}

uvsActInt *aciGetShopItem(int id) {
	uvsActInt *p = vangers::legacy::g_item();

	while (p) {
		if (p->type == id)
			return p;
		p = (uvsActInt *)p->next;
	}
	return NULL;
}

void aciSell_Item(invItem *p) {
	int cr;
	invItem *it = vangers::legacy::act_int_dispatcher()->get_iitem(p->ID);
	uvsActInt *ptr = (uvsActInt *)p->uvsDataPtr;
	listElem *el = (listElem *)vangers::legacy::g_item();

	if (!ptr)
		ErrH.Abort("Bad sell item...");

	ptr->delink(vangers::legacy::g_gamer());
	ptr->link(el);
	vangers::legacy::g_item() = (uvsActInt *)el;

	if (!(p->flags & INV_ITEM_NO_PAY))
		uvsActIntSell(ptr);

	if (!it->uvsDataPtr &&
		(!vangers::legacy::act_int_dispatcher()->curLocData->ExcludeItems[p->ID] || (p->flags & INV_ITEM_NO_PAY))) {
		it->uvsDataPtr = ptr;
	}

	if (!(p->flags & INV_ITEM_NO_PAY)) {
		cr = aciGetCurCredits();
		cr += ptr->sell_price;
		aciUpdateCurCredits(cr);
	}

	vangers::legacy::act_int_dispatcher()->free_item(p);
}

void aciSell_Matrix(invMatrix *p) {
	int cr;
	invItem *itm = (invItem *)p->items->last, *itm1;
	uvsActInt *ptr = (uvsActInt *)p->uvsDataPtr;
	if (!ptr)
		ErrH.Abort("Bad sell mechos...");
	while (itm) {
		itm1 = (invItem *)itm->prev;
		p->items->dconnect((iListElement *)itm);
		aciSell_Item(itm);
		itm = itm1;
	}
	cr = aciGetCurCredits();
	cr += ptr->sell_price;
	aciUpdateCurCredits(cr);
}

int aciCheckSellItem(void) {
	int x = vangers::legacy::mouse_x();
	iScreenObject *p;
	iAVIElement *el = (iAVIElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_AVI_ID];
	if (!el)
		return 0;
	p = (iScreenObject *)el->owner;
	if (p->owner)
		x += ((iScreen *)p->owner)->ScreenOffs;
	if (p->CheckXY(x, vangers::legacy::mouse_y()))
		return 1;
	return 0;
}

void aciInitInfoPanels(void) {
	InfoPanel *pl;
	CounterPanel *cp;
	iBitmapElement *el;
	fncMenu *mn;
	iScreenObject *obj;
	iScreen *scr;
	iAVIElement *avi;

	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->s_objList[ACI_QUEST_PANEL_ID];
	pl = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_QUEST_PANEL);
	if (el && pl) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		pl->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		pl->PosY = obj->PosY + el->lY;

		pl->iScreenOwner = el;
		pl->SizeX = el->bSizeX;
		pl->SizeY = el->bSizeY;

		pl->free_list();
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->s_objList[ACI_ANSWER_PANEL_ID];
	pl = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (el && pl) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		pl->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		pl->PosY = obj->PosY + el->lY;

		pl->iScreenOwner = el;
		pl->SizeX = el->bSizeX;
		pl->SizeY = el->bSizeY;

		pl->free_list();
		pl->set_redraw();
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->s_objList[ACI_TIME_PANEL_ID];
	pl = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_SHOP_TIME_PANEL);
	if (el && pl) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		pl->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		pl->PosY = obj->PosY + el->lY;

		pl->iScreenOwner = el;
		pl->SizeX = el->bSizeX;
		pl->SizeY = el->bSizeY;

		pl->free_list();
		pl->set_redraw();
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_PRICE_PANEL_ID];
	pl = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_PRICE_PANEL);
	if (el && pl) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		pl->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		pl->PosY = obj->PosY + el->lY;

		pl->iScreenOwner = el;
		pl->SizeX = el->bSizeX;
		pl->SizeY = el->bSizeY;

		pl->free_list();
		pl->set_redraw();
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_INFO_PANEL_ID];
	pl = vangers::legacy::act_int_dispatcher()->iscr_iP;
	if (el && pl) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		pl->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		pl->PosY = obj->PosY + el->lY;

		pl->iScreenOwner = el;
		pl->SizeX = el->bSizeX;
		pl->SizeY = el->bSizeY;

		pl->free_list();
		pl->set_redraw();
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_CREDITS_PANEL_ID];
	cp = vangers::legacy::act_int_dispatcher()->get_icounter(ACI_CREDITS_PANEL);
	if (el && cp) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		cp->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		cp->PosY = obj->PosY + el->lY;

		cp->iScreenOwner = el;
		cp->SizeX = el->bSizeX;
		cp->SizeY = el->bSizeY;
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->s_objList[ACI_QUEST_PANEL_ID];
	mn = vangers::legacy::act_int_dispatcher()->get_imenu(ACI_QUEST_MENU);
	if (vangers::legacy::act_int_dispatcher()->qMenu && el) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		vangers::legacy::act_int_dispatcher()->qMenu->data = el;

		vangers::legacy::act_int_dispatcher()->qMenu->ScreenX = obj->PosX + el->lX - scr->ScreenOffs;
		vangers::legacy::act_int_dispatcher()->qMenu->ScreenY = obj->PosY + el->lY;

		vangers::legacy::act_int_dispatcher()->qMenu->ScreenSizeX = obj->SizeX;
		vangers::legacy::act_int_dispatcher()->qMenu->ScreenSizeY = obj->SizeY;
	}
	el = (iBitmapElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_ITEMS_MENU_ID];
	mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (mn && el) {
		obj = (iScreenObject *)el->owner;
		scr = (iScreen *)obj->owner;

		mn->iScreenOwner = el;

		mn->SizeX = el->bSizeX;
		mn->SizeY = el->bSizeY;

		mn->PosX = obj->PosX + el->lX - scr->ScreenOffs;
		mn->PosY = obj->PosY + el->lY;

		vangers::legacy::act_int_dispatcher()->clear_menu(mn);
	}
	avi = (iAVIElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_AVI_ID];
	if (avi) {
		obj = (iScreenObject *)avi->owner;
		if (obj->flags & OBJ_TRIGGER) {
			((iTriggerObject *)obj)->state = 0;
			((iTriggerObject *)obj)->trigger_init();
		}
	}
}

void aciInitAviObject(void) {
	fncMenu *mn;
	iScreenObject *obj;
	iAVIElement *avi;

	avi = (iAVIElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_AVI_ID];
	if (avi) {
		obj = (iScreenObject *)avi->owner;
		if (obj->flags & OBJ_TRIGGER) {
			((iTriggerObject *)obj)->state = 0;
			((iTriggerObject *)obj)->trigger_init();
		}
	}
	mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (mn)
		mn->flags &= ~FM_ACTIVE;

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_LIST_MODE:
		vangers::legacy::ev_line_id() = MECHOS_MODE;
		break;
	case ITEMS_LIST_MODE:
		vangers::legacy::ev_line_id() = ITEMS_MODE;
		break;
	case WEAPONS_LIST_MODE:
		vangers::legacy::ev_line_id() = WEAPONS_MODE;
		break;
	}
	aciCurAviIndex = ACI_PICTURE_AVI_ENG;
}

void redraw_fnc(int x, int y, int sx, int sy, int fnc) {
	switch (fnc) {
	case FMENU_MAP:
		show_map(x, y, sx, sy);
		break;
	case FMENU_WMAP:
		if (vangers::legacy::act_int_dispatcher()->wMap) {
			vangers::legacy::act_int_dispatcher()->wMap->redraw(
				x + ((sx - vangers::legacy::act_int_dispatcher()->wMap->SizeX) >> 1), y + ((sy - vangers::legacy::act_int_dispatcher()->wMap->SizeY) >> 1)
			);
		} else {
			XGR_Rectangle(x, y, sx, sy, 0, 0, XGR_FILLED);
		}
		break;
	case FMENU_TARGETS:
		break;
	case FMENU_CAMERAS:
		aciShowCamerasMenu(x, y, sx, sy);
		break;
	case FMENU_PARAMETERS:
		aciRedrawParamsPanel(x, y, sx, sy);
		break;
	default:
		XGR_Rectangle(x, y, sx, sy, 0, 0, XGR_FILLED);
		break;
	}
}

void aciSetTimePanel(void) {
	char *p;
	int d, h, m, s;

	InfoPanel *iPl;
	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
		iPl = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_SHOP_TIME_PANEL);
	else
		iPl = vangers::legacy::act_int_dispatcher()->get_aci_info_panel(ACI_TIME_PANEL);

	if (!iPl)
		return;

	if (vangers::legacy::network_on()) {
		GetNetworkGameTime(d, h, m, s);
	} else {
		d = vangers::legacy::con_timer().day;
		h = vangers::legacy::con_timer().hour;
		m = vangers::legacy::con_timer().min;
		s = vangers::legacy::con_timer().sec;
	}

	const int col =
		(vangers::legacy::cur_color_scheme()[FM_SELECT_BORDER_COL] << 8) | vangers::legacy::cur_color_scheme()[FM_SELECT_COL];

#ifdef VANGERS_SCRIPTING
	std::string live_label, live_time;
	if (uvsLiveTimePanelLines(d, h, m, s, &live_label, &live_time)) {
		const std::string label = vangers::settings::utf8_to_cp866(live_label);
		const std::string time_text = vangers::settings::utf8_to_cp866(live_time);
		iPl->free_list();
		iPl->add_item(label.c_str());
		iPl->add_item(time_text.c_str(), -1, col);
		if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
			iPl->set_redraw();
		return;
	}
#endif

	vangers::legacy::con_timer().sTime.init();

	if (d < 100)
		vangers::legacy::con_timer().sTime < " ";
	if (d < 10)
		vangers::legacy::con_timer().sTime < " ";

	vangers::legacy::con_timer().sTime <= d < " ";
	if (h < 10)
		vangers::legacy::con_timer().sTime < "0";
	vangers::legacy::con_timer().sTime <= h < ":";
	if (m < 10)
		vangers::legacy::con_timer().sTime < "0";
	vangers::legacy::con_timer().sTime <= m < ":";
	if (s < 10)
		vangers::legacy::con_timer().sTime < "0";
	vangers::legacy::con_timer().sTime <= s;

	p = vangers::legacy::con_timer().sTime.GetBuf();

	iPl->free_list();
	iPl->add_item(aciSTR_DAY);
	iPl->add_item(p, -1, col);

	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
		iPl->set_redraw();
}

void aciInitEvLineID(void) {
	fncMenu *mn;
	iTriggerObject *p = (iTriggerObject *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_TRIGGER_ID];
	if (!p)
		return;

	if (vangers::legacy::g_mechos()) {
		p->state = 2;
		p->init_state();
	} else {
		p->state = 0;
		p->init_state();
	}
	vangers::legacy::ev_line_id() = p->state + 1;

	p = (iTriggerObject *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_AVI_OBJ_ID];
	if (p) {
		mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
		if (mn)
			mn->flags &= ~FM_ACTIVE;
		p->state = 0;
		p->init_state();
	}
	switch (vangers::legacy::bunch_number()) {
	case 2:
		aciCurAviIndexDelta = 0;
		break;
	case 0:
		aciCurAviIndexDelta = ACI_PICTURE_AVI_ENG2;
		break;
	case 1:
		aciCurAviIndexDelta = ACI_PICTURE_AVI_ENG3;
		break;
	}
}

void aciInitWorldIDs(void) {
	int i;
	signed char *ids;
	uvsWorld *wrld;
	aciWorldInfo *a_wrld;
	if (!vangers::legacy::act_int_dispatcher()->wMap)
		return;
	ids = vangers::legacy::act_int_dispatcher()->wMap->world_ids;

	memset(ids, -1, AS_MAX_WORLD);

	for (i = 0; i < WORLD_MAX && i < AS_MAX_WORLD; i++) {
		wrld = vangers::legacy::world_table()[i];
		if (wrld == nullptr) {
			continue;
		}
		a_wrld = vangers::legacy::act_int_dispatcher()->wMap->get_world_p(wrld->name);
		if (a_wrld) {
			ids[i] = a_wrld->ID;
			a_wrld->uvsID = i;
		}
	}
	vangers::legacy::act_int_dispatcher()->flags |= AS_WORLDS_INIT;
	//	  aciPrepareWorldsMenu();
}

void aciWorldLinksON(void) {
	int i, cur_id;
	aciWorldInfo *p, *p1;

	if (vangers::legacy::current_world() == -1)
		return;

	cur_id = vangers::legacy::act_int_dispatcher()->wMap->world_ids[vangers::legacy::current_world()];
	if (cur_id == -1)
		return;

	p = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[cur_id];
	if (!p)
		return;

	for (i = 0; i < AS_MAX_WORLD; i++) {
		p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[i];
		if (i != cur_id && p1) {
			if (p1->links[cur_id] || p->links[i]) {
				p1->flags |= AS_ACCESSIBLE_WORLD;
			}
		}
		if (p1 && uvsReturnWorldGamerVisit(p1->uvsID)) {
			p1->flags |= AS_EXPLORED_WORLD;
		}
	}
	vangers::legacy::act_int_dispatcher()->wMap->flags |= WMAP_REBUILD_PIC;
}

void aciWorldExploredInfo(void) {
	int i;
	aciWorldInfo *p1;

	for (i = 0; i < AS_MAX_WORLD; i++) {
		p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[i];
		if (p1 && uvsReturnWorldGamerVisit(p1->uvsID)) {
			p1->flags |= AS_EXPLORED_WORLD;
		}
	}
}

void aciWorldLinksOFF(void) {
	int i;
	aciWorldInfo *p;

	for (i = 0; i < AS_MAX_WORLD; i++) {
		p = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[i];
		if (p) {
			p->flags &= ~AS_ACCESSIBLE_WORLD;
		}
	}
	vangers::legacy::act_int_dispatcher()->wMap->flags |= WMAP_REBUILD_PIC;
}

void aciOpenWorldLink(int w1, int w2) {
	int id1, id2;
	aciWorldInfo *p1, *p2;

	id1 = vangers::legacy::act_int_dispatcher()->wMap->world_ids[w1];
	id2 = vangers::legacy::act_int_dispatcher()->wMap->world_ids[w2];

	if (id1 == -1 || id2 == -1)
		ErrH.Abort("Bad world ID...");

	p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[id1];
	p2 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[id2];

	if (!p1 || !p2)
		ErrH.Abort("Bad world ptr...");

	p1->links[id2] = 1;
	if (id1 != id2 && p2->links[id1])
		p2->links[id1] = 0;
	vangers::legacy::act_int_dispatcher()->wMap->flags |= WMAP_REBUILD_PIC;
	vangers::legacy::prev_jump_count() = -1;
}

int aciWorldLinkExist(int w1, int w2, int sp_flag) {
	int id1, id2;
	aciWorldInfo *p1, *p2;

	id1 = vangers::legacy::act_int_dispatcher()->wMap->world_ids[w1];
	id2 = vangers::legacy::act_int_dispatcher()->wMap->world_ids[w2];

	if (id1 == -1 || id2 == -1)
		ErrH.Abort("Bad world ID...");

	p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[id1];
	p2 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[id2];

	if (!p1 || !p2)
		ErrH.Abort("Bad world ptr...");

	if (p1->links[id2] || p2->links[id1]) {
		if (!sp_flag || (p1->flags & AS_ACCESSIBLE_WORLD || p2->flags & AS_ACCESSIBLE_WORLD)) {
			return 1;
		}
	}

	return 0;
}

void aciInitAviID(void) {
	invItem *p;
	invMatrix *m;
	iAVIElement *avi;

	InfoPanel *ip = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_PRICE_PANEL);

	avi = (iAVIElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_AVI_ID];
	if (!avi)
		return;

	if (ip) {
		ip->free_list();
		ip->set_redraw();
	}

	if (!vangers::legacy::shop_item()) {
		aciXConv->init();
		*aciXConv < vangers::legacy::video_path() < "empty.avi";
		strcpy(avi->avi_name, aciXConv->address());
		vangers::legacy::ev_line_id() = EMPTY_MODE;
		return;
	}

	if (vangers::legacy::ev_line_id() == MECHOS_MODE || vangers::legacy::ev_line_id() == MECHOS_LIST_MODE ||
		vangers::legacy::ev_line_id() == CHANGE_2_MECHOS_MODE) {
		m = (invMatrix *)vangers::legacy::shop_item();
		vangers::legacy::second_matrix_id() = m->type;
		if (!aciCurAviIndex) {
			if (m->avi_ids && m->avi_ids[aciCurAviIndex + aciCurAviIndexDelta]) {
				strcpy(avi->avi_name, m->avi_ids[aciCurAviIndex + aciCurAviIndexDelta]);
			}
		} else {
			if (m->avi_ids && m->avi_ids[aciCurAviIndex]) {
				strcpy(avi->avi_name, m->avi_ids[aciCurAviIndex]);
			}
		}
		if (ip && m->mech_name) {
			aciInitPricePanel(ip, (iListElement *)m, MECHOS_MODE, 0);

			//			  ip -> add_item(m -> mech_name,-1,aciCurColorScheme[FM_SELECT_COL]);
			//			  ip ->
			// add_item(aciGetPrice((iListElement*)m,MECHOS_MODE,0),-1,aciCurColorScheme[FM_SELECT_COL]);
		}
	} else {
		p = (invItem *)vangers::legacy::shop_item();
		if (p->avi_ids && p->avi_ids[aciCurAviIndex]) {
			strcpy(avi->avi_name, p->avi_ids[aciCurAviIndex]);
		}
		if (ip) {
			aciInitPricePanel(ip, (iListElement *)p, ITEMS_MODE, 0);
		}
	}
}

void aciInitShopAvi(void) {
	iAVIElement *avi;

	avi = (iAVIElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_AVI_ID];
	if (!avi)
		return;

	avi->change_avi(avi->avi_name);
	avi->init_size();
	avi->init_align();
}

void aciNextShopItem(void) {
	invItem *p, *fp;
	invMatrix *m, *fm;
	if (!vangers::legacy::shop_item()) {
		aciInitEvLineID();
		aciChangeList();
		return;
	}

	aciShopMenuDown();

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
		fm = (invMatrix *)vangers::legacy::shop_item();
		m = (invMatrix *)fm->next;
		if (m != fm) {
			while (!m->uvsDataPtr) {
				m = (invMatrix *)m->next;
				if (m == fm)
					break;
			}
			if (!m->uvsDataPtr) {
				vangers::legacy::shop_item() = NULL;
			} else {
				vangers::legacy::shop_item() = (iListElement *)m;
				vangers::legacy::cur_mechos_id() = m->type;
			}
		}
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
	case CHANGE_2_ITEMS_MODE:
		fp = (invItem *)vangers::legacy::shop_item();
		p = (invItem *)fp->next;
		if (p != fp) {
			while (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS) {
				p = (invItem *)p->next;
				if (p == fp)
					break;
			}
			if (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS)
				vangers::legacy::shop_item() = NULL;
			else
				vangers::legacy::shop_item() = (iListElement *)p;
		}
		break;
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
	case CHANGE_2_WEAPONS_MODE:
		fp = (invItem *)vangers::legacy::shop_item();
		p = (invItem *)fp->next;
		if (p != fp) {
			while (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS) {
				p = (invItem *)p->next;
				if (p == fp)
					break;
			}
			if (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS)
				vangers::legacy::shop_item() = NULL;
			else
				vangers::legacy::shop_item() = (iListElement *)p;
		}
		break;
	}
	aciInitAviID();
}

void aciSetShopItem(int id) {
	invItem *p;
	invMatrix *m;
	if (!vangers::legacy::shop_item()) {
		aciInitEvLineID();
		aciChangeList();
		return;
	}

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
	case CHANGE_2_MECHOS_MODE:
		m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
		while (m) {
			if (m->type == id) {
				vangers::legacy::shop_item() = (iListElement *)m;
				vangers::legacy::cur_mechos_id() = m->type;
				break;
			}
			m = (invMatrix *)m->prev;
		}
		if (!m)
			vangers::legacy::shop_item() = NULL;
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
	case CHANGE_2_ITEMS_MODE:
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
	case CHANGE_2_WEAPONS_MODE:
		p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
		while (p) {
			if (p->ID == id) {
				vangers::legacy::shop_item() = (iListElement *)p;
				break;
			}
			p = (invItem *)p->prev;
		}
		if (!p)
			vangers::legacy::shop_item() = NULL;
		break;
	}
	aciInitAviID();
}

void aciPrevShopItem(void) {
	invItem *p, *fp;
	invMatrix *m, *fm;

	if (!vangers::legacy::shop_item()) {
		aciInitEvLineID();
		aciChangeList();
		return;
	}

	aciShopMenuUp();

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
		fm = (invMatrix *)vangers::legacy::shop_item();
		m = (invMatrix *)fm->prev;
		if (!m)
			m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
		while (!m->uvsDataPtr) {
			m = (invMatrix *)m->prev;
			if (!m)
				m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
			if (m == fm)
				break;
		}
		if (!m->uvsDataPtr) {
			vangers::legacy::shop_item() = NULL;
		} else {
			vangers::legacy::shop_item() = (iListElement *)m;
			vangers::legacy::cur_mechos_id() = m->type;
		}
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
	case CHANGE_2_ITEMS_MODE:
		fp = (invItem *)vangers::legacy::shop_item();
		p = (invItem *)fp->prev;
		if (!p)
			p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
		if (p != fp) {
			while (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS) {
				p = (invItem *)p->prev;
				if (!p)
					p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
				if (p == fp)
					break;
			}
			if (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS)
				vangers::legacy::shop_item() = NULL;
			else
				vangers::legacy::shop_item() = (iListElement *)p;
		}
		break;
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
	case CHANGE_2_WEAPONS_MODE:
		fp = (invItem *)vangers::legacy::shop_item();
		p = (invItem *)fp->prev;
		if (!p)
			p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
		if (p != fp) {
			while (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS) {
				p = (invItem *)p->prev;
				if (!p)
					p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
				if (p == fp)
					break;
			}
			if (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS)
				vangers::legacy::shop_item() = NULL;
			else
				vangers::legacy::shop_item() = (iListElement *)p;
		}
		break;
	}
	aciInitAviID();
}

void aciChangeList(void) {
	invItem *p, *fp;
	invMatrix *m, *fm;

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
		fm = m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->first;
		while (!m->uvsDataPtr) {
			m = (invMatrix *)m->next;
			if (m == fm)
				break;
		}
		if (!m->uvsDataPtr) {
			vangers::legacy::shop_item() = NULL;
		} else {
			vangers::legacy::shop_item() = (iListElement *)m;
			vangers::legacy::cur_mechos_id() = m->type;
		}
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
		fp = p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
		while (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS) {
			p = (invItem *)p->next;
			if (p == fp)
				break;
		}
		if (!p->uvsDataPtr || p->classID != AS_ITEM_CLASS)
			vangers::legacy::shop_item() = NULL;
		else
			vangers::legacy::shop_item() = (iListElement *)p;
		break;
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
		fp = p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
		while (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS) {
			p = (invItem *)p->next;
			if (p == fp)
				break;
		}
		if (!p->uvsDataPtr || p->classID != AS_WEAPON_CLASS)
			vangers::legacy::shop_item() = NULL;
		else
			vangers::legacy::shop_item() = (iListElement *)p;
		break;
	}
	aciInitAviID();
	if (vangers::legacy::ev_line_id() == MECHOS_LIST_MODE || vangers::legacy::ev_line_id() == ITEMS_LIST_MODE ||
		vangers::legacy::ev_line_id() == WEAPONS_LIST_MODE)
		aciBuildShopList();
}

void aciInitShopItems(void) {
	invItem *p;
	invMatrix *m;
	uvsActInt *u;

#ifdef _ACI_LOGFILE_
	vangers::legacy::act_int_dispatcher()->logFile.open(aciLogFileName, XS_OUT | XS_APPEND | XS_NOREPLACE);
	vangers::legacy::act_int_dispatcher()->logFile < "\r\nLocation: " < vangers::legacy::cur_location_name();
#endif

	p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->last;
	while (p) {
		p->uvsDataPtr = NULL;
		p = (invItem *)p->prev;
	}

	m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
	while (m) {
		m->uvsDataPtr = NULL;
		m = (invMatrix *)m->prev;
	}

	if (vangers::legacy::act_int_dispatcher()->curMatrix) {
		p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
		while (p) {
			p->uvsDataPtr = NULL;
			p = (invItem *)p->prev;
		}
	}

#ifdef _ACI_LOGFILE_
	vangers::legacy::act_int_dispatcher()->logFile < "\r\n\r\nShopItems :\r\n";
#endif

	u = vangers::legacy::g_mechos();
	while (u) {
		m = vangers::legacy::act_int_dispatcher()->get_imatrix(u->type);
		if (m && !m->uvsDataPtr)
			m->uvsDataPtr = u;
#ifdef _ACI_LOGFILE_
		vangers::legacy::act_int_dispatcher()->logFile < "\r\nMechos \"" < m->mech_name < "\"";
#endif

		u = (uvsActInt *)u->next;
	}
	u = vangers::legacy::g_item();
	while (u) {
		p = vangers::legacy::act_int_dispatcher()->get_iitem(u->type);
		if (p && !p->uvsDataPtr)
			p->uvsDataPtr = u;

#ifdef _ACI_LOGFILE_
		vangers::legacy::act_int_dispatcher()->logFile < "\r\nItem \"" < p->ID_ptr < "\"";
#endif

		u = (uvsActInt *)u->next;
	}

	if (vangers::legacy::act_int_dispatcher()->curMatrix) {
#ifdef _ACI_LOGFILE_
		vangers::legacy::act_int_dispatcher()->logFile < "\r\n\r\nGamerItems :\r\n";
#endif
		p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
		while (p) {
			p->uvsDataPtr = NULL;
#ifdef _ACI_LOGFILE_
			vangers::legacy::act_int_dispatcher()->logFile < "\r\n" < p->ID_ptr;
#endif
			p = (invItem *)p->prev;
		}
		u = vangers::legacy::g_gamer();
		while (u) {
			p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
			while (p) {
				if (!p->uvsDataPtr && p->ID == u->type && p->MatrixX == u->pos_x &&
					p->MatrixY == u->pos_y) {
					p->uvsDataPtr = u;
					break;
				}
				p = (invItem *)p->prev;
			}
			u = (uvsActInt *)u->next;
		}
		p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
		while (p) {
			if (!p->uvsDataPtr)
				ErrH.Abort("aciInitShopItems failed...");
			p = (invItem *)p->prev;
		}
		vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr = vangers::legacy::g_gamer_mechos();
	}
	aciChangeList();
#ifdef _ACI_LOGFILE_
	vangers::legacy::act_int_dispatcher()->logFile.close();
#endif
}

void aciChangeLineID(void) {
	switch (vangers::legacy::ev_line_id()) {
	case CHANGE_2_MECHOS_MODE:
		vangers::legacy::ev_line_id() = MECHOS_MODE;
		break;
	case CHANGE_2_WEAPONS_MODE:
		vangers::legacy::ev_line_id() = WEAPONS_MODE;
		break;
	case CHANGE_2_ITEMS_MODE:
		vangers::legacy::ev_line_id() = ITEMS_MODE;
		break;
	case MECHOS_LIST_MODE:
		vangers::legacy::ev_line_id() = MECHOS_MODE;
		break;
	case ITEMS_LIST_MODE:
		vangers::legacy::ev_line_id() = ITEMS_MODE;
		break;
	case WEAPONS_LIST_MODE:
		vangers::legacy::ev_line_id() = WEAPONS_MODE;
		break;
	}
}

void aciBuyItem(void) {
	int cr;
	invItem *p, *p1;
	invMatrix *m, *m1;
	uvsActInt *u, *u1;
	listElem *el;

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM)) {
		if (vangers::legacy::shop_item()) {
			if (vangers::legacy::ev_line_id() == MECHOS_MODE || vangers::legacy::ev_line_id() == MECHOS_LIST_MODE) {
				m = (invMatrix *)vangers::legacy::shop_item();
				u = (uvsActInt *)m->uvsDataPtr;

				if (!u)
					ErrH.Abort("Bad shop item...");
				u->delink(vangers::legacy::g_mechos());
				u->next = NULL;
				u->prev = NULL;
				if (vangers::legacy::act_int_dispatcher()->curMatrix) {
					if (vangers::legacy::g_gamer_mechos()) {
						el = vangers::legacy::g_mechos();
						// std::cout<<"GGamerMechos -> link(el)"<<std::endl;
						vangers::legacy::g_gamer_mechos()->link(el);
						vangers::legacy::g_mechos() = (uvsActInt *)el;
					}

					m1 = vangers::legacy::act_int_dispatcher()->get_imatrix(vangers::legacy::act_int_dispatcher()->curMatrix->type);
					if (!m1->uvsDataPtr)
						m1->uvsDataPtr = vangers::legacy::g_gamer_mechos();

					vangers::legacy::shop_item() = (iListElement *)m1;
				} else {
					aciNextShopItem();
				}
				// std::cout<<"aciBuyItem GGamerMechos = u"<<std::endl;
				vangers::legacy::g_gamer_mechos() = u;

				cr = aciGetCurCredits();
				cr -= u->price;
				aciUpdateCurCredits(cr);
				ChangeEnergy = -1;
				ChangeArmor = -1;

				u1 = aciGetMechos(m->type);
				if (u1)
					m->uvsDataPtr = u1;
				else
					m->uvsDataPtr = NULL;

			} else {
				if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM)
					return;

				p = (invItem *)vangers::legacy::shop_item();
				p1 = vangers::legacy::act_int_dispatcher()->alloc_item();
				p->clone(p1);

				vangers::legacy::act_int_dispatcher()->curItem = p1;
				set_mouse_cursor(p1->frame, p1->ScreenSizeX, p1->ScreenSizeY);

				vangers::legacy::act_int_dispatcher()->flags |= AS_INV_MOVE_ITEM;

				el = (listElem *)vangers::legacy::g_gamer();
				u = (uvsActInt *)p->uvsDataPtr;
				if (!u)
					ErrH.Abort("Null uvsDataPtr...");
				u->delink(vangers::legacy::g_item());
				u->link(el);
				vangers::legacy::g_gamer() = (uvsActInt *)el;
				p1->uvsDataPtr = u;
				p1->flags |= INV_ITEM_NO_PAY;
				p1->flags |= INV_ITEM_NEW;

				u->pos_x = u->pos_y = -1;
				p1->MatrixX = p1->MatrixY = -1;

				if (vangers::legacy::act_int_dispatcher()->iscr_iP) {
					aciInitPricePanel(vangers::legacy::act_int_dispatcher()->iscr_iP, (iListElement *)p1, ITEMS_MODE, 1);
					vangers::legacy::act_int_dispatcher()->iscr_iP->set_redraw();
				}

				u1 = aciGetShopItem(u->type);
				if (u1 && !vangers::legacy::act_int_dispatcher()->curLocData->ExcludeItems[u1->type]) {
					p->uvsDataPtr = u1;
				} else {
					p->uvsDataPtr = NULL;
					aciNextShopItem();
				}
			}
		}
		aciInitAviID();
		if (vangers::legacy::ev_line_id() == MECHOS_LIST_MODE || vangers::legacy::ev_line_id() == ITEMS_LIST_MODE ||
			vangers::legacy::ev_line_id() == WEAPONS_LIST_MODE)
			aciBuildShopList();
	} else {
		aciSellMoveItem();
	}
}

void aciSellMoveItem(void) {
	int i, id, fl = 0, index, exclude = 1;
	invItem *p, *p1;
	invMatrix *m, *m1;
	uvsActInt *u, *pu;

	iListElement *prev_item = vangers::legacy::shop_item();

	int change_mode = 0, prev_mode = vangers::legacy::ev_line_id();

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM))
		return;

	p = vangers::legacy::act_int_dispatcher()->curItem;
	p1 = vangers::legacy::act_int_dispatcher()->get_iitem(p->ID);
	pu = (uvsActInt *)p->uvsDataPtr;

	if (!vangers::legacy::current_world_unable() && p->partData) {
		index = -1;
		m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
		while (m) {
			for (i = 0; i < 2; i++) {
				if (m->uvsDataPtr && m->type == p->partData->baseID[i])
					index = i;
			}
			m = (invMatrix *)m->prev;
		}
		if (index != -1)
			fl = 1;
	}
	if (!fl) {
		id = p->ID;
		if (p->flags & INV_ITEM_NO_PAY)
			exclude = 0;
		if (p->classID == AS_ITEM_CLASS && prev_mode != ITEMS_MODE &&
			prev_mode != ITEMS_LIST_MODE) {
			change_mode = CHANGE_2_ITEMS_MODE;
			if (vangers::legacy::ev_line_id() != ITEMS_MODE && vangers::legacy::ev_line_id() != ITEMS_LIST_MODE)
				vangers::legacy::ev_line_id() = change_mode;
		}
		if (p->classID == AS_WEAPON_CLASS && prev_mode != WEAPONS_MODE &&
			prev_mode != WEAPONS_LIST_MODE) {
			change_mode = CHANGE_2_WEAPONS_MODE;
			if (vangers::legacy::ev_line_id() != WEAPONS_MODE && vangers::legacy::ev_line_id() != WEAPONS_LIST_MODE)
				vangers::legacy::ev_line_id() = change_mode;
		}

		aciSell_Item(p);
		vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;

		if (!exclude || !vangers::legacy::act_int_dispatcher()->curLocData->ExcludeItems[id]) {
			vangers::legacy::shop_item() = p1;
		} else {
			aciRemoveUvsItem(pu);
			vangers::legacy::shop_item() = prev_item;
			switch (prev_mode) {
			case ITEMS_MODE:
			case ITEMS_LIST_MODE:
				change_mode = CHANGE_2_ITEMS_MODE;
				break;
			case WEAPONS_MODE:
			case WEAPONS_LIST_MODE:
				change_mode = CHANGE_2_WEAPONS_MODE;
				break;
			case MECHOS_MODE:
			case MECHOS_LIST_MODE:
				change_mode = CHANGE_2_MECHOS_MODE;
				break;
			}
			vangers::legacy::ev_line_id() = change_mode;
		}
	} else {
		m = vangers::legacy::act_int_dispatcher()->get_imatrix(p->partData->baseID[index]);
		m1 = vangers::legacy::act_int_dispatcher()->get_imatrix(p->partData->targetID[index]);
		if (!m || !m1)
			ErrH.Abort("Bad constructor mechos ID...");
		if (m1->uvsDataPtr)
			ErrH.Abort("Duplicate constructor mechos...");

		u = (uvsActInt *)m->uvsDataPtr;

		u->type = m1->type;
		m1->uvsDataPtr = u;

		m->uvsDataPtr = NULL;

		vangers::legacy::shop_item() = (iListElement *)m1;

		u = (uvsActInt *)p->uvsDataPtr;
		u->delink(vangers::legacy::g_gamer());
		delete u;

		p->uvsDataPtr = NULL;

		if (m1->flags & IM_NOT_COMPLETE) {
			SOUND_UNICUM_1();
		} else {
			SOUND_UNICUM_2();
		}

		vangers::legacy::ev_line_id() = CHANGE_2_MECHOS_MODE;
		vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;
	}

	aciInitAviID();
	restore_mouse_cursor();

	if (vangers::legacy::act_int_dispatcher()->iscr_iP) {
		vangers::legacy::act_int_dispatcher()->iscr_iP->free_list();
		vangers::legacy::act_int_dispatcher()->iscr_iP->set_redraw();
	}

	if (fl)
		vangers::legacy::ev_line_id() = CHANGE_2_MECHOS_MODE;

	aciInitShopAvi();
}

int uvs_aciKillItem(int id, int id1) {
	int ret = 0;
	uvsActInt *u;
	invItem *p, *p1, *it;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return ret;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	if (id1 != -1) {
		it = vangers::legacy::act_int_dispatcher()->get_iitem(id1);
	}

	while (p) {
		p1 = (invItem *)p->prev;
		if (p->ID == id) {
			if (id1 == -1) {
				vangers::legacy::act_int_dispatcher()->curMatrix->remove_item(p);
				vangers::legacy::act_int_dispatcher()->free_item(p);
			} else {
				it->clone(p);
				u = (uvsActInt *)p->uvsDataPtr;
				u->type = it->ID;
			}
			ret = 1;
		}
		p = p1;
	}
	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (vangers::legacy::act_int_dispatcher()->curItem->ID == id) {
			if (id1 == -1) {
				vangers::legacy::act_int_dispatcher()->free_item(vangers::legacy::act_int_dispatcher()->curItem);
				vangers::legacy::act_int_dispatcher()->curItem = NULL;
				vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;
				restore_mouse_cursor();
			} else {
				it->clone(vangers::legacy::act_int_dispatcher()->curItem);
				u = (uvsActInt *)vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr;
				u->type = it->ID;
				set_mouse_cursor(
					vangers::legacy::act_int_dispatcher()->curItem->frame,
					vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeX,
					vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeY
				);
			}
			ret = 1;
		}
	}
	vangers::legacy::act_int_dispatcher()->curMatrix->set_redraw();
	if ((vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) && GCharItem && GCharItem->type == id) {
		vangers::legacy::ml_dispatcher()->key_trap(AML_KEY, AML_KILL_ELEECH_CODE);
	}
	return ret;
}

int uvs_aciKillOneItem(int id, int x, int y) {
	int ret = 0;
	invItem *p, *p1;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return ret;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	while (p) {
		p1 = (invItem *)p->prev;
		if (p->ID == id && p->MatrixX == x && p->MatrixY == y) {
			vangers::legacy::act_int_dispatcher()->curMatrix->remove_item(p);
			vangers::legacy::act_int_dispatcher()->free_item(p);
			return 1;
		}
		p = p1;
	}
	return 0;
}

void uvs_aciChangeItem(int id_from, int id_to) {
	invItem *p, *p1, *it;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
		it = vangers::legacy::act_int_dispatcher()->get_item(id_to);
	else
		it = vangers::legacy::act_int_dispatcher()->get_iitem(id_to);

	while (p) {
		p1 = (invItem *)p->prev;
		if (p->ID == id_from) {
			it->clone(p);
		}
		p = p1;
	}
	vangers::legacy::act_int_dispatcher()->curMatrix->set_redraw();

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (vangers::legacy::act_int_dispatcher()->curItem->ID == id_from) {
			it->clone(vangers::legacy::act_int_dispatcher()->curItem);
			set_mouse_cursor(
				vangers::legacy::act_int_dispatcher()->curItem->frame,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeX,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeY
			);
		}
	}

	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
		if (!vangers::legacy::act_int_dispatcher()->secondMatrix)
			return;
		p = (invItem *)vangers::legacy::act_int_dispatcher()->secondMatrix->items->last;
		while (p) {
			p1 = (invItem *)p->prev;
			if (p->ID == id_from) {
				it->clone(p);
			}
			p = p1;
		}
		vangers::legacy::act_int_dispatcher()->secondMatrix->set_redraw();
	}
}

void uvs_aciChangeOneItem(int id_from, int id_to, int x, int y) {
	invItem *p, *p1, *it;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
		it = vangers::legacy::act_int_dispatcher()->get_item(id_to);
	else
		it = vangers::legacy::act_int_dispatcher()->get_iitem(id_to);

	while (p) {
		p1 = (invItem *)p->prev;
		if (p->ID == id_from && p->MatrixX == x && p->MatrixY == y) {
			it->clone(p);
			//			  if(p -> uvsDataPtr) ((uvsActInt*)p -> uvsDataPtr) -> type = id_to;
			return;
		}
		p = p1;
	}
	vangers::legacy::act_int_dispatcher()->curMatrix->set_redraw();

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (vangers::legacy::act_int_dispatcher()->curItem->ID == id_from && vangers::legacy::act_int_dispatcher()->curItem->MatrixX == x &&
			vangers::legacy::act_int_dispatcher()->curItem->MatrixY == y) {
			it->clone(vangers::legacy::act_int_dispatcher()->curItem);
			set_mouse_cursor(
				vangers::legacy::act_int_dispatcher()->curItem->frame,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeX,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeY
			);
			return;
		}
	}

	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
		if (!vangers::legacy::act_int_dispatcher()->secondMatrix)
			return;
		p = (invItem *)vangers::legacy::act_int_dispatcher()->secondMatrix->items->last;
		while (p) {
			p1 = (invItem *)p->prev;
			if (p->ID == id_from && p->MatrixX == x && p->MatrixY == y) {
				it->clone(p);
			}
			p = p1;
		}
		vangers::legacy::act_int_dispatcher()->secondMatrix->set_redraw();
	}
}

void uvs_aciChangeOneItem(int id_from, int id_to, uvsActInt *ptr) {
	invItem *p, *p1, *it;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	it = vangers::legacy::act_int_dispatcher()->get_iitem(id_to);

	while (p) {
		p1 = (invItem *)p->prev;
		if (p->ID == id_from && p->uvsDataPtr == ptr) {
			it->clone(p);
			return;
		}
		p = p1;
	}
	vangers::legacy::act_int_dispatcher()->curMatrix->set_redraw();

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (vangers::legacy::act_int_dispatcher()->curItem->ID == id_from && vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr == ptr) {
			it->clone(vangers::legacy::act_int_dispatcher()->curItem);
			set_mouse_cursor(
				vangers::legacy::act_int_dispatcher()->curItem->frame,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeX,
				vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeY
			);
			return;
		}
	}
	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
		if (!vangers::legacy::act_int_dispatcher()->secondMatrix)
			return;
		p = (invItem *)vangers::legacy::act_int_dispatcher()->secondMatrix->items->last;
		while (p) {
			p1 = (invItem *)p->prev;
			if (p->ID == id_from && p->uvsDataPtr == ptr) {
				it->clone(p);
			}
			p = p1;
		}
		vangers::legacy::act_int_dispatcher()->secondMatrix->set_redraw();
	}
}

void aciChangeItem(actintItemData *p) {
	invItem *p1, *it;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
		it = vangers::legacy::act_int_dispatcher()->get_item(p->type);
	else
		it = vangers::legacy::act_int_dispatcher()->get_iitem(p->type);

	p1 = vangers::legacy::act_int_dispatcher()->resolve_item_owner(p);
	if (!p1)
		return;
	it->clone(p1);

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) && vangers::legacy::act_int_dispatcher()->curMode == AS_INV_MODE)
		vangers::legacy::act_int_dispatcher()->curMatrix->set_redraw();
}

void aciInitShopList(void) {
	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_LIST_MODE:
		vangers::legacy::ev_line_id() = MECHOS_MODE;
		aciCloseShopMenu();
		break;
	case ITEMS_LIST_MODE:
		vangers::legacy::ev_line_id() = ITEMS_MODE;
		aciCloseShopMenu();
		break;
	case WEAPONS_LIST_MODE:
		vangers::legacy::ev_line_id() = WEAPONS_MODE;
		aciCloseShopMenu();
		break;
	case MECHOS_MODE:
	case ITEMS_MODE:
	case WEAPONS_MODE:
		aciBuildShopList();
		break;
	}
}

void aciCloseShopMenu(void) {
	fncMenu *mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (mn)
		mn->flags &= ~FM_ACTIVE;
}

void aciShopMenuUp(void) {
	fncMenu *mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (mn && mn->flags & FM_ACTIVE)
		mn->step_up();
}

void aciShopMenuDown(void) {
	fncMenu *mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (mn && mn->flags & FM_ACTIVE)
		mn->step_down();
}

void aciBuildShopList(void) {
	int i;

	invItem *p;
	fncMenu *mn;
	invMatrix *m;
	fncMenuItem *itm;

	if (!vangers::legacy::shop_item())
		return;

	mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (!mn)
		return;

	vangers::legacy::act_int_dispatcher()->clear_menu(mn);

#ifdef VANGERS_SCRIPTING
	std::vector<uvsLiveShopListEntry> live_entries;
	auto build_live_list = [&](const char *mode) -> bool {
		std::vector<uvsLiveShopListRow> live_rows;
		if (!uvsLiveShopListRows(mode, live_entries, &live_rows))
			return false;
		for (const uvsLiveShopListRow &row : live_rows) {
			const std::string encoded = vangers::settings::utf8_to_cp866(row.name);
			itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
			itm->init_name(encoded.c_str());
			itm->fnc_code = row.code;
			itm->init();
			mn->add_item(itm);
		}
		return true;
	};
#endif

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
		m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->first;
#ifdef VANGERS_SCRIPTING
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_matrixList->Size; i++) {
			uvsLiveShopListEntry entry;
			entry.has_data = m->uvsDataPtr != nullptr;
			entry.has_name = m->mech_name != nullptr;
			entry.class_id = 0;
			if (entry.has_name)
				entry.name = vangers::settings::cp866_to_utf8(m->mech_name);
			entry.code = m->type;
			live_entries.push_back(std::move(entry));
			m = (invMatrix *)m->next;
		}
		if (build_live_list("mech")) {
			mn->curFunction = ((invMatrix *)vangers::legacy::shop_item())->type;
			vangers::legacy::ev_line_id() = MECHOS_LIST_MODE;
			break;
		}
		m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->first;
#endif
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_matrixList->Size; i++) {
			if (m->uvsDataPtr) {
				if (m->mech_name) {
					itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
					itm->init_name(m->mech_name);
					itm->fnc_code = m->type;
					itm->init();
					mn->add_item(itm);
				}
			}
			m = (invMatrix *)m->next;
		}
		mn->curFunction = ((invMatrix *)vangers::legacy::shop_item())->type;
		vangers::legacy::ev_line_id() = MECHOS_LIST_MODE;
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
		p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
#ifdef VANGERS_SCRIPTING
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_itemList->Size; i++) {
			uvsLiveShopListEntry entry;
			entry.has_data = p->uvsDataPtr != nullptr;
			entry.has_name = !p->ID_ptr.empty();
			entry.class_id = p->classID;
			if (entry.has_name)
				entry.name = vangers::settings::cp866_to_utf8(p->ID_ptr.c_str());
			entry.code = p->ID;
			live_entries.push_back(std::move(entry));
			p = (invItem *)p->next;
		}
		if (build_live_list("item")) {
			mn->curFunction = ((invItem *)vangers::legacy::shop_item())->ID;
			vangers::legacy::ev_line_id() = ITEMS_LIST_MODE;
			break;
		}
		p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
#endif
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_itemList->Size; i++) {
			if (p->uvsDataPtr && p->classID == AS_ITEM_CLASS) {
				if (p->ID_ptr.size()) {
					itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
					itm->init_name(p->ID_ptr.c_str());
					itm->fnc_code = p->ID;
					itm->init();
					mn->add_item(itm);
				}
			}
			p = (invItem *)p->next;
		}
		mn->curFunction = ((invItem *)vangers::legacy::shop_item())->ID;
		vangers::legacy::ev_line_id() = ITEMS_LIST_MODE;
		break;
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
		p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
#ifdef VANGERS_SCRIPTING
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_itemList->Size; i++) {
			uvsLiveShopListEntry entry;
			entry.has_data = p->uvsDataPtr != nullptr;
			entry.has_name = !p->ID_ptr.empty();
			entry.class_id = p->classID;
			if (entry.has_name)
				entry.name = vangers::settings::cp866_to_utf8(p->ID_ptr.c_str());
			entry.code = p->ID;
			live_entries.push_back(std::move(entry));
			p = (invItem *)p->next;
		}
		if (build_live_list("weapon")) {
			mn->curFunction = ((invItem *)vangers::legacy::shop_item())->ID;
			vangers::legacy::ev_line_id() = WEAPONS_LIST_MODE;
			break;
		}
		p = (invItem *)vangers::legacy::act_int_dispatcher()->i_itemList->first;
#endif
		for (i = 0; i < vangers::legacy::act_int_dispatcher()->i_itemList->Size; i++) {
			if (p->uvsDataPtr && p->classID == AS_WEAPON_CLASS) {
				if (p->ID_ptr.size()) {
					itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
					itm->init_name(p->ID_ptr.c_str());
					itm->fnc_code = p->ID;
					itm->init();
					mn->add_item(itm);
				}
			}
			p = (invItem *)p->next;
		}
		mn->curFunction = ((invItem *)vangers::legacy::shop_item())->ID;
		vangers::legacy::ev_line_id() = WEAPONS_LIST_MODE;
		break;
	}
	mn->set_redraw();
	mn->flags |= FM_ACTIVE;

	mn->init_objects();

	mn->curItem = mn->get_fnc_item(mn->curFunction);
	if (!mn->curItem)
		ErrH.Abort("Bad shop menu list...");
	if (mn->VItems < mn->items->Size)
		mn->firstItem = mn->curItem;
	else
		mn->firstItem = (fncMenuItem *)mn->items->first;
}

void aciChooseShopItem(void) {
	int x, y, id;

	invItem *p;
	invMatrix *m;

	fncMenu *mn;
	fncMenuItem *itm;

	mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);
	if (!mn)
		return;

	itm = mn->curItem;

	x = vangers::legacy::mouse_x();
	y = vangers::legacy::mouse_y();

	if (!mn->check_xy(x, y))
		return;

	if (mn->change(x, y)) {
		switch (vangers::legacy::ev_line_id()) {
		case MECHOS_LIST_MODE:
			m = vangers::legacy::act_int_dispatcher()->get_imatrix(mn->curFunction);
			vangers::legacy::shop_item() = (iListElement *)m;
			aciInitAviID();
			aciInitShopAvi();
			mn->flags &= ~FM_ACTIVE;
			break;
		case ITEMS_LIST_MODE:
			p = vangers::legacy::act_int_dispatcher()->get_iitem(mn->curFunction);
			vangers::legacy::shop_item() = (iListElement *)p;
			aciInitAviID();
			aciInitShopAvi();
			mn->flags &= ~FM_ACTIVE;
			break;
		case WEAPONS_LIST_MODE:
			p = vangers::legacy::act_int_dispatcher()->get_iitem(mn->curFunction);
			vangers::legacy::shop_item() = (iListElement *)p;
			aciInitAviID();
			aciInitShopAvi();
			mn->flags &= ~FM_ACTIVE;
			break;
		}
	} else {
		if (vangers::legacy::ev_line_id() == MECHOS_LIST_MODE || vangers::legacy::ev_line_id() == MECHOS_MODE) {
			id = ((invMatrix *)vangers::legacy::shop_item())->type;
			if (id != mn->curFunction) {
				aciSetShopItem(mn->curFunction);
				vangers::legacy::iscreen_dispatcher()->end_event();
			}
		} else {
			id = ((invItem *)vangers::legacy::shop_item())->ID;
			if (id != mn->curFunction) {
				aciSetShopItem(mn->curFunction);
				vangers::legacy::iscreen_dispatcher()->end_event();
			}
		}
		aciInitAviID();
		aciInitShopAvi();
		if (itm == mn->curItem)
			mn->flags &= ~FM_ACTIVE;
	}
}

#ifdef _ACI_CHECK_DIALOGS_
int aciBadPhraseFlag = 0;
#endif

// TODO need fast malloc and need rewrite!
void aciInitPanel(InfoPanel *p, unsigned char *str) {
	int i = 0, quit_log = 0, sz = strlen((char *)str), str_len, len, col;
	unsigned char *dest_str, *ptr, *tmp_ptr;

	dest_str = new unsigned char[sz + 1];
	ptr = new unsigned char[sz + 1];
	tmp_ptr = ptr;

	str_len = sz;
	strcpy((char *)ptr, (char *)str);
	col = (vangers::legacy::cur_color_scheme()[FM_SELECT_BORDER_COL] << 8) | vangers::legacy::cur_color_scheme()[FM_SELECT_BORDER_COL];

	while (!quit_log) {
		strcpy((char *)dest_str, (char *)tmp_ptr);

		if (p->flags & IP_RANGE_FONT)
			len = aStrLen32(dest_str, ACI_PHRASE_FONT, p->hSpace);
		else
			len = aStrLen(dest_str, ACI_PHRASE_FONT, p->hSpace);
		if (len < p->SizeX) {
			if (p->items->Size >= p->MaxStr) {
				std::cout << "Dialog phrase too long..." << std::endl;
				quit_log = 1;
			} else {
				p->add_item((char *)dest_str, -1, col);
				sz -= strlen((char *)dest_str);
				strcpy((char *)ptr, (char *)str);
				if (sz <= 0) {
					quit_log = 1;
				} else {
					tmp_ptr = ptr + (str_len - sz);
				}
			}
		} else {
			i = sz;
			while (dest_str[i] != ' ') {
				i--;
				if (i <= 0) {
					quit_log = 1;
					break;
				}
			}
			if (!quit_log)
				tmp_ptr[i] = 0;
		}
	}

	delete[] dest_str;
	delete[] ptr;
}

void aciStartSpeech(void) {
	aciML_EventSeq *seq;
	int i, unlock_id, prepare2_id, prepare_id, speech_id, end_id, end2_id, lock_id, speech_sz,
		dropLev = 0;

	InfoPanel *p = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (!p)
		return;

	aciSpeechMode = dgMood;

#ifdef _ACI_ESCAVE_DEBUG_
	if (aci_dgMoodNext != -1) {
		aciSpeechMode = aci_dgMoodNext;
		aci_dgMoodNext = -1;
	}
#endif
	unlock_id = AML_UNLOCK0_SEQ + aciSpeechMode;
	prepare2_id = AML_PREPARE0_SEQ2 + aciSpeechMode;
	prepare_id = AML_PREPARE0_SEQ + aciSpeechMode;
	speech_id = AML_SPEECH0_SEQ + aciSpeechMode;
	end_id = AML_END0_SEQ + aciSpeechMode;
	end2_id = AML_END0_SEQ2 + aciSpeechMode;
	lock_id = AML_LOCK0_SEQ + aciSpeechMode;

	speech_sz = p->items->Size;

	aciSpeechSeq->size = 0;

	for (i = 0; i < AML_MAX_DROP_EVENT; i++)
		aciSpeechSeq->dropLevel[i] = -1;

	if (aciSpeechBegLocked || !aciSpeechStarted) {
		seq = vangers::legacy::ml_dispatcher()->getEventSeq(unlock_id);
		if (seq) {
			aciSpeechSeq->mergeSeq(seq);
			aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
			dropLev++;
		}
		aciSpeechStarted = 1;
	}
	seq = vangers::legacy::ml_dispatcher()->getEventSeq(prepare2_id);
	if (seq) {
		aciSpeechSeq->mergeSeq(seq);
		aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
		dropLev++;
	}
	seq = vangers::legacy::ml_dispatcher()->getEventSeq(prepare_id);
	if (seq) {
		aciSpeechSeq->mergeSeq(seq);
		aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
		dropLev++;
	}
	seq = vangers::legacy::ml_dispatcher()->getEventSeq(speech_id);
	if (seq) {
		for (i = 0; i < speech_sz; i++)
			aciSpeechSeq->mergeSeq(seq);
	}

	seq = vangers::legacy::ml_dispatcher()->getEventSeq(end_id);
	if (seq) {
		aciSpeechSeq->mergeSeq(seq);
		aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
		dropLev++;
	}
	seq = vangers::legacy::ml_dispatcher()->getEventSeq(end2_id);
	if (seq) {
		aciSpeechSeq->mergeSeq(seq);
		aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
		dropLev++;
	}
	if (aciSpeechEndLocked) {
		seq = vangers::legacy::ml_dispatcher()->getEventSeq(lock_id);
		if (seq) {
			aciSpeechSeq->mergeSeq(seq);
			aciSpeechSeq->dropLevel[dropLev] = seq->dropLevel[0];
			dropLev++;
		}
	}

	aciSpeechSeq->ChannelID = vangers::legacy::ml_dispatcher()->curDataSet->SpeechChannel;
	vangers::legacy::ml_dispatcher()->SeqList[0]->putSeq(aciSpeechSeq);

	aciSpeechBegLocked = aciSpeechEndLocked;
}

void aciNextPhrase(void) {
	unsigned char *str;
	iScreenObject *obj;
	InfoPanel *p = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (!p || !p->iScreenOwner)
		return;

	if (dgD->isEnd() && !aciEscaveEntryInput) {
		return;
	}

	if (aciEscaveDead) {
		aciClearQuestMenu();
		obj = (iScreenObject *)p->iScreenOwner->owner;
		p->free_list();

		str = (unsigned char *)dgD->getQdead();
		if (str)
			aciInitPanel(p, str);
		p->set_redraw();
		return;
	}

	if (!aciSpeechStarted && dgD->isEnd())
		aciSpeechEndLocked = aciSpeechBegLocked = aciEndSpeech = 1;

	aciClearQuestMenu();
	obj = (iScreenObject *)p->iScreenOwner->owner;

	p->free_list();

	str = (unsigned char *)dgD->getNextPhrase();

	if (aciEndSpeech) {
		if (!dgD->isEnd()) {
			aciEndSpeech = 0;
		} else {
			p->set_redraw();
			return;
		}
	}

	if (str)
		aciInitPanel(p, str);

	aciSpeechEndLocked = dgD->isEnd();

	if (str && !aciEscaveEmpty)
		aciStartSpeech();
	p->set_redraw();
}

int aciCheckCredits(void) {
	invItem *p;
	invMatrix *m;
	uvsActInt *u;

	int cr = aciGetCurCredits();

	if (vangers::legacy::ev_line_id() == MECHOS_MODE || vangers::legacy::ev_line_id() == MECHOS_LIST_MODE) {
		m = (invMatrix *)vangers::legacy::shop_item();
		u = (uvsActInt *)m->uvsDataPtr;

		if (m->flags & IM_NOT_COMPLETE)
			return 0;
	}

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (vangers::legacy::ev_line_id() == MECHOS_MODE || vangers::legacy::ev_line_id() == MECHOS_LIST_MODE)
			return 0;
		if (vangers::legacy::act_int_dispatcher()->curItem->partData)
			return 1;
		if (!((uvsActInt *)vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr)->sell_price)
			return 0;
		return 1;
	}

	if (vangers::legacy::ev_line_id() == EMPTY_MODE)
		return 0;

	if (vangers::legacy::ev_line_id() == MECHOS_MODE || vangers::legacy::ev_line_id() == MECHOS_LIST_MODE) {
		if (u->price > cr + aciGetCurMatrixPrice())
			return 0;
	} else {
		p = (invItem *)vangers::legacy::shop_item();
		u = (uvsActInt *)p->uvsDataPtr;
		if (u->price > cr)
			return 0;
	}
	return 1;
}

int aciCheckItemCredits(void) {
	int cr = aciGetCurCredits();
	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		if (((uvsActInt *)vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr)->price > cr)
			return 0;
		return 1;
	}
	return 0;
}

char *aciGetPrice(iListElement *p, int mode, int sell_mode) {
	char *ptr;
	invItem *it;
	invMatrix *m;
	uvsActInt *u;

	if (mode == MECHOS_MODE) {
		m = (invMatrix *)p;
		u = (uvsActInt *)m->uvsDataPtr;
	} else {
		it = (invItem *)p;
		u = (uvsActInt *)it->uvsDataPtr;
	}

	aciXConv->init();

	if (!u) {
		*aciXConv < aciSTR_UNDEFINED_PRICE;
		return aciXConv->address();
	}

	*aciXConv < aciSTR_PRICE;

	if (sell_mode)
		*aciXConv <= u->sell_price < " $";
	else
		*aciXConv <= u->price < " $";
	ptr = aciXConv->address();

	return ptr;
}

void aciInitCurMatrixPtr(void) {
	vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr = vangers::legacy::g_gamer_mechos();
}

int aciGetCurMatrixPrice(void) {
	int price = 0;

	//	  invItem* p;
	uvsActInt *u;

	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return 0;
	u = (uvsActInt *)vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr;
	if (!u)
		ErrH.Abort("Bad CurMatrix...");
	price += u->sell_price;
	/*
		p = (invItem*)aScrDisp -> curMatrix -> items -> last;
		while(p){
			u = (uvsActInt*)p -> uvsDataPtr;
			if(!u) ErrH.Abort("Bad CurMatrix item...");
			price += u -> price;
			p = (invItem*)p -> prev;
		}
	*/
	return price;
}

void aciBuildQuestList(void) {
	char *p;
	if (!vangers::legacy::act_int_dispatcher()->qMenu)
		return;

	if (aciEscaveDead || aciEscaveEmpty)
		return;

	fncMenuItem *itm;
	fncMenu *m;

	p = dgD->findQfirst();
	if (!p)
		return;

	bool has_prefix = false, has_postfix = false;
	std::string prefix_text, postfix_text;
	std::vector<std::string> answers;

	p = dgD->getQprefix();
	if (p) {
		has_prefix = true;
		prefix_text = p;
	}

	p = dgD->findQfirst();
	while (p) {
		answers.push_back(p);
		p = dgD->findQnext();
	}

	p = dgD->getQpostfix();
	if (p) {
		has_postfix = true;
		postfix_text = p;
	}

	vangers::legacy::act_int_dispatcher()->qMenu->finit();
	vangers::legacy::act_int_dispatcher()->qMenu->init();

#ifdef VANGERS_SCRIPTING
	std::vector<uvsLiveDialogMenuRow> live_rows;
	if (uvsLiveDialogMenuRows(
			has_prefix, prefix_text, answers, has_postfix, postfix_text, &live_rows
		)) {
		int current_kind = -1;
		m = nullptr;
		for (const uvsLiveDialogMenuRow &row : live_rows) {
			if (row.kind != current_kind) {
				if (m != nullptr)
					vangers::legacy::act_int_dispatcher()->qMenu->add(m, current_kind == 1 ? 1 : 0);
				m = new fncMenu;
				m->flags |= FM_RANGE_FONT;
				current_kind = row.kind;
			}
			// The dialog engine already supplies its answer strings in the
			// legacy CP866 encoding; converting them as if they were UTF-8
			// turns Russian answers into question marks.
			itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
			itm->init_name(row.text.c_str());
			itm->fnc_code = row.code;
			itm->font = ACI_PHRASE_FONT;
			itm->space = 1;
			itm->init();
			m->add_item(itm);
		}
		if (m != nullptr)
			vangers::legacy::act_int_dispatcher()->qMenu->add(m, current_kind == 1 ? 1 : 0);
		vangers::legacy::act_int_dispatcher()->qMenu->init_redraw();
		vangers::legacy::act_int_dispatcher()->qMenu->build();
		vangers::legacy::act_int_dispatcher()->qMenu->set_redraw();
		return;
	}
#endif

	auto add_group = [&](int kind, const std::vector<std::string> &texts) {
		if (texts.empty())
			return;
		m = new fncMenu;
		m->flags |= FM_RANGE_FONT;
		for (std::size_t index = 0; index < texts.size(); ++index) {
			itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
			itm->init_name(texts[index].c_str());
			itm->fnc_code = kind == 1 ? static_cast<int>(index) : 0;
			itm->font = ACI_PHRASE_FONT;
			itm->space = 1;
			itm->init();
			m->add_item(itm);
		}
		vangers::legacy::act_int_dispatcher()->qMenu->add(m, kind == 1 ? 1 : 0);
	};
	if (has_prefix)
		add_group(0, {prefix_text});
	if (!answers.empty())
		add_group(1, answers);
	if (has_postfix)
		add_group(2, {postfix_text});

	vangers::legacy::act_int_dispatcher()->qMenu->init_redraw();
	vangers::legacy::act_int_dispatcher()->qMenu->build();
	vangers::legacy::act_int_dispatcher()->qMenu->set_redraw();
}

void aciShowBlockPhrase(void) {
	char *str;
	InfoPanel *p = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (!p)
		return;

	str = dgD->getQblock();

	if (str) {
		p->free_list();
		aciInitPanel(p, (unsigned char *)str);
		p->set_redraw();
		SetDialogPanelVisible(ACI_ANSWER_PANEL, true);
	}
}

void aciAskQuestion(void) {
	char *str, *subj;
	fncMenuSet *m = vangers::legacy::act_int_dispatcher()->qMenu;
	InfoPanel *p = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (!p || !m)
		return;

	if (aciEscaveDead || aciEscaveEmpty)
		return;

	if (!(m->flags & FMC_DATA_INIT)) {
		str = dgD->getQempty();
	} else {
		subj = m->get();
		str = dgD->getAnswer(subj);
	}

	if (str) {
		p->free_list();
		aciInitPanel(p, (unsigned char *)str);
		p->set_redraw();
		SetDialogPanelVisible(ACI_ANSWER_PANEL, true);
	}
	aciStartSpeech();
}

void aciEscaveKickOut(void) {
	char *str;
	InfoPanel *p = vangers::legacy::act_int_dispatcher()->get_info_panel(ACI_ANSWER_PANEL);
	if (!p)
		return;

	str = dgD->getQout();

	if (str) {
		p->free_list();
		aciInitPanel(p, (unsigned char *)str);
		p->set_redraw();
	}
	aciStartSpeech();
}

int aciCheckItemPickUp(actintItemData *p) {
	invItem *itm = vangers::legacy::act_int_dispatcher()->get_item(p->type);
	if ((itm->classID == AS_ITEM_CLASS && vangers::legacy::pickup_items()) ||
		(itm->classID == AS_WEAPON_CLASS && vangers::legacy::pickup_devices()))
		return 1;
	return 0;
}

void aciSet_aMouse(void) {
	MouseSizeX = aMouseSizeX;
	MouseSizeY = aMouseSizeY;
	MouseSize = aMouseSize;
	MouseFrames = aMouseFrames;
}

void aciSet_iMouse(void) {
	MouseSizeX = vangers::legacy::mouse_size_x();
	MouseSizeY = vangers::legacy::mouse_size_y();
	MouseSize = vangers::legacy::mouse_size();
	MouseFrames = vangers::legacy::mouse_frames();
}

void aciClearQuestMenu(void) {
	fncMenuSet *m;
	m = vangers::legacy::act_int_dispatcher()->qMenu;

	if (m && m->flags & FMC_DATA_INIT) {
		m->finit();
		m->redraw();
		m->redraw_owner();
	}
}

void aciOfferEleech(void) {
	int w_id = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->curLocData->WorldID]->uvsID;
	aciML_SendEvent(AML_KEY_TRAP, AML_KEY, AML_ELEECH_CODE);
	WaitGameInTown(w_id);
}

void aciWaitNextPeriod(void) {
	int w_id = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->curLocData->WorldID]->uvsID;
	WaitGameInTown(w_id);
}

void aciOfferWeezyk(void) {
	aciML_SendEvent(AML_KEY_TRAP, AML_KEY, AML_ELEECH_CODE);
}

void aciGetEleech(void) {
	listElem *el;
	uvsActInt *u;
	invItem *p, *p1;
	if (!GCharItem)
		return;
	u = GCharItem;

	p = vangers::legacy::act_int_dispatcher()->get_iitem(u->type);
	p1 = vangers::legacy::act_int_dispatcher()->alloc_item();
	p->clone(p1);

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;
		aciSell_Item(vangers::legacy::act_int_dispatcher()->curItem);
		vangers::legacy::act_int_dispatcher()->curItem = NULL;
	}

	vangers::legacy::act_int_dispatcher()->flags |= AS_INV_MOVE_ITEM;
	vangers::legacy::act_int_dispatcher()->curItem = p1;
	set_mouse_cursor(p1->frame, p1->ScreenSizeX, p1->ScreenSizeY);

	el = (listElem *)vangers::legacy::g_gamer();
	u->link(el);
	vangers::legacy::g_gamer() = (uvsActInt *)el;
	p1->uvsDataPtr = u;

	GCharItem = NULL;
}

char *aciGetItemLoad(invItem *p, int mode) {
	char *ptr;
	aciXConv->init();

	if (p->pTemplate) {
		switch (mode) {
		case 0:
			if (p->flags & INV_ITEM_SHOW_ESCAVE) {
				if (p->item_ptr)
					sprintf(
						aciXConv->address(), p->pTemplate, aciGetItemEscave(p->item_ptr->data1)
					);
			} else {
				if (p->item_ptr)
					sprintf(aciXConv->address(), p->pTemplate, p->item_ptr->data1);
			}
			break;
		case 1:
			if (p->flags & INV_ITEM_SHOW_ESCAVE) {
				if (p->uvsDataPtr)
					sprintf(
						aciXConv->address(),
						p->pTemplate,
						aciGetItemEscave(((uvsActInt *)p->uvsDataPtr)->param2)
					);
			} else {
				if (p->uvsDataPtr)
					sprintf(
						aciXConv->address(), p->pTemplate, ((uvsActInt *)p->uvsDataPtr)->param2
					);
			}
			break;
		}
	}
	ptr = aciXConv->address();

	return ptr;
}

void aciAddTeleportMenuItem(int id, int fnc_id) {
	const char *ptr;
	fncMenu *mn;
	fncMenuItem *itm;
	invMatrix *m;

	mn = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TELEPORT_MENU);
	if (!mn)
		return;

	if (id == -1) {
		if (lang() == RUSSIAN) {
			if (strcmp(vangers::legacy::cur_location_name(), (char *)eCmpPodish) == 0)
				ptr = rCmpPodish;
			else if (strcmp(vangers::legacy::cur_location_name(), (char *)eCmpVigBoo) == 0)
				ptr = rCmpVigBoo;
			else if (strcmp(vangers::legacy::cur_location_name(), (char *)eCmpZeePa) == 0)
				ptr = rCmpZeePa;
		} else
			ptr = vangers::legacy::cur_location_name();
	} else {
		m = vangers::legacy::act_int_dispatcher()->get_matrix(id);
		ptr = m->mech_name;
	}

	itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
	itm->init_name(ptr);
	itm->font = FMENU_TARGETS_FONT;
	itm->space = FMENU_TARGETS_SPACE;
	itm->fnc_code = fnc_id;
	itm->flags |= FM_RANGE_FONT;
	itm->init();
	mn->add_item(itm);
	mn->init_objects();

	if (mn->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		mn->set_redraw();
}

void aciDeleteTeleportMenuItem(int fnc_id) {
	fncMenu *m = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TELEPORT_MENU);
	if (!m)
		return;

	m->deactivate_item(fnc_id);

	if (m->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		m->set_redraw();
}

void aciAdd2Targets(char *p) {
	char *ptr;

	fncMenu *mn;
	fncMenuItem *itm;

	mn = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TARGETS_MENU);
	if (!mn)
		return;

	itm = vangers::legacy::act_int_dispatcher()->alloc_menu_item();
	itm->init_name(p);
	itm->font = FMENU_TARGETS_FONT;
	itm->space = FMENU_TARGETS_SPACE;
	itm->fnc_code = FMENU_OFF;
	itm->init();
	mn->add_item(itm);

	// rebuild...
	ptr = GetCompasTarget();

	if (ptr)
		mn->curItem = mn->get_obj(ptr);
	else
		mn->curItem = mn->get_obj(aciSTR_OFF);

	mn->firstItem = mn->curItem;
	mn->init_objects();

	if (mn->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		mn->set_redraw();
}

void aciRefreshTargetsMenu(void) {
	char *ptr;
	fncMenu *mn;

	mn = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TARGETS_MENU);
	if (!mn)
		return;

	ptr = GetCompasTarget();

	if (ptr)
		mn->curItem = mn->get_obj(ptr);
	else
		mn->curItem = mn->get_obj(aciSTR_OFF);

	mn->init_objects();

	if (mn->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		mn->set_redraw();
}

void aciDeleteFromTargets(char *p) {
	char *ptr;
	fncMenu *mn;
	fncMenuItem *itm;

	mn = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TARGETS_MENU);
	if (!mn)
		return;

	itm = mn->get_obj(p);

	if (itm == mn->curItem)
		SelectCompasTarget(NULL);

	if (itm) {
		mn->delete_obj(itm);
		vangers::legacy::act_int_dispatcher()->free_menu_item(itm);
	}

	// rebuild...
	ptr = GetCompasTarget();

	if (ptr)
		mn->curItem = mn->get_obj(ptr);
	else
		mn->curItem = mn->get_obj(aciSTR_OFF);

	mn->firstItem = mn->curItem;
	mn->init_objects();

	if (mn->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		mn->set_redraw();
}

void aciChangeAviIndex(void) {
	switch (aciCurAviIndex) {
	case ACI_PICTURE_AVI_ENG:
		aciCurAviIndex = (lang() == RUSSIAN) ? ACI_TEXT_AVI_RUS : ACI_TEXT_AVI_ENG;
		break;
	case ACI_TEXT_AVI_RUS:
	case ACI_TEXT_AVI_ENG:
		aciCurAviIndex = ACI_PICTURE_AVI_ENG;
		break;
	}
	aciInitAviID();
}

void aciShowCamerasMenu(int x, int y, int sx, int sy) {
	aciBitmapMenu *p = vangers::legacy::act_int_dispatcher()->get_bmenu(BMENU_CAMERAS_MENU);
	if (!p)
		return;

	if (p->activeCount) {
		p->curCount--;
		if (p->curCount <= 0) {
			p->go2upmenu();
			return;
		}
	}
	p->redraw(x, y, sx, sy);
}

void aciHandleCameraEvent(int code, int data) {
	aciBitmapMenu *m;
	aciBitmapMenuItem *p;
	switch (code) {
	case BMENU_ITEM_ROT:
		vangers::legacy::camera().rotate_enable = data;
		vangers::legacy::screen_options()[iCAMERA_TURN]->SetValueINT(data);
		if (RAM16 && data) {
			vangers::legacy::camera().moving_xy_enable = vangers::legacy::camera().moving_z_enable = 0;
			vangers::legacy::camera().slope_enable = 0;
		}
		break;
	case BMENU_ITEM_ZOOM:
		vangers::legacy::camera().moving_xy_enable = vangers::legacy::camera().moving_z_enable = data;
		vangers::legacy::screen_options()[iCAMERA_SCALE]->SetValueINT(data);
		if (RAM16 && data) {
			vangers::legacy::camera().rotate_enable = 0;
			vangers::legacy::camera().slope_enable = 0;
		}
		break;
	case BMENU_ITEM_PERSP:
		vangers::legacy::camera().slope_enable = data;
		vangers::legacy::screen_options()[iCAMERA_SLOPE]->SetValueINT(data);
		if (RAM16 && data) {
			vangers::legacy::camera().moving_xy_enable = vangers::legacy::camera().moving_z_enable = 0;
			vangers::legacy::camera().rotate_enable = 0;
		}
		break;
	}
	if (RAM16 && data) {
		m = vangers::legacy::act_int_dispatcher()->get_bmenu(BMENU_CAMERAS_MENU);
		if (m) {
			p = (aciBitmapMenuItem *)m->items->last;
			while (p) {
				if (p->ID != code)
					p->curState = 0;
				p = (aciBitmapMenuItem *)p->prev;
			}
		}
	}
	iSaveData();
}

void aciSetCameraMenu(void) {
	aciBitmapMenu *m;
	aciBitmapMenuItem *p;

	m = vangers::legacy::act_int_dispatcher()->get_bmenu(BMENU_CAMERAS_MENU);
	if (m) {
		p = (aciBitmapMenuItem *)m->items->last;
		while (p) {
			switch (p->ID) {
			case BMENU_ITEM_ROT:
				p->curState = vangers::legacy::camera().rotate_enable;
				vangers::legacy::screen_options()[iCAMERA_TURN]->SetValueINT(vangers::legacy::camera().rotate_enable);
				break;
			case BMENU_ITEM_ZOOM:
				p->curState = vangers::legacy::camera().moving_xy_enable;
				vangers::legacy::screen_options()[iCAMERA_SCALE]->SetValueINT(vangers::legacy::camera().moving_xy_enable);
				break;
			case BMENU_ITEM_PERSP:
				p->curState = vangers::legacy::camera().slope_enable;
				vangers::legacy::screen_options()[iCAMERA_SLOPE]->SetValueINT(vangers::legacy::camera().slope_enable);
				break;
			}
			p = (aciBitmapMenuItem *)p->prev;
		}
	}
	m->flags |= BM_REBUILD;
	iSaveData();
}

void aciPay4Item(invItem *p) {
	int cr = aciGetCurCredits();
	uvsActInt *u = (uvsActInt *)p->uvsDataPtr;
	cr -= u->price;
	aciUpdateCurCredits(cr);
	p->flags &= ~INV_ITEM_NO_PAY;
}

void aciHandleSubmenuEvent(int id, fncMenuItem *p) {
	if (p->eventPtr) {
		vangers::legacy::act_int_dispatcher()->send_event(p->eventPtr->action, p->eventPtr->data);
		return;
	}
	switch (id) {
	case FMENU_TARGETS_MENU:
		if (strcmp(p->name, aciSTR_OFF)) {
			SelectCompasTarget(p->name);
		} else {
			SelectCompasTarget(NULL);
		}
		break;
	case FMENU_TELEPORT_MENU:
		aciTeleportEvent = p->fnc_code;
		break;
	}
}

int aciGetCurCycle(void) {
#ifdef _ACI_ESCAVE_DEBUG_
	return 1;
#else
	return vangers::legacy::current_cycle();
#endif
}

#ifdef _LEGACY_VS_DEBUG
void aciChangeMouseItem(void) {
	invItem *temp_item;

	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
		temp_item = vangers::legacy::act_int_dispatcher()->get_iitem(vangers::legacy::act_int_dispatcher()->curItem->ID + 1);
	} else {
		temp_item = vangers::legacy::act_int_dispatcher()->get_item(vangers::legacy::act_int_dispatcher()->curItem->ID + 1);
	}
	if (!temp_item) {
		if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
			temp_item = vangers::legacy::act_int_dispatcher()->get_iitem(1);
		} else {
			temp_item = vangers::legacy::act_int_dispatcher()->get_item(1);
		}
	}
	temp_item->clone(vangers::legacy::act_int_dispatcher()->curItem);
	set_mouse_cursor(
		vangers::legacy::act_int_dispatcher()->curItem->frame, vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeX, vangers::legacy::act_int_dispatcher()->curItem->ScreenSizeY
	);
}
#endif

void aciInitMechosInfo(invMatrix *p, InfoPanel *ip) {
	ip->free_list();
	if (p) {
#ifdef VANGERS_SCRIPTING
		const std::string name = p->mech_name != nullptr
									 ? vangers::settings::cp866_to_utf8(p->mech_name)
									 : std::string();
		const bool has_data = p->uvsDataPtr != nullptr;
		const int sell_price = has_data ? ((uvsActInt *)p->uvsDataPtr)->sell_price : 0;
		std::vector<uvsLiveUiLine> live_lines;
		if (uvsLiveShopInfoLines(
				name,
				has_data,
				sell_price,
				vangers::legacy::g_mechos() != nullptr,
				vangers::legacy::current_world_unable() != 0,
				&live_lines
			)) {
			const int highlight_color = vangers::legacy::cur_color_scheme()[FM_SELECT_COL];
			for (const uvsLiveUiLine &line : live_lines) {
				const std::string encoded = vangers::settings::utf8_to_cp866(line.text);
				ip->add_item(encoded.c_str(), -1, line.highlight ? highlight_color : -1);
			}
			ip->set_redraw();
			return;
		}
#endif
		ip->add_item(p->mech_name, -1, vangers::legacy::cur_color_scheme()[FM_SELECT_COL]);
		if (!vangers::legacy::current_world_unable()) {
			if (vangers::legacy::g_mechos())
				ip->add_item(aciGetPrice((iListElement *)p, MECHOS_MODE, 1));
		}
		ip->set_redraw();
	}
}

int aciCheckSlot(void) {
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return 0;
	return vangers::legacy::act_int_dispatcher()->curMatrix->check_slot(AS_DEVICE_SLOT);
}

void aciSaveData(void) {
	acsSaveData();
}

void aciLoadData(void) {
	acsLoadData();
}

void aciPackFile(char *fname) {
	int sz, sz1;
	char *p, *p1;

	XStream fh(fname, XS_IN);

	sz1 = sz = fh.size();
	sz1 += 12;
	p = new char[sz];
	p1 = new char[sz1];
	fh.read(p, sz);
	fh.close();

	// sz1 = ZIP_compress(p1,sz,p,sz);
	/* ZLIB realization (stalkerg)*/
	p1[0] = (char)(8 & 0xFF); // 8 it is DEFLATE method
	p1[1] = (char)((8 >> 8) & 0xFF);
	*(unsigned int *)(p1 + 2) = (unsigned int)sz;
	sz1 -= 2 + 4;
	int stat = compress((Bytef *)(p1 + 2 + 4), (uLongf *)&(sz1), (Bytef *)p, sz);
	sz1 += 2 + 4;
	switch (stat) {
	// case Z_OK: std::cout<<"Compress ok."<<std::endl; break;
	case Z_MEM_ERROR:
		std::cout << "not enough memory." << std::endl;
		break;
	case Z_BUF_ERROR:
		std::cout << "not enough room in the output buffer." << std::endl;
		break;
	};

	fh.open(fname, XS_OUT);
	fh.write(p1, sz1);
	fh.close();

	delete[] p;
	delete[] p1;
}

void aciUnPackFile(char *fname) {
	int sz, sz1;
	char *p, *p1;

	XStream fh(fname, XS_IN);

	sz = fh.size();
	p = new char[sz];
	fh.read(p, sz);
	fh.close();

	sz1 = *(unsigned int *)(p + 2) + 12; // ZIP_GetExpandedSize(p);
	p1 = new char[sz1];

	// ZIP_expand(p1,sz1,p,sz);
	/* ZLIB realization (stalkerg)*/
	if (*(short *)(p)) { // if label = 0 not compress
		std::cout << "aciUnPackFile DeCompress " << fname << " file." << std::endl;
		int stat = uncompress((Bytef *)p1, (uLongf *)&sz1, (Bytef *)(p + 2 + 4), sz - 2 - 4);
		switch (stat) {
		// case Z_OK: std::cout<<"DeCompress ok."<<std::endl; break;
		case Z_MEM_ERROR:
			std::cout << "DeCompress not enough memory." << std::endl;
			break;
		case Z_BUF_ERROR:
			std::cout << "DeCompress not enough room in the output buffer." << std::endl;
			break;
		case Z_DATA_ERROR:
			std::cout << "DeCompress error data." << std::endl;
			break;
		};
	} else {
		memcpy(p1, p + 2 + 4, (unsigned)(sz - 2 - 4));
	}
	fh.open(fname, XS_OUT);
	fh.write(p1, sz1);
	fh.close();

	delete[] p;
	delete[] p1;
}

#ifdef _ACTINT_MEMSTAT_
void aciDetectLeaks(void) {
	int i, start, end;
	char *ptr;

	start = aMemStartIndex;
	end = aMemEndIndex - 1;

	aMemStatFile < "\r\n\r\n --------------- Leaks... --------------- \r\n";

	for (i = start; i < end; i++) {
		ptr = (char *)memPtr[i];
		if (ptr)
			aMemStatFile < "\r\nIndex -> " <= i < "...";
	}

	aMemStatFile < "\r\n\r\n ---------------------------------------- \r\n";
}
#endif

void ibsout(int x, int y, void *ptr, uint8_t *renderBuffer) {
	int _x, _y, cnt;
	int *offs_table = XGR_Obj.yOffsTable;

	unsigned char *vbuf = renderBuffer == NULL ? XGR_VIDEOBUF : renderBuffer;
	unsigned char *pbuf = (unsigned char *)ptr;

	cnt = *((int *)pbuf);
	pbuf += 4;
	while (cnt) {
		_x = *((int *)pbuf);
		pbuf += 4;
		_y = *((int *)pbuf);
		pbuf += 4;

		memcpy(vbuf + offs_table[_y + y] + _x + x, pbuf, cnt);
		pbuf += cnt;

		cnt = *((int *)pbuf);
		pbuf += 4;
	}
}

void ibsout(int x, int y, void *ptr) {
	ibsout(x, y, ptr, NULL);
}

void aciPrepareMenus(void) {
	vangers::legacy::act_int_dispatcher()->clean_menus();
	vangers::legacy::act_int_dispatcher()->prepare_menus();
	aciPrepareWorldsMenu();
}

void aciPrepareWorldsMenu(void) {
	int i;
	aciWorldInfo *p1;
	if (vangers::legacy::current_world() == -1)
		return;
	fncMenu *p = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_WORLDS_MENU);
	if (p) {
		p->prepare_items();
		for (i = 0; i < AS_MAX_WORLD; i++) {
			if (!vangers::legacy::act_int_dispatcher()->wMap->world_key(i)) {
				p->deactivate_item(1000 + i);
			}
		}
		if (vangers::legacy::act_int_dispatcher()->flags & AS_WORLDS_INIT) {
			p1 = (aciWorldInfo *)vangers::legacy::act_int_dispatcher()->wMap->world_list->last;
			while (p1) {
				if (p1->uvsID == vangers::legacy::current_world())
					p->deactivate_item(1000 + p1->ID);
				p1 = (aciWorldInfo *)p1->prev;
			}
		}
	}
}

void aciChangeWorld(int w_id) {
	int i, cur_id, fl = 0;
	aciWorldInfo *p, *p1;

	if (w_id == -1)
		return;
	cur_id = vangers::legacy::act_int_dispatcher()->wMap->world_ids[w_id];
	if (cur_id == -1)
		return;

	p = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[cur_id];
	if (!p)
		return;

	for (i = 0; i < AS_MAX_WORLD; i++) {
		p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[i];
		if (p1) {
			if (p1->flags & AS_ACCESSIBLE_WORLD) {
				p1->flags &= ~AS_ACCESSIBLE_WORLD;
				fl = 1;
			}
			if (p1->flags & AS_CURRENT_WORLD) {
				p1->flags &= ~AS_CURRENT_WORLD;
				p1->flags |= AS_VISIBLE_WORLD;
			}
		}
	}
	if (fl) {
		for (i = 0; i < AS_MAX_WORLD; i++) {
			p1 = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[i];
			if (i != cur_id && p1) {
				if (p1->links[cur_id] || p->links[i]) {
					p1->flags |= AS_ACCESSIBLE_WORLD;
				}
			}
		}
	}
	p->flags |= AS_CURRENT_WORLD;
	vangers::legacy::act_int_dispatcher()->wMap->flags |= WMAP_REBUILD_PIC;
}

void aciInitShopButtons(void) {
	iScreenObject *obj;
	iScreenElement *p, *p1, *p2, *p3, *p4;

	fncMenu *mn = vangers::legacy::act_int_dispatcher()->get_imenu(SHOP_ITEMS_MENU_ID);

	p = NULL;
	p1 = (iScreenElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_WEAPONS_BUTTON_ID];
	p2 = (iScreenElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MECHOS_BUTTON_ID];
	p3 = (iScreenElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_ITEMS_BUTTON_ID];
	p4 = (iScreenElement *)vangers::legacy::act_int_dispatcher()->curLocData->objList[ACI_MENU_BUTTON_ID];

	if (p1) {
		obj = (iScreenObject *)p1->owner;
		p1->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_OFF_TYPE]);
		obj->flags |= OBJ_MUST_REDRAW;
	}
	if (p2) {
		obj = (iScreenObject *)p2->owner;
		p2->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_OFF_TYPE]);
		obj->flags |= OBJ_MUST_REDRAW;
	}
	if (p3) {
		obj = (iScreenObject *)p3->owner;
		p3->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_OFF_TYPE]);
		obj->flags |= OBJ_MUST_REDRAW;
	}
	if (p4) {
		obj = (iScreenObject *)p4->owner;
		obj->flags |= OBJ_MUST_REDRAW;

		if (mn && mn->flags & FM_ACTIVE)
			p4->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_ON_TYPE]);
		else
			p4->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_OFF_TYPE]);
	}

	switch (vangers::legacy::ev_line_id()) {
	case MECHOS_MODE:
	case MECHOS_LIST_MODE:
	case CHANGE_2_MECHOS_MODE:
		p = p2;
		break;
	case WEAPONS_MODE:
	case WEAPONS_LIST_MODE:
	case CHANGE_2_WEAPONS_MODE:
		p = p1;
		break;
	case ITEMS_MODE:
	case ITEMS_LIST_MODE:
	case CHANGE_2_ITEMS_MODE:
		p = p3;
		break;
	}
	if (p) {
		p->change_terrainNum(vangers::legacy::act_int_dispatcher()->curLocData->numIndex[ACI_BUTTON_ON_TYPE]);
	}
}

void mem_rectangle(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	int col_in,
	int col_out,
	int mode,
	void *buf
) {
	int i, index, _sx, _sy;
	unsigned char *p = (unsigned char *)buf;

	index = x + y * bsx;
	memset(p + index, col_out, sx);
	for (i = 0; i < sy; i++) {
		p[index] = p[index + sx - 1] = col_out;
		index += bsx;
	}
	memset(p + index - bsx, col_out, sx);

	if (mode) {
		_sx = sx - 2;
		_sy = sy - 2;

		if (_sx <= 0 || _sy <= 0)
			return;
		index = (x + 1) + (y + 1) * bsx;
		for (i = 0; i < _sy; i++) {
			memset(p + index, col_in, _sx);
			index += bsx;
		}
	}
}

void aciGetItemCoords(actintItemData *p, int &x, int &y) {
	invItem *itm = vangers::legacy::act_int_dispatcher()->resolve_item_owner(p);
	if (!itm) {
		x = 0;
		y = 0;
		return;
	}

	x = itm->MatrixX;
	y = itm->MatrixY;
}

void aciGetItemCoords(int id, int &x, int &y) {
	invItem *itm;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	itm = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	while (itm) {
		if (itm->ID == id) {
			x = itm->MatrixX;
			y = itm->MatrixY;
			return;
		}
		itm = (invItem *)itm->prev;
	}
}

int aciPutItem(int id, int x, int y) {
	invItem *p, *p1;
	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
		p1 = vangers::legacy::act_int_dispatcher()->get_iitem(id);
	else
		p1 = vangers::legacy::act_int_dispatcher()->get_item(id);

	if (!p1)
		ErrH.Abort("Bad aciPutItem() argument...");
	p = vangers::legacy::act_int_dispatcher()->alloc_item();

	p1->clone(p);
	p->item_ptr = NULL;

	if (vangers::legacy::act_int_dispatcher()->curMatrix) {
		if (x != -1) {
			if (!vangers::legacy::act_int_dispatcher()->put_item_xy(p, x, y, 0)) {
				vangers::legacy::act_int_dispatcher()->free_item(p);
				return 0;
			}
		} else {
			if (!vangers::legacy::act_int_dispatcher()->put_item_auto(p)) {
				vangers::legacy::act_int_dispatcher()->free_item(p);
				return 0;
			}
		}
		return 1;
	}
	vangers::legacy::act_int_dispatcher()->free_item(p);
	return 0;
}

void aciRemoveItem(actintItemData *d) {
	vangers::legacy::act_int_dispatcher()->remove_item(d);
}

void aciNewMechos(int newID) {
	if (vangers::legacy::act_int_dispatcher()->curMatrix)
		vangers::legacy::act_int_dispatcher()->free_matrix(vangers::legacy::act_int_dispatcher()->curMatrix);

	if (newID != -1)
		vangers::legacy::act_int_dispatcher()->curMatrix = vangers::legacy::act_int_dispatcher()->alloc_matrix(newID);
	else
		vangers::legacy::act_int_dispatcher()->curMatrix = NULL;
}

void aciPromptData::free_mem(void) {
	int i;
	if (StrBuf) {
		for (i = 0; i < NumStr; i++) {
			if (StrBuf[i])
				delete[] StrBuf[i];
		}
		delete[] StrBuf;
	}
	if (TimeBuf) {
		delete[] TimeBuf;
	}
	if (PosX) {
		delete[] PosX;
	}
	if (PosY) {
		delete[] PosY;
	}
	if (ColBuf) {
		delete[] ColBuf;
	}

	StrBuf = NULL;
	TimeBuf = NULL;

	PosX = NULL;
	PosY = NULL;

	ColBuf = NULL;

	NumStr = 0;
	fontID = -1;
}

aciPromptData::~aciPromptData(void) {
	free_mem();
}

aciPromptData::aciPromptData(int size) {
	NumStr = 0;
	StrBuf = NULL;
	TimeBuf = NULL;
	PosX = NULL;
	PosY = NULL;
	ColBuf = NULL;
	align_type = ACI_PROMPT_UP;
	CurTimer = 0;
	fontID = -1;

	alloc_mem(size);
}

void aciPromptData::alloc_mem(int size) {
	int i;
	NumStr = size;
	StrBuf = new unsigned char *[size];
	TimeBuf = new int[size];
	PosX = new int[size];
	PosY = new int[size];
	ColBuf = new unsigned int[size];
	for (i = 0; i < size; i++) {
		StrBuf[i] = NULL;
		TimeBuf[i] = 0;
		ColBuf[i] = 0;
	}
	fontID = -1;
}

void aciPromptData::copy_data(aciPromptData *src) {
	int i, sz;
	free_mem();
	alloc_mem(src->NumStr);

	align_type = src->align_type;

	if (src->StrBuf) {
		for (i = 0; i < NumStr; i++) {
			if (src->StrBuf[i]) {
				sz = strlen((char *)src->StrBuf[i]) + 1;
				StrBuf[i] = new unsigned char[sz];
				strcpy((char *)StrBuf[i], (char *)src->StrBuf[i]);
				TimeBuf[i] = src->TimeBuf[i];
				ColBuf[i] = src->ColBuf[i];
			}
		}
	}
	CurTimer = 0;
}

#define ACI_PROMPT_OFFSET 50

#define ACI_PROMPT_FONT 7
#define ACI_PROMPT_COLOR 175

#define ACI_PROMPT_DELTA_X 1
#define ACI_PROMPT_DELTA_Y 1
void aciPromptData::redraw(int scr_x, int scr_y, int scr_sx, int scr_sy) {
	int i, x, y, sy = 0, sx, sz;
	if (!StrBuf)
		return;

	int font = ACI_PROMPT_FONT;

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_FULLSCR)) {
		font = vangers::legacy::act_int_dispatcher()->curIbs->fontID;
	}
	if (fontID != -1)
		font = fontID;

	if (align_type == ACI_PROMPT_CENTER) {
		for (i = 0; i < NumStr; i++) {
			if (StrBuf[i]) {
				sy += aScrFonts[font]->SizeY + ACI_PROMPT_DELTA_Y;
			}
		}
		y = scr_y + (scr_sy - sy) / 2;
	} else
		y = scr_y + ACI_PROMPT_OFFSET;

	for (i = 0; i < NumStr; i++) {
		if (StrBuf[i]) {
			sx = aStrLen(StrBuf[i], font, ACI_PROMPT_DELTA_X);
			x = scr_x + (scr_sx - sx) / 2;
			PosX[i] = x;
			PosY[i] = y;

			//			  if(x < 0) ErrH.Abort("Prompt string out of screen...");
			while (x < 0) {
				sz = strlen((char *)StrBuf[i]) - 1;
				StrBuf[i][sz] = 0;
				sx = aStrLen(StrBuf[i], font, ACI_PROMPT_DELTA_X);
				x = scr_x + (scr_sx - sx) / 2;
				PosX[i] = x;
				PosY[i] = y;
			}

			y += aScrFonts[font]->SizeY + ACI_PROMPT_DELTA_Y;
		}
	}
	aWriteHelpString(NumStr, PosX, PosY, font, StrBuf, CurTimer, ACI_PROMPT_COLOR, 1, ColBuf);
}

void aciPromptData::add_str(int num, unsigned char *p) {
	int sz;
	if (StrBuf[num])
		delete[] StrBuf[num];
	sz = strlen((char *)p) + 1;
	StrBuf[num] = new unsigned char[sz];
	strcpy((char *)StrBuf[num], (char *)p);
}

void aciPromptData::quant(void) {
	int i, sz = 0;

	if (!NumStr)
		return;

	if (vangers::legacy::network_on()) {
		CurTimer += 2;
	} else {
		CurTimer++;
	}
	for (i = 0; i < NumStr; i++) {
		if (StrBuf[i]) {
			if (CurTimer > (int)(TimeBuf[i] * vangers::legacy::game_time_coeff())) {
				delete[] StrBuf[i];
				StrBuf[i] = NULL;
			} else
				sz++;
		}
	}
	if (!sz)
		free_mem();
}

void aciSendPrompt(aciPromptData *p) {
	vangers::legacy::act_int_dispatcher()->curPrompt->copy_data(p);
	vangers::legacy::act_int_dispatcher()->curPrompt->CurTimer = 0;
}

void aciActivateItemFunction(int itemID, int fncID) {
	fncMenu *m = NULL;
	invItem *p = vangers::legacy::act_int_dispatcher()->get_item(itemID);
	if (p && p->menu) {
		m = (fncMenu *)p->menu;
		m->activate_item(fncID + 2000);
	}

	if (m && m->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		m->set_redraw();
}

void aciDeactivateItemFunction(int itemID, int fncID) {
	fncMenu *m = NULL;
	invItem *p = vangers::legacy::act_int_dispatcher()->get_item(itemID);
	if (p && p->menu) {
		m = (fncMenu *)p->menu;
		m->deactivate_item(fncID + 2000);
	}

	if (m && m->flags & FM_ACTIVE && vangers::legacy::act_int_dispatcher()->curMode == AS_INFO_MODE)
		m->set_redraw();
}

void acsDumpScreenState(const char *path) {
	if (path == nullptr || vangers::legacy::screen_dispatcher() == nullptr || vangers::legacy::screen_dispatcher()->curScr == nullptr)
		return;

	std::ofstream out(path, std::ios::binary);
	if (!out)
		return;

	aciScreen *screen = vangers::legacy::screen_dispatcher()->curScr;
	out << "screen=" << vangers::legacy::screen_dispatcher()->curScrID << '\n';
	out << "screen_id=" << screen->ID << '\n';
	out << "background=" << screen->backResID << '\n';

	int index = 0;
	for (aciScreenObject *object = (aciScreenObject *)screen->objList->fPtr; object != nullptr;
		object = (aciScreenObject *)object->next) {
		out << "object=" << index++ << ",id=" << object->ID << ",type=" << object->type
			<< ",x=" << object->PosX << ",y=" << object->PosY << ",sx=" << object->SizeX
			<< ",sy=" << object->SizeY << ",res=" << object->ResID << ",frame=" << object->curFrame
			<< ",seq=" << (object->activeSeq != nullptr ? object->activeSeq->ID : -1)
			<< ",flags=" << object->flags;

		if (object->type == ACS_SCROLLER_OBJ) {
			aciScreenScroller *scroller = (aciScreenScroller *)object;
			out << ",value=" << scroller->CurValue << ",max=" << scroller->MaxValue;
		} else if (object->type == ACS_INPUT_FIELD_OBJ) {
			aciScreenInputField *field = (aciScreenInputField *)object;
			out << ",state=" << field->get_state() << ",string=";
			if (field->string != nullptr)
				out << field->string;
			out << ",color0=" << field->Color0 << ",color1=" << field->Color1
				<< ",color2=" << field->Color2;
		}
		out << '\n';
	}

	int event_index = 0;
	for (aciScreenEvent *event = (aciScreenEvent *)screen->events->fPtr; event != nullptr;
		event = (aciScreenEvent *)event->next) {
		out << "event=" << event_index++
			<< ",active=" << ((event->flags & ACS_EVENT_ACTIVE) != 0 ? 1 : 0)
			<< ",max=" << event->MaxTimer << '\n';
	}
	out.flush();
}

int acsQuant(void) {
	int ret, k, firstQuant = 0;
	if (!acsAllocFlag) {
		acsAllocFlag = 1;
		if (vangers::legacy::network_on())
			vangers::legacy::keyboard_locked() = 1;
		vangers::legacy::screen_dispatcher()->curScrID = acsScreenID;
		vangers::legacy::screen_dispatcher()->QuantCode = 0;
		XGR_MouseObj.DisablePrompt();
		XGR_MouseShow();
		vangers::legacy::screen_dispatcher()->alloc_mem();

		if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)) {
			vangers::legacy::screen_dispatcher()->curScr->ChangeCoords((XGR_MAXX - 640) / 2, (XGR_MAXY - 480) / 2);
		}

		EffectsOff();
		firstQuant = 1;
		if (vangers::legacy::screen_dispatcher()->curScrID >= 3) {
			aciCloseGate();
			vangers::legacy::screen_dispatcher()->Quant(0);
			aciOpenGate();
		}
		KeyBuf->clear();
	}
	while (KeyBuf->size) {
		SDL_Event *e = KeyBuf->get();
		if (e->type == SDL_EVENT_KEY_DOWN) {
			k = sdlEventToCode(e);
		}
		if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_TEXT_INPUT) {
			vangers::legacy::screen_dispatcher()->KeyTrap(0, e);
			if (e->key.scancode == SDL_SCANCODE_ESCAPE && !vangers::legacy::screen_dispatcher()->QuantCode) {
				vangers::legacy::screen_dispatcher()->QuantCode = 1;
			}
		}
	}
	if (vangers::legacy::act_int_dispatcher()->flags & aMS_MOVED) {
		vangers::legacy::screen_dispatcher()->KeyTrap(iMOUSE_MOVE_CODE, nullptr);
		vangers::legacy::act_int_dispatcher()->flags ^= aMS_MOVED;
		if (vangers::legacy::mouse_l_flag()) {
			vangers::legacy::screen_dispatcher()->KeyTrap(iMOUSE_LEFT_MOVE, nullptr);
		}
		if (vangers::legacy::mouse_r_flag()) {
			vangers::legacy::screen_dispatcher()->KeyTrap(iMOUSE_RIGHT_MOVE, nullptr);
		}
	}
	if (vangers::legacy::act_int_dispatcher()->flags & aMS_LEFT_PRESS) {
		vangers::legacy::screen_dispatcher()->KeyTrap(iMOUSE_LEFT_PRESS_CODE, nullptr);
		vangers::legacy::act_int_dispatcher()->flags ^= aMS_LEFT_PRESS;
	}
	if (vangers::legacy::act_int_dispatcher()->flags & aMS_RIGHT_PRESS) {
		vangers::legacy::screen_dispatcher()->KeyTrap(iMOUSE_RIGHT_PRESS_CODE, nullptr);
		vangers::legacy::act_int_dispatcher()->flags ^= aMS_RIGHT_PRESS;
	}
	if (vangers::legacy::network_on()) {
		vangers::legacy::screen_dispatcher()->flags |= ACS_FORCED_REDRAW;
		ret = vangers::legacy::screen_dispatcher()->Quant(vangers::legacy::act_int_log());
	} else
		ret = vangers::legacy::screen_dispatcher()->Quant();

	if (firstQuant) {
		acsPrepareSlotNameInput(acsCurrentSlotID, acsCurrentSlotNum);
		vangers::legacy::screen_dispatcher()->PrepareInput(acsCurrentSlotID);
	}
	if (ret) {
		aciFinishPauseScreen();
		return 1;
	}
	return 0;
}

void acsHandleExtEvent(int code, int data0, int data1, int data2) {
	int val, max_val, i_val, i_max_val;
	switch (code) {
	case ACS_GLOBAL_EXIT:
		if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
			vangers::legacy::game_quant_return_value() = RTO_LOADING3_ID;
		else {
			vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
			iScrExitCode = 1;
			vangers::legacy::abort_game_flag() = 1;
		}
		if (vangers::legacy::network_on())
			iMultiFlag = 1;
		vangers::legacy::screen_dispatcher()->QuantCode = 1; // resume game pause
		if (!vangers::legacy::game_over_id())
			vangers::legacy::game_over_id() = GAME_OVER_ABORT;
		break;
	case ACS_INIT_TUTORIAL_MODE:
		acsSetStrState(ACS_TUTORIAL_MODE, !iGetOptionValue(iTUTORIAL_ON));
		break;
	case ACS_SET_TUTORIAL_MODE:
		iSetOptionValue(iTUTORIAL_ON, !acsGetStrState(ACS_TUTORIAL_MODE));
		iHandleExtEvent(iEXT_UPDATE_TUTORIAL_MODE);
		break;
	case ACS_SET_AUTORUN_MODE:
		vangers::legacy::auto_run() = acsGetStrState(ACS_AUTORUN_MODE);
		vangers::legacy::screen_options()[iAUTO_ACCELERATION]->SetValueINT(acsGetStrState(ACS_AUTORUN_MODE));
		break;
	case ACS_SET_SOUND_MODE:
		iSetOptionValue(iSOUND_ON, !acsGetStrState(ACS_SOUND_MODE));
		iHandleExtEvent(iEXT_UPDATE_SOUND_MODE);
		break;
	case ACS_SET_MUSIC_MODE:
		iSetOptionValue(iMUSIC_ON, !acsGetStrState(ACS_MUSIC_MODE));
		iHandleExtEvent(iEXT_UPDATE_MUSIC_MODE);
		break;
	case ACS_INIT_AUTORUN_MODE:
		//			acsSetStrState(ACS_AUTORUN_MODE,aciAutoRun);
		vangers::legacy::auto_run() = iGetOptionValue(iAUTO_ACCELERATION);
		acsSetStrState(ACS_AUTORUN_MODE, iGetOptionValue(iAUTO_ACCELERATION));
		break;
	case ACS_INIT_SOUND_MODE:
		acsSetStrState(ACS_SOUND_MODE, !iGetOptionValue(iSOUND_ON));
		break;
	case ACS_INIT_SOUND_VOLUME:
		vangers::legacy::screen_dispatcher()->SetScroller(
			ACS_SOUND_VOLUME, iGetOptionValue(iSOUND_VOLUME_CUR), iGetOptionValue(iSOUND_VOLUME_MAX)
		);
		break;
	case ACS_SET_SOUND_VOLUME:
		val = vangers::legacy::screen_dispatcher()->GetObjectValue(ACS_SOUND_VOLUME);
		max_val = vangers::legacy::screen_dispatcher()->GetObjectValue(ACS_SOUND_VOLUME, 1);
		i_max_val = iGetOptionValue(iSOUND_VOLUME_MAX);
		i_val = (val * i_max_val) / max_val;
		iSetOptionValue(iSOUND_VOLUME_CUR, i_val);
		iHandleExtEvent(iEXT_UPDATE_SOUND_VOLUME);
		break;
	case ACS_INIT_MUSIC_MODE:
		acsSetStrState(ACS_MUSIC_MODE, !iGetOptionValue(iMUSIC_ON));
		break;
	case ACS_INIT_MUSIC_VOLUME:
		vangers::legacy::screen_dispatcher()->SetScroller(
			ACS_MUSIC_VOLUME, iGetOptionValue(iMUSIC_VOLUME_CUR), iGetOptionValue(iMUSIC_VOLUME_MAX)
		);
		break;
	case ACS_SET_MUSIC_VOLUME:
		val = vangers::legacy::screen_dispatcher()->GetObjectValue(ACS_MUSIC_VOLUME);
		max_val = vangers::legacy::screen_dispatcher()->GetObjectValue(ACS_MUSIC_VOLUME, 1);
		i_max_val = iGetOptionValue(iMUSIC_VOLUME_MAX);
		i_val = (val * i_max_val) / max_val;
		iSetOptionValue(iMUSIC_VOLUME_CUR, i_val);
		iHandleExtEvent(iEXT_UPDATE_MUSIC_VOLUME);
		break;
	case ACS_CHANGE_MUSIC_MODE:
		acsChangeStrState(ACS_MUSIC_MODE);
		iSetOptionValue(iMUSIC_ON, !acsGetStrState(ACS_MUSIC_MODE));
		iHandleExtEvent(iEXT_UPDATE_MUSIC_MODE);
		break;
	case ACS_CHANGE_AUTORUN_MODE:
		acsChangeStrState(ACS_AUTORUN_MODE);
		vangers::legacy::auto_run() = acsGetStrState(ACS_AUTORUN_MODE);
		vangers::legacy::screen_options()[iAUTO_ACCELERATION]->SetValueINT(acsGetStrState(ACS_AUTORUN_MODE));
		break;
	case ACS_CHANGE_SOUND_MODE:
		acsChangeStrState(ACS_SOUND_MODE);
		iSetOptionValue(iSOUND_ON, !acsGetStrState(ACS_SOUND_MODE));
		iHandleExtEvent(iEXT_UPDATE_SOUND_MODE);
		break;
	case ACS_CHANGE_TUTORIAL_MODE:
		acsChangeStrState(ACS_TUTORIAL_MODE);
		iSetOptionValue(iTUTORIAL_ON, !acsGetStrState(ACS_TUTORIAL_MODE));
		iHandleExtEvent(iEXT_UPDATE_TUTORIAL_MODE);
		break;
	case ACS_INIT_SLOT_NAME:
		acsPrepareSlotName(data0, data1);
		break;
	case ACS_INIT_SLOT_NAME_INPUT:
		acsPrepareSlotNameInput(data0, data1);
		break;
	case ACS_SAVE_GAME:
		acsSaveData();
		break;
	}
}

void aciFreeAll(void) {
	delete vangers::legacy::act_int_dispatcher();
	vangers::legacy::act_int_dispatcher() = NULL;
	delete vangers::legacy::screen_dispatcher();
	vangers::legacy::screen_dispatcher() = NULL;
	free_cell_frame();

	if (aIndArrowBML)
		delete aIndArrowBML;
	if (aIndDataBML)
		delete aIndDataBML;
	if (aIndBackBML)
		delete aIndBackBML;

	aIndArrowBML = NULL;
	aIndDataBML = NULL;
	aIndBackBML = NULL;

	aciLoadLog = 0;
}

void acsPrepareSlotName(int id, int slot_num) {
	int len, time_len;
	XBuffer XBuf;
	XStream fh(0);

	aciScreenInputField *p = (aciScreenInputField *)vangers::legacy::screen_dispatcher()->GetObject(id);
	if (!p)
		return;

	XBuf.init();
	XBuf < "savegame/save";
	if (slot_num < 10)
		XBuf < "0";
	XBuf <= slot_num < ".dat";

	if (fh.open(XBuf.address(), XS_IN)) {
		fh > len;

		time_len = (len >> 16) & 0xFF;
		len &= 0xFF;

		memset(p->string, 0, p->MaxStrLen + 2);
		fh.read(p->string, len);
		fh.close();
	} else
		strcpy(p->string, aciSTR_EMPTY_SLOT);
}

void acsPrepareSlotNameInput(int id, int slot_num) {
	int sz;
	aciScreenInputField *p = (aciScreenInputField *)vangers::legacy::screen_dispatcher()->GetObject(id);
	if (!p)
		return;
	if (vangers::legacy::screen_dispatcher()->activeInput) {
		vangers::legacy::screen_dispatcher()->activeInput->StopEvents();
		vangers::legacy::screen_dispatcher()->CancelInput();
	}
	if (!strcmp(p->string, aciSTR_EMPTY_SLOT) || !strcmp(p->string, aciSTR_UNNAMED_SAVE)) {
		sz = strlen(p->string) + 1;
		acsBackupStr = new char[sz];
		strcpy(acsBackupStr, p->string);
		memset(p->string, 0, p->MaxStrLen + 2);
	}
	acsCurrentSlotID = id;
	acsCurrentSlotNum = slot_num;
}

#if defined(__APPLE__) || (defined(__GNUC__) && __GNUC__ < 9)
void createDirIfNotExist(const char *dirName) {
	struct stat info;
	if (stat(dirName, &info) != 0) {
		std::cout << "Directory " << dirName << " not found. Created it..." << std::endl;
		const int dirr_err = mkdir(dirName, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);

		if (dirr_err == -1) {
			std::string subj = "Dir name: ";
			subj += dirName;
			ErrH.Abort("Can't create directory", XERR_USER, 0, subj.c_str());
			return;
		}
	}
}
#else
void createDirIfNotExist(const fs::path &dirName) {
	if (fs::exists(dirName)) {
		return;
	}

	std::cout << "Directory " << dirName << " not found. Created it..." << std::endl;
	fs::create_directory(dirName);
}
#endif

void acsSaveData(void) {
	int i, null_flag = 1;
	int slot = acsCurrentSlotNum, len, time_len;
	XBuffer XBuf;
	XStream fh;

	const char *ptr = NULL;
	aciScreenInputField *p;

	if (aciAutoSaveFlag) {
		ptr = aciSTR_AUTOSAVE;
		slot = ACS_NUM_SLOTS;
	} else {
		if (vangers::legacy::screen_dispatcher()->activeInput)
			vangers::legacy::screen_dispatcher()->DoneInput();
		p = (aciScreenInputField *)vangers::legacy::screen_dispatcher()->GetObject(acsCurrentSlotID);
		ptr = p->string;
	}
	createDirIfNotExist("savegame");
	if (slot != -1 && ptr) {
		XBuf < "savegame/save";
		if (slot < 10)
			XBuf < "0";
		XBuf <= slot < ".dat";
		len = strlen(ptr);
		for (i = 0; i < len; i++) {
			if (ptr[i] && ptr[i] != ' ')
				null_flag = 0;
		}
		if (null_flag) {
			ptr = aciSTR_UNNAMED_SAVE;
			len = strlen(ptr);
		}

		if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM && vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr) {
			((uvsActInt *)vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr)->pos_x = vangers::legacy::act_int_dispatcher()->curItem->MatrixX = -1;
			((uvsActInt *)vangers::legacy::act_int_dispatcher()->curItem->uvsDataPtr)->pos_y = vangers::legacy::act_int_dispatcher()->curItem->MatrixY = -1;
		}

		fh.open(XBuf.address(), XS_OUT);

		aciXConv->init();
		*aciXConv < vangers::legacy::act_int_dispatcher()->curLocData->nameID2 < ", ";

		*aciXConv <= vangers::legacy::con_timer().day < ":";
		if (vangers::legacy::con_timer().hour < 10)
			*aciXConv < "0";
		*aciXConv <= vangers::legacy::con_timer().hour < ":";
		if (vangers::legacy::con_timer().min < 10)
			*aciXConv < "0";
		*aciXConv <= vangers::legacy::con_timer().min < ":";
		if (vangers::legacy::con_timer().sec < 10)
			*aciXConv < "0";
		*aciXConv <= vangers::legacy::con_timer().sec;
		time_len = aciXConv->tell();

		fh < (len | (time_len << 16));

		fh.write(ptr, len);

		fh.write(aciXConv->address(), time_len);

		vangers::legacy::current_world() = prevWorld;

		uniVangSave(fh);

		aciSaveUVSList(fh, vangers::legacy::g_item());
		aciSaveUVSList(fh, vangers::legacy::g_mechos());
		aciSaveUVSList(fh, vangers::legacy::g_gamer());
		aciSaveUVSList(fh, vangers::legacy::g_gamer_mechos());
		aciSaveUVSList(fh, GCharItem);
		aciSaveUVSList(fh, vangers::legacy::g_treasure_item());

		vangers::legacy::act_int_dispatcher()->save_data(&fh);

		GeneralSystemSave(fh);
		dgD->save(fh);
#ifdef VANGERS_SCRIPTING
		uvsLiveScriptingSave(fh);
#endif
		vangers::legacy::current_world() = -1;
		fh.close();

#ifdef _ACI_PACK_SAVES_
		acsCompressData(XBuf.address());
#endif
	}
	aciAutoSaveFlag = 0;
}

void acsLoadData(void) {
	int slot = iSlotNumber, len, time_len;
	XBuffer XBuf;
	XStream fh;

	if (slot != -1) {
		XBuf < "savegame/save";
		if (slot < 10)
			XBuf < "0";
		XBuf <= slot < ".dat";

#ifdef _ACI_PACK_SAVES_
		acsDecompressData(XBuf.address());
#endif
		std::cout << "acsLoadData" << std::endl;
		fh.open(XBuf.address(), XS_IN);
		fh > len;
		time_len = (len >> 16) & 0xFF;
		len &= 0xFF;
		fh.seek(len + sizeof(int) + time_len, XS_BEG);
#ifdef VANGERS_SCRIPTING
		std::string preflight_error;
		if (!uvsLivePreflightSave(fh, &preflight_error)) {
			ErrH.Abort(preflight_error.c_str());
			return;
		}
#endif
		uniVangLoad(fh);

		aciLoadUVSList(fh, &vangers::legacy::g_item(), 1);
		aciLoadUVSList(fh, &vangers::legacy::g_mechos());
		aciLoadUVSList(fh, &vangers::legacy::g_gamer(), 1);
		aciLoadUVSList(fh, &vangers::legacy::g_gamer_mechos());
		aciLoadUVSList(fh, &GCharItem, 1);
		aciLoadUVSList(fh, &vangers::legacy::g_treasure_item(), 1);

		vangers::legacy::act_int_dispatcher()->load_data(&fh);
		// stalkerg Попытемся проверить трюм магазина и трюм мехоса в мире
		// Эти трюмы должны совпадать по содержимому, а иначе игра будет умирать
		if (vangers::legacy::act_int_dispatcher()->curMatrix) { // Существует ли матрица
			listElem *el = NULL;
			listElem *el2 = NULL;
			uvsActInt *new_item = NULL;
			uvsActInt *iter_gamer = (uvsActInt *)vangers::legacy::g_gamer();
			invItem *p, *p1;
			while (iter_gamer) {
				bool item_detect = false;
				int i, j, index = 0;
				for (i = 0; i < vangers::legacy::act_int_dispatcher()->curMatrix->SizeY; i++) {
					for (j = 0; j < vangers::legacy::act_int_dispatcher()->curMatrix->SizeX; j++) {
						invMatrixCell *cell = vangers::legacy::act_int_dispatcher()->curMatrix->matrix[index];
						/*std::cout<<"GGamer type:"<<iter_gamer->type
							<<" x:"<<iter_gamer->pos_x
							<<" y:"<<iter_gamer->pos_y
							<<" i:"<<i
							<<" j:"<<j
							<<" mcell flags:"<<cell->flags
							<<" mcell type:"<<cell->type
							<<" index:"<<index<<std::endl;*/
						if (cell->flags & AS_BUSY_CELL && cell->item) {
							/*std::cout<<"item_type:"<<cell->item->ID
								<<" MX:"<<cell->item->MatrixX
								<<" MY:"<<cell->item->MatrixY<<std::endl;*/
							if (cell->item->ID == iter_gamer->type &&
								cell->item->MatrixX == iter_gamer->pos_x &&
								cell->item->MatrixY == iter_gamer->pos_y) {
								item_detect = true;
								goto end_find;
							}
						}
						index++;
					}
				}
				std::cout << "Can't find item GGamer type:" << iter_gamer->type
						  << " pos_x:" << iter_gamer->pos_x << " pos_y:" << iter_gamer->pos_y
						  << " and we make it" << std::endl;
				if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
					p = vangers::legacy::act_int_dispatcher()->get_iitem(iter_gamer->type);
				else
					p = vangers::legacy::act_int_dispatcher()->get_item(iter_gamer->type);

				p1 = vangers::legacy::act_int_dispatcher()->alloc_item();
				p->clone(p1);
				vangers::legacy::act_int_dispatcher()->curMatrix->put_item(iter_gamer->pos_x, iter_gamer->pos_y, p1, 1);
			end_find:
				// Is it duplicate?
				if (el != NULL) {
					el2 = el;
					while (el2) {
						uvsActInt *item = dynamic_cast<uvsActInt *>(el2);
						if (item->pos_x == iter_gamer->pos_x && item->pos_y == iter_gamer->pos_y &&
							item->type == iter_gamer->type) {
							std::cout << "We find duplicate item GGamer type:" << iter_gamer->type
									  << " pos_x:" << iter_gamer->pos_x
									  << " pos_y:" << iter_gamer->pos_y << std::endl;
							goto next;
						}
						el2 = el2->next;
					}
				}
				new_item = new uvsActInt;
				new_item->pos_x = iter_gamer->pos_x;
				new_item->pos_y = iter_gamer->pos_y;
				new_item->type = iter_gamer->type;
				new_item->price = iter_gamer->price;
				new_item->sell_price = iter_gamer->sell_price;
				new_item->param1 = iter_gamer->param1;
				new_item->param2 = iter_gamer->param2;
				new_item->link(el);

			next:
				iter_gamer = (uvsActInt *)iter_gamer->next;
			}

			aciFreeUVSList(vangers::legacy::g_gamer());
			vangers::legacy::g_gamer() = (uvsActInt *)el;
		}
		GeneralSystemLoad(fh);
		dgD->load(fh);
#ifdef VANGERS_SCRIPTING
		uvsLiveScriptingLoad(fh);
#endif
		fh.close();

#ifdef _ACI_PACK_SAVES_
		acsCompressData(XBuf.address());
#endif
	}
}

void aciAcceptRubox(void) {
	vangers::legacy::ml_dispatcher()->key_trap(AML_RUBOX_CODE, AML_KEY);
}

void aciGetRubox(void) {
	uvsActInt *p;
	invItem *itm;
	listElem *el = (listElem *)vangers::legacy::g_gamer();
	if (!aciPutItem(ACI_RUBOX, -1, -1))
		ErrH.Abort("aciPutItem() failed...");

	itm = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	vangers::legacy::act_int_dispatcher()->curMatrix->remove_item(itm);

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;
		aciSell_Item(vangers::legacy::act_int_dispatcher()->curItem);
		vangers::legacy::act_int_dispatcher()->curItem = NULL;
	}

	vangers::legacy::act_int_dispatcher()->flags |= AS_INV_MOVE_ITEM;
	vangers::legacy::act_int_dispatcher()->curItem = itm;
	set_mouse_cursor(itm->frame, itm->ScreenSizeX, itm->ScreenSizeY);

	p = new uvsActInt;
	p->type = ACI_RUBOX;
	itm->uvsDataPtr = p;

	p->link(el);
	vangers::legacy::g_gamer() = (uvsActInt *)el;
}

void aciAddRubox(void) {
	uvsActInt *p;
	invItem *itm;
	listElem *el = (listElem *)vangers::legacy::g_gamer();
	if (!aciPutItem(ACI_RUBOX, -1, -1))
		ErrH.Abort("aciPutItem() failed...");

	itm = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;

	p = new uvsActInt;
	p->type = ACI_RUBOX;
	itm->uvsDataPtr = p;

	p->pos_x = itm->MatrixX;
	p->pos_y = itm->MatrixY;

	p->link(el);
	vangers::legacy::g_gamer() = (uvsActInt *)el;
}

void aciExpropriation(void) {
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	invItem *itm = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last, *itm1;
	uvsActInt *ptr = (uvsActInt *)vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr;
	if (!ptr)
		ErrH.Abort("Bad sell mechos...");
	while (itm) {
		itm1 = (invItem *)itm->prev;
		vangers::legacy::act_int_dispatcher()->curMatrix->remove_item(itm);
		itm->flags |= INV_ITEM_NO_PAY;
		aciSell_Item(itm);
		itm = itm1;
	}
}

void aciChange2Raffa(void) {
	invMatrix *m, *rf = NULL;
	uvsActInt *u, *u1;
	listElem *el;

	if (vangers::legacy::act_int_dispatcher()->curMatrix)
		aciExpropriation();

	vangers::legacy::act_int_dispatcher()->curMatrix = NULL;
	if (vangers::legacy::g_gamer_mechos()) {
		// std::cout<<"aciChange2Raffa if(GGamerMechos) "<<GGamerMechos<<std::endl;
		m = vangers::legacy::act_int_dispatcher()->get_imatrix(vangers::legacy::g_gamer_mechos()->type);
		if (!m->uvsDataPtr) {
			m->uvsDataPtr = vangers::legacy::g_gamer_mechos();
		}
		// std::cout<<"aciChange2Raffa el = GMechos "<<GMechos<<std::endl;
		el = vangers::legacy::g_mechos();
		vangers::legacy::g_gamer_mechos()->link(el);
		vangers::legacy::g_mechos() = (uvsActInt *)el;
		// std::cout<<"aciChange2Raffa GMechos = (uvsActInt*)el "<<GMechos<<std::endl;
	}
	vangers::legacy::g_gamer_mechos() = NULL;

	m = (invMatrix *)vangers::legacy::act_int_dispatcher()->i_matrixList->last;
	while (m) {
		// std::cout<<"aciChange2Raffa invMatrix type: "<<m->type<<std::endl;
		if (m->flags & IM_RAFFA) {
			if (m->uvsDataPtr) {
				u = (uvsActInt *)m->uvsDataPtr;
				// std::cout<<"aciChange2Raffa GMechos "<<GMechos<<std::endl;
				u->delink(vangers::legacy::g_mechos());
				u->next = NULL;
				u->prev = NULL;
				if (((iListElement *)m) == vangers::legacy::shop_item())
					aciNextShopItem();
				// std::cout<<"aciChange2Raffa GGamerMechos = u "<<u<<std::endl;
				vangers::legacy::g_gamer_mechos() = u;

				u1 = aciGetMechos(m->type);
				if (u1)
					m->uvsDataPtr = u1;
				else
					m->uvsDataPtr = NULL;
				vangers::legacy::act_int_dispatcher()->curMatrix = vangers::legacy::act_int_dispatcher()->alloc_matrix(m->type, 1);
				vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr = u;
				return;
			} else {
				rf = m;
			}
		}
		m = (invMatrix *)m->prev;
	}
	if (!rf)
		ErrH.Abort("Free mechos not found...");

	m = rf;
	u = new uvsActInt;
	u->type = m->type;
	u->price = u->sell_price = 1;

	if (((iListElement *)m) == vangers::legacy::shop_item())
		aciNextShopItem();

	// std::cout<<"aciChange2Raffa2 GGamerMechos = u"<<std::endl;
	vangers::legacy::g_gamer_mechos() = u;

	u1 = aciGetMechos(m->type);
	if (u1)
		m->uvsDataPtr = u1;
	else
		m->uvsDataPtr = NULL;

	vangers::legacy::act_int_dispatcher()->curMatrix = vangers::legacy::act_int_dispatcher()->alloc_matrix(m->type, 1);
	vangers::legacy::act_int_dispatcher()->curMatrix->uvsDataPtr = u;
}

char *aciGetPlayerName(void) {
	return iGetOptionValueCHR(iPLAYER_NAME2);
}

char *aciGetPlayerPassword(void) {
	return iGetOptionValueCHR(iPLAYER_PASSWORD);
}

int aciGetPlayerColor(void) {
	return iGetOptionValue(iPLAYER_COLOR);
}

void aciClearTeleportMenu(void) {
	fncMenu *mn;
	fncMenuItem *p, *p1;

	mn = vangers::legacy::act_int_dispatcher()->get_menu(FMENU_TELEPORT_MENU);
	if (!mn)
		return;

	p = (fncMenuItem *)mn->items->last;
	while (p) {
		p1 = (fncMenuItem *)p->prev;
		if (p->fnc_code != FMENU_OFF) {
			mn->items->dconnect((iListElement *)p);
			vangers::legacy::act_int_dispatcher()->free_menu_item(p);
		}
		p = p1;
	}
	p = (fncMenuItem *)mn->inactive_items->last;
	while (p) {
		p1 = (fncMenuItem *)p->prev;
		if (p->fnc_code != FMENU_OFF) {
			mn->inactive_items->dconnect((iListElement *)p);
			vangers::legacy::act_int_dispatcher()->free_menu_item(p);
		}
		p = p1;
	}
	mn->prefix = NULL;
	mn->postfix = NULL;
}

void aciSaveUVSList(XStream &fh, uvsActInt *p) {
	uvsActInt *ptr;
	int i, list_size = 0;

	ptr = p;
	while (ptr) {
		list_size++;
		ptr = (uvsActInt *)ptr->next;
	}

	ptr = p;
	fh < list_size;
	for (i = 0; i < list_size; i++) {
		ptr->save(fh);
		ptr = (uvsActInt *)ptr->next;
	}
}

void aciFreeUVSList(uvsActInt *p) {
	uvsActInt *ptr, *ptr1;
	ptr = p;
	while (ptr) {
		ptr1 = (uvsActInt *)ptr->next;
		// std::cout<<"aciFreeUVSList "<<ptr<<" type:"<<ptr->type<<std::endl;
		delete ptr;
		ptr = ptr1;
	}
}

void aciLoadUVSList(XStream &fh, uvsActInt **p, int list_type) {
	int i, list_size = 0;
	uvsActInt *ptr;
	listElem *el = (listElem *)(*p);

	fh > list_size;
	for (i = 0; i < list_size; i++) {
		ptr = new uvsActInt;
		ptr->load(fh, list_type);
		// std::cout<<"aciLoadUVSList new "<<ptr<<" type:"<<ptr->type<<" price:"<<ptr->price<<"
		// param1:"<<ptr->param1<<" param2:"<<ptr->param2<<std::endl;
		ptr->link(el);
	}
	*p = (uvsActInt *)el;
}

#define ACI_FRAG_ADDITIONAL_LINES 4
#define ACI_FRAG_TIMER 300
#define ACI_FRAG_FONT 0

const unsigned ACI_FRAG_COL0 = (252 | (246 << 8));
const unsigned ACI_FRAG_COL1 = (143 | (135 << 8));
const unsigned ACI_FRAG_COL2 = (156 | (151 << 8));
const unsigned ACI_FRAG_COL3 = (173 | (166 << 8));
const unsigned ACI_FRAG_COL4 = (200 | (195 << 8));
const unsigned ACI_FRAG_COL5 = (238 | (233 << 8));
const unsigned ACI_FRAG_COL6 = (238 | (233 << 8));
const unsigned ACI_FRAG_COL7 = (238 | (233 << 8));
const unsigned ACI_FRAG_COL8 = (252 | (246 << 8));
const unsigned ACI_FRAG_COL9 = (156 | (151 << 8));

void aciShowFrags(void) {
	int i, num;
	XBuffer XBuf;
	PlayerData *p;
	char *world_name;

	static int fragColors[10] = {ACI_FRAG_COL0,
		ACI_FRAG_COL1,
		ACI_FRAG_COL2,
		ACI_FRAG_COL3,
		ACI_FRAG_COL4,
		ACI_FRAG_COL5,
		ACI_FRAG_COL6,
		ACI_FRAG_COL7,
		ACI_FRAG_COL8,
		ACI_FRAG_COL9};

	if (!vangers::legacy::network_on() || !vangers::legacy::players_list().size())
		return;
	if (vangers::legacy::act_int_dispatcher()->curPrompt->NumStr) {
		vangers::legacy::act_int_dispatcher()->curPrompt->free_mem();
		return;
	}

	iSortPlayers(1);

	num = iNumPlayers;
	if (vangers::legacy::cur_multi_game() == 0)
		num += ACI_FRAG_ADDITIONAL_LINES; // Van-War

	vangers::legacy::act_int_dispatcher()->curPrompt->alloc_mem(num);
	vangers::legacy::act_int_dispatcher()->curPrompt->CurTimer = 0;

	vangers::legacy::act_int_dispatcher()->curPrompt->fontID = ACI_FRAG_FONT;

	switch (vangers::legacy::cur_multi_game()) {
	case 0: // VAN-WAR...

		for (i = 0; i < ACI_FRAG_ADDITIONAL_LINES; i++) {
			XBuf.init();
			switch (i) {
			case 0:
				XBuf < aciSTR_RESTRICTIONS;
				break;
			case 1:
				XBuf < aciSTR_WINS < " " <= vangers::legacy::my_server_data().Van_War.MaxKills < ", " <
					aciSTR_MINUTES < " " <= vangers::legacy::my_server_data().Van_War.MaxTime;
				break;
			case 2:
				XBuf < "";
				break;
			case 3:
				XBuf < aciSTR_STATISTICS;
				break;
			}

			vangers::legacy::act_int_dispatcher()->curPrompt->add_str(i, (unsigned char *)XBuf.address());
			vangers::legacy::act_int_dispatcher()->curPrompt->TimeBuf[i] = ACI_FRAG_TIMER;
			vangers::legacy::act_int_dispatcher()->curPrompt->ColBuf[i] = fragColors[5];
		}

		for (i = 0; i < num - ACI_FRAG_ADDITIONAL_LINES; i++) {
			p = iPlayers[i];
			XBuf.init();
			world_name = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->wMap->world_ids[p->body.world]]->name;
			XBuf < p->name < " (" < world_name < ") : " < aciSTR_WINS < " " <= p->body.kills <
				", " < aciSTR_LOSSES < " " <= p->body.deaths;
			vangers::legacy::act_int_dispatcher()->curPrompt->add_str(
				i + ACI_FRAG_ADDITIONAL_LINES, (unsigned char *)XBuf.address()
			);
			vangers::legacy::act_int_dispatcher()->curPrompt->TimeBuf[i + ACI_FRAG_ADDITIONAL_LINES] = ACI_FRAG_TIMER;
			vangers::legacy::act_int_dispatcher()->curPrompt->ColBuf[i + ACI_FRAG_ADDITIONAL_LINES] = fragColors[p->body.color];
		}
		break;
	case 1: // MECHOSOMA...
		for (i = 0; i < num; i++) {
			p = iPlayers[i];
			XBuf.init();
			world_name = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->wMap->world_ids[p->body.world]]->name;
			XBuf < p->name < " (" < world_name < ") : " < aciSTR_Ware1 < " " <=
				p->body.MechosomaStat.ItemCount1 < "/" <= vangers::legacy::my_server_data().Mechosoma.ProductQuantity1;
			XBuf < " " < aciSTR_Ware2 < " " <= p->body.MechosomaStat.ItemCount2 < "/" <=
				vangers::legacy::my_server_data().Mechosoma.ProductQuantity2;
			vangers::legacy::act_int_dispatcher()->curPrompt->add_str(i, (unsigned char *)XBuf.address());
			vangers::legacy::act_int_dispatcher()->curPrompt->TimeBuf[i] = ACI_FRAG_TIMER;
			vangers::legacy::act_int_dispatcher()->curPrompt->ColBuf[i] = fragColors[p->body.color];
		}
		break;
	case 2: // PASSEMBLOSS...
		for (i = 0; i < num; i++) {
			p = iPlayers[i];
			XBuf.init();
			world_name = vangers::legacy::act_int_dispatcher()->wMap->world_ptr[vangers::legacy::act_int_dispatcher()->wMap->world_ids[p->body.world]]->name;
			const int mode_checkpoints = NetworkGameModeCheckpointCount();
			const int checkpoint_total =
				mode_checkpoints > 0
					? mode_checkpoints
					: (NetworkGameModeActive()
						   ? 0
						   : vangers::legacy::my_server_data().Passembloss.CheckpointsNumber);
			int checkpoint_done = p->body.PassemblossStat.CheckpointLighting;
			const int relayed_done = NetworkGameModeCheckpointProgress(p->client_ID);
			if (relayed_done > checkpoint_done) {
				checkpoint_done = relayed_done;
			}
			XBuf < p->name < " (" < world_name < ") : " < aciSTR_Checkpoints < " " <=
				checkpoint_done < "/" <= checkpoint_total;
			vangers::legacy::act_int_dispatcher()->curPrompt->add_str(i, (unsigned char *)XBuf.address());
			vangers::legacy::act_int_dispatcher()->curPrompt->TimeBuf[i] = ACI_FRAG_TIMER;
			vangers::legacy::act_int_dispatcher()->curPrompt->ColBuf[i] = fragColors[p->body.color];
		}
		break;
	}
}

#ifdef _LEGACY_VS_DEBUG
void scale_bmp(int sx, int sy, int sx0, int sy0, void *dest, void *src) {
	int x, y;
	unsigned char *dest_buf, *src_buf;

	double ix, iy, dx, dy;

	dest_buf = (unsigned char *)dest;
	src_buf = (unsigned char *)src;

	dx = (double)sx0 / (double)sx;
	dy = (double)sy0 / (double)sy;
	for (y = 0; y < sy; y++) {
		for (x = 0; x < sx; x++) {
			iy = y * dy;
			ix = x * dx;
			dest_buf[x + y * sx] = src_buf[round(ix) + (round(iy) * sx0)];
		}
	}
}

void aciResizeItem(double delta) {
	int x, y;
	invItem *p, *p0;
	unsigned char *buf;

	double dx, dy;

	p0 = NULL;

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM))
		return;
	p = vangers::legacy::act_int_dispatcher()->curItem;

	x = p->ScreenSizeX;
	y = p->ScreenSizeY;

	dy = (double)y * delta;
	dx = ((double)x * dy) / (double)y;
	x = round(dx);
	y = round(dy);

	if (x < 0 || y < 0)
		return;
	buf = new unsigned char[x * y];
	scale_bmp(x, y, p->ScreenSizeX, p->ScreenSizeY, buf, p->frame);
	delete p->frame;
	p->frame = (char *)buf;
	p->ScreenSizeX = x;
	p->ScreenSizeY = y;
	set_mouse_cursor((char *)buf, x, y);

	if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN)
		p0 = vangers::legacy::act_int_dispatcher()->get_iitem(p->ID);
	else
		p0 = vangers::legacy::act_int_dispatcher()->get_item(p->ID);

	if (p0) {
		p0->ScreenSizeX = x;
		p0->ScreenSizeY = y;
		p0->frame = (char *)buf;
	}
}
#endif

void aciFreeUVS(void) {
	// std::cout<<"aciFreeUVSList(GItem)"<<std::endl;
	if (vangers::legacy::g_item())
		aciFreeUVSList(vangers::legacy::g_item());
	// std::cout<<"aciFreeUVSList(GMechos)"<<std::endl;
	if (vangers::legacy::g_mechos())
		aciFreeUVSList(vangers::legacy::g_mechos());
	// std::cout<<"aciFreeUVSList(GGamer)"<<std::endl;
	if (vangers::legacy::g_gamer())
		aciFreeUVSList(vangers::legacy::g_gamer());
	// std::cout<<"aciFreeUVSList(GGamerMechos)"<<std::endl;
	if (vangers::legacy::g_gamer_mechos())
		aciFreeUVSList(vangers::legacy::g_gamer_mechos());
	// std::cout<<"aciFreeUVSList(GCharItem)"<<std::endl;
	if (GCharItem)
		aciFreeUVSList(GCharItem);
	// std::cout<<"aciFreeUVSList(GTreasureItem)"<<std::endl;
	if (vangers::legacy::g_treasure_item())
		aciFreeUVSList(vangers::legacy::g_treasure_item());

	vangers::legacy::g_item() = NULL;
	vangers::legacy::g_mechos() = NULL;
	vangers::legacy::g_gamer() = NULL;
	vangers::legacy::g_gamer_mechos() = NULL;
	GCharItem = NULL;
	vangers::legacy::g_treasure_item() = NULL;
}

void aciExitShop(void) {
	vangers::legacy::iscreen_dispatcher()->ret_val = 1;
	vangers::legacy::iscreen_dispatcher()->flags |= SD_EXIT;
}

void aciRedrawParamsPanel(int x, int y, int sx, int sy) {
	int col0, col1;
	InfoPanel *pl = vangers::legacy::act_int_dispatcher()->get_aci_info_panel(ACI_PARAMS_PANEL);
	if (!pl) {
		XGR_Rectangle(x, y, sx, sy, 0, 0, XGR_FILLED);
		return;
	}

	col0 = (vangers::legacy::cur_color_scheme()[FM_SELECT_START2] << 8) | vangers::legacy::cur_color_scheme()[FM_UNSELECT_START];
	col1 = (vangers::legacy::cur_color_scheme()[FM_SELECT_SIZE2] << 8) | vangers::legacy::cur_color_scheme()[FM_UNSELECT_SIZE];

	if (vangers::legacy::cur_luck() != vangers::legacy::prev_luck() || vangers::legacy::cur_dominance() != vangers::legacy::prev_dominance()) {
		pl->free_list();

		bool built = false;
#ifdef VANGERS_SCRIPTING
		// The overlay rows (labels, live values, blank separator and the
		// selected color at 100) come from ui/layouts/parameters_panel. Keep
		// the legacy InfoPanel pixels and fall back to the C++ rows when the
		// live module is unavailable.
		std::vector<uvsLiveUiLine> live_lines;
		if (uvsLiveParameterLines(vangers::legacy::cur_luck(), vangers::legacy::cur_dominance(), &live_lines)) {
			for (const uvsLiveUiLine &line : live_lines) {
				const std::string encoded = vangers::settings::utf8_to_cp866(line.text);
				pl->add_item(encoded.c_str(), -1, line.highlight ? (col0 | (col1 << 16)) : -1);
			}
			built = true;
		}
#endif
		if (!built) {
			pl->add_item(aciSTR_LUCK);
			aciXConv->init();
			*aciXConv <= vangers::legacy::cur_luck();
			if (vangers::legacy::cur_luck() < 100)
				pl->add_item(aciXConv->address());
			else
				pl->add_item(aciXConv->address(), -1, col0 | (col1 << 16));

			pl->add_item(" ");

			pl->add_item(aciSTR_DOMINANCE);
			aciXConv->init();
			*aciXConv <= vangers::legacy::cur_dominance();
			if (vangers::legacy::cur_dominance() < 100)
				pl->add_item(aciXConv->address());
			else
				pl->add_item(aciXConv->address(), -1, col0 | (col1 << 16));
		}
	}
	pl->PosX = x;
	pl->PosY = y;

	pl->SizeX = sx;
	pl->SizeY = sy;

	pl->flags |= IP_NO_REDRAW;

	pl->redraw();
}

void aciPutTreasureItem(void) {
	uvsActInt *p;
	if (!vangers::legacy::g_treasure_item())
		return;
	p = vangers::legacy::g_treasure_item();
	while (p) {
		vangers::legacy::ml_dispatcher()->curDataSet->put_item(p->type);
		p = (uvsActInt *)p->next;
	}
}

void aciStealItem(int type) {
	listElem *el;
	uvsActInt *u;
	invItem *p, *p1;
	if (!vangers::legacy::g_treasure_item())
		return;
	u = vangers::legacy::g_treasure_item();
	while (u) {
		if (u->type == type)
			break;
		u = (uvsActInt *)u->next;
	}
	if (!u)
		return;

	if (u->type == ACI_BOORAWCHIK)
		aciEscaveEmpty = 1;

	p = vangers::legacy::act_int_dispatcher()->get_iitem(u->type);
	p1 = vangers::legacy::act_int_dispatcher()->alloc_item();
	p->clone(p1);

	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		vangers::legacy::act_int_dispatcher()->flags ^= AS_INV_MOVE_ITEM;
		aciSell_Item(vangers::legacy::act_int_dispatcher()->curItem);
		vangers::legacy::act_int_dispatcher()->curItem = NULL;
	}

	vangers::legacy::act_int_dispatcher()->flags |= AS_INV_MOVE_ITEM;
	vangers::legacy::act_int_dispatcher()->curItem = p1;
	set_mouse_cursor(p1->frame, p1->ScreenSizeX, p1->ScreenSizeY);

	u->delink(vangers::legacy::g_treasure_item());

	el = (listElem *)vangers::legacy::g_gamer();
	u->link(el);
	vangers::legacy::g_gamer() = (uvsActInt *)el;
	p1->uvsDataPtr = u;
}

static std::string ShopParamField(const char *data, int offset) {
	if (data == nullptr) {
		return {};
	}
	const char *field = data + offset * ACI_MAX_PRM_LEN;
	std::size_t length = 0;
	while (length < ACI_MAX_PRM_LEN && field[length] != '\0') {
		++length;
	}
	return std::string(field, length);
}

void aciInitPricePanel(InfoPanel *ip, iListElement *p, int mode, int sell_mode) {
	invItem *it = nullptr;
	invMatrix *m = nullptr;
	uvsActInt *u = nullptr;

	int col = -1;

	ip->free_list();

	if (mode == MECHOS_MODE) {
		m = (invMatrix *)p;
		u = (uvsActInt *)m->uvsDataPtr;
	} else {
		it = (invItem *)p;
		u = (uvsActInt *)it->uvsDataPtr;
	}

#ifdef VANGERS_SCRIPTING
	// The row order, labels and stat selection live in ui/panels/shop_price.
	// ActInt still draws the InfoPanel; the original C++ rows are the fallback.
	uvsLiveShopPriceData data;
	data.mode = mode == MECHOS_MODE ? "mech" : "item";
	data.has_data = u != nullptr;
	data.sell = sell_mode != 0;
	data.world_unable = vangers::legacy::current_world_unable() != 0;
	if (mode == MECHOS_MODE) {
		data.kind = "mech";
		data.broken = (m->flags & IM_NOT_COMPLETE) != 0;
		if (m->mech_name != nullptr) {
			data.name = vangers::settings::cp866_to_utf8(m->mech_name);
		}
		if (m->pData != nullptr) {
			data.has_params = true;
			data.energy_shield = ShopParamField(m->pData, ACI_MECHOS_ENERGY_SHIELD);
			data.restoring_speed = ShopParamField(m->pData, ACI_MECHOS_RESTORING_SPEED);
			data.mechanic_armor = ShopParamField(m->pData, ACI_MECHOS_MECHANIC_ARMOR);
			data.velocity = ShopParamField(m->pData, ACI_MECHOS_VELOCITY);
			data.spiral_capacity = ShopParamField(m->pData, ACI_MECHOS_SPIRAL_CAPACITY);
			data.air_reserve = ShopParamField(m->pData, ACI_MECHOS_AIR_RESERVE);
		}
	} else {
		if (it->ID_ptr.size()) {
			data.name = vangers::settings::cp866_to_utf8(it->ID_ptr.c_str());
		}
		if (it->slotType == AS_WEAPON_SLOT || it->slotType == AS_TWEAPON_SLOT) {
			data.kind = "weapon";
		} else if (it->slotType == AS_DEVICE_SLOT) {
			data.kind = "device";
		} else {
			data.kind = "ammo";
		}
		if (it->pData != nullptr) {
			data.has_params = true;
			if (data.kind == "weapon") {
				data.damage = ShopParamField(it->pData, ACI_WEAPON_DAMAGE);
				data.load = ShopParamField(it->pData, ACI_WEAPON_LOAD);
				data.shots = ShopParamField(it->pData, ACI_WEAPON_SHOTS_SEC);
				data.burst = ShopParamField(it->pData, ACI_WEAPON_RANGE);
			} else if (data.kind == "device") {
				data.working_time = ShopParamField(it->pData, ACI_DEVICE_WORKING_TIME);
			} else {
				data.damage = ShopParamField(it->pData, ACI_AMMO_DAMAGE);
				data.in_pack = ShopParamField(it->pData, ACI_AMMO_IN_PACK);
			}
		}
	}
	if (u != nullptr) {
		data.price = u->price;
		data.sell_price = u->sell_price;
	}
	std::vector<uvsLiveUiLine> live_lines;
	if (uvsLiveShopPriceLines(data, &live_lines)) {
		const int highlight_color = vangers::legacy::cur_color_scheme()[FM_SELECT_COL];
		for (const uvsLiveUiLine &line : live_lines) {
			const std::string encoded = vangers::settings::utf8_to_cp866(line.text);
			ip->add_item(encoded.c_str(), -1, line.highlight ? highlight_color : col);
		}
		return;
	}
#endif

	if (mode == MECHOS_MODE) {
		if (m->mech_name)
			ip->add_item(m->mech_name, -1, vangers::legacy::cur_color_scheme()[FM_SELECT_COL]);

		if (m->flags & IM_NOT_COMPLETE)
			ip->add_item(aciSTR_BROKEN);
	} else {
		if (it->ID_ptr.size()) {
			ip->add_item(it->ID_ptr.c_str(), -1, vangers::legacy::cur_color_scheme()[FM_SELECT_COL]);
		}
	}

	if (!u)
		return;

	aciXConv->init();
	if (!vangers::legacy::current_world_unable()) {
		if (mode != MECHOS_MODE || !(m->flags & IM_NOT_COMPLETE)) {
			if (sell_mode)
				*aciXConv < aciSTR_PRICE <= u->sell_price < " $";
			else
				*aciXConv < aciSTR_PRICE <= u->price < " $";

			ip->add_item(aciXConv->address(), -1, col);
		}
	}

	if (mode == MECHOS_MODE) {
		m = (invMatrix *)p;
		if (!sell_mode && m->pData) {
			aciXConv->init();
			*aciXConv < aciSTR_ENERGY_SHIELD < " " <
				(m->pData + ACI_MECHOS_ENERGY_SHIELD * ACI_MAX_PRM_LEN);
			ip->add_item(aciXConv->address(), -1, col);

			aciXConv->init();
			*aciXConv < aciSTR_RESTORING_SPEED < " " <
				(m->pData + ACI_MECHOS_RESTORING_SPEED * ACI_MAX_PRM_LEN);
			ip->add_item(aciXConv->address(), -1, col);

			aciXConv->init();
			*aciXConv < aciSTR_MECHANIC_ARMOR < " " <
				(m->pData + ACI_MECHOS_MECHANIC_ARMOR * ACI_MAX_PRM_LEN) < " " < aciSTR_VELOCITY <
				" " < (m->pData + ACI_MECHOS_VELOCITY * ACI_MAX_PRM_LEN);
			ip->add_item(aciXConv->address(), -1, col);

			aciXConv->init();
			*aciXConv < aciSTR_SPIRAL_CAPACITY < " " <
				(m->pData + ACI_MECHOS_SPIRAL_CAPACITY * ACI_MAX_PRM_LEN);
			ip->add_item(aciXConv->address(), -1, col);

			aciXConv->init();
			*aciXConv < aciSTR_AIR_RESERVE < " " <
				(m->pData + ACI_MECHOS_AIR_RESERVE * ACI_MAX_PRM_LEN);
			ip->add_item(aciXConv->address(), -1, col);
		}
	} else {
		it = (invItem *)p;
		if (it->pData && !sell_mode) {
			if (it->slotType == AS_WEAPON_SLOT || it->slotType == AS_TWEAPON_SLOT) {
				aciXConv->init();
				*aciXConv < aciSTR_DAMAGE < " " < (it->pData + ACI_WEAPON_DAMAGE * ACI_MAX_PRM_LEN);
				ip->add_item(aciXConv->address(), -1, col);

				if (!vangers::legacy::current_world_unable()) {
					aciXConv->init();
					*aciXConv < aciSTR_LOAD < " " < (it->pData + ACI_WEAPON_LOAD * ACI_MAX_PRM_LEN);
					ip->add_item(aciXConv->address(), -1, col);
				}

				aciXConv->init();
				*aciXConv < aciSTR_SHOTS < " " <
					(it->pData + ACI_WEAPON_SHOTS_SEC * ACI_MAX_PRM_LEN);
				ip->add_item(aciXConv->address(), -1, col);

				aciXConv->init();
				*aciXConv < aciSTR_BURST < " " < (it->pData + ACI_WEAPON_RANGE * ACI_MAX_PRM_LEN);
				ip->add_item(aciXConv->address(), -1, col);
			} else {
				if (it->slotType == AS_DEVICE_SLOT) {
					if (!vangers::legacy::current_world_unable()) {
						aciXConv->init();
						*aciXConv < aciSTR_WORKING_TIME < " " <
							(it->pData + ACI_DEVICE_WORKING_TIME * ACI_MAX_PRM_LEN) <
							aciSTR_SECONDS;
						ip->add_item(aciXConv->address(), -1, col);
					}
				} else {
					aciXConv->init();
					*aciXConv < aciSTR_DAMAGE < " " <
						(it->pData + ACI_AMMO_DAMAGE * ACI_MAX_PRM_LEN);
					ip->add_item(aciXConv->address(), -1, col);

					aciXConv->init();
					*aciXConv < aciSTR_IN_PACK < " " <
						(it->pData + ACI_AMMO_IN_PACK * ACI_MAX_PRM_LEN);
					ip->add_item(aciXConv->address(), -1, col);
				}
			}
		}
	}
}

#define ACI_RACING_X 70
#define ACI_RACING_Y 70

#define ACI_RACING2_X 70
#define ACI_RACING2_Y 70

#define ACI_RACING_X_H 80
#define ACI_RACING_Y_H 80

#define ACI_RACING2_X_H 80
#define ACI_RACING2_Y_H 80

#define ACI_RACING_FONT 7
#define ACI_RACING_COL 103
#define ACI_RACING_COL2 111

void aciShowRacingPlace(void) {
	int x, y, dx;
	aciXConv->init();
	*aciXConv < vangers::legacy::cur_race_type() < " ";

	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_FULLSCR)) {
		if (actintLowResFlag) {
			x = vangers::legacy::act_int_dispatcher()->curIbs->PosX + ACI_RACING_X;
			y = vangers::legacy::act_int_dispatcher()->curIbs->PosY + ACI_RACING_Y;
		} else {
			x = vangers::legacy::act_int_dispatcher()->curIbs->PosX + ACI_RACING_X_H;
			y = vangers::legacy::act_int_dispatcher()->curIbs->PosY + ACI_RACING_Y_H;
		}

		y = XGR_MAXY - y;
	} else {
		if (actintLowResFlag) {
			x = ACI_RACING2_X;
			y = ACI_RACING2_Y;
		} else {
			x = ACI_RACING2_X_H;
			y = ACI_RACING2_Y_H;
		}

		y = XGR_MAXY - y;
	}

	aOutStr(x, y, ACI_RACING_FONT, ACI_RACING_COL, (unsigned char *)aciXConv->address(), 1);

	dx = aStrLen((unsigned char *)aciXConv->address(), ACI_RACING_FONT, 1);
	aciXConv->init();
	*aciXConv < vangers::legacy::cur_race_info();
	aOutStr(x + dx, y, ACI_RACING_FONT, ACI_RACING_COL2, (unsigned char *)aciXConv->address(), 1);
}

void aciPrepareText(char *ptr) {
	int sz = strlen(ptr);
	vangers::legacy::act_int_dispatcher()->ScrTextData->alloc(ptr, sz);
	vangers::legacy::act_int_dispatcher()->send_event(ActIntAction::show_text);
}

void aciAutoSave(void) {
	if (vangers::legacy::network_on() || vangers::legacy::act_int_dispatcher()->curLocData->WorldID == XPLO_ID)
		return;

	aciAutoSaveFlag = 1;
	acsSaveData();
}

#ifdef _DEMO_
void aciTheEnd(void) {
	vangers::legacy::game_quant_return_value() = RTO_LOADING3_ID;
	aciCompleteGameFlag = 1;
}
#endif

void aciDropMoveItem(void) {
	if (vangers::legacy::act_int_dispatcher()->flags & AS_INV_MOVE_ITEM) {
		aciUpdateScreenMousePoint(vangers::legacy::mouse_x(), vangers::legacy::mouse_y());
		aciSendEvent2itmdsp(ACI_DROP_ITEM, vangers::legacy::act_int_dispatcher()->curItem->item_ptr);
		vangers::legacy::act_int_dispatcher()->flags &= ~AS_INV_MOVE_ITEM;
		vangers::legacy::act_int_dispatcher()->free_item(vangers::legacy::act_int_dispatcher()->curItem);
	}
}

// Old cheat strings are kept decodable, but disabled by default.
static const int aciCheatsTemporarilyEnabled = 0;

static int aciCheatKeyToChar(int key) {
	if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z)
		return 'a' + key - SDL_SCANCODE_A;
	if (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_9)
		return '1' + key - SDL_SCANCODE_1;
	if (key == SDL_SCANCODE_0)
		return '0';
	if (key == SDL_SCANCODE_MINUS)
		return '-';
	return 0;
}

// znfo key handler
void aciCHandler(int key) {
	int code = 0, cr;
	if (!aciCheatsTemporarilyEnabled)
		return;
	if (vangers::legacy::network_on() || key > 256 || key <= 0)
		return;

	key = aciCheatKeyToChar(key);
	if (!key) {
		if (aciTreeData)
			aciTreeData->reset();
		return;
	}

	if (aciTreeData) {
		code = aciTreeData->quant(key);
	}
	switch (code << vangers::legacy::network_on()) {
	case ACI_ADD_BEEBOS:
		cr = aciGetCurCredits();
		cr += 50000;
		aciUpdateCurCredits(cr);
		if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
			SetWorldBeebos(cr);
		aciTreeData->reset();
		SOUND_DROP();
		break;
	case ACI_ADD_LUCK:
		uvsChangeLuck();
		aciTreeData->reset();
		SOUND_DROP();
		break;
	case ACI_ADD_DOMINANCE:
		uvsChangeDominance();
		aciTreeData->reset();
		SOUND_DROP();
		break;
	case ACI_ADD_KEYS:
		aciOpenWorldLink(1, 0);
		aciOpenWorldLink(1, 3);
		aciOpenWorldLink(1, 2);
		aciOpenWorldLink(1, 4);

		aciOpenWorldLink(0, 6);

		aciOpenWorldLink(3, 8);

		aciOpenWorldLink(2, 9);
		aciOpenWorldLink(2, 5);

		aciOpenWorldLink(7, 7);
		aciPrepareWorldsMenu();
		aciTreeData->reset();
		SOUND_DROP();
		break;
	case ACI_COMPLETE_TABUTASK:
		aciCompleteTabutask();
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK01:
		aciAddTabutask(1);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK02:
		aciAddTabutask(2);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK03:
		aciAddTabutask(3);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK04:
		aciAddTabutask(4);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK05:
		aciAddTabutask(5);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK06:
		aciAddTabutask(6);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK07:
		aciAddTabutask(7);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK08:
		aciAddTabutask(8);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK09:
		aciAddTabutask(9);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK10:
		aciAddTabutask(10);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK11:
		aciAddTabutask(11);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK12:
		aciAddTabutask(12);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK13:
		aciAddTabutask(13);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK14:
		aciAddTabutask(14);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK15:
		aciAddTabutask(15);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK16:
		aciAddTabutask(16);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK17:
		aciAddTabutask(17);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK18:
		aciAddTabutask(18);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK19:
		aciAddTabutask(19);
		aciTreeData->reset();
		break;
	case ACI_ADD_TABUTASK20:
		aciAddTabutask(20);
		aciTreeData->reset();
		break;
	case ACI_TELEPORT_G:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 0);
		}
		break;
	case ACI_TELEPORT_F:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 1);
		}
		break;
	case ACI_TELEPORT_N:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 2);
		}
		break;
	case ACI_TELEPORT_X:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 3);
		}
		break;
	case ACI_TELEPORT_B:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 4);
		}
		break;
	case ACI_TELEPORT_K:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 6);
		}
		break;
	case ACI_TELEPORT_T:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 7);
		}
		break;
	case ACI_TELEPORT_H:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 8);
		}
		break;
	case ACI_TELEPORT_W:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 11);
		}
		break;
	case ACI_TELEPORT_A:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			aci_SendEvent(EV_TELEPORT, 12);
		}
		break;
	case ACI_END_GAME0:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			XpeditionOFF(GAME_OVER_INFERNAL_LOCKED);
		}
		break;
	case ACI_END_GAME1:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			XpeditionOFF(GAME_OVER_SPOBS_LOCKED);
		}
		break;
	case ACI_END_GAME2:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			XpeditionOFF(GAME_OVER_ALL_LOCKED);
		}
		break;
	case ACI_END_GAME3:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			XpeditionOFF(GAME_OVER_LUCKY);
		}
		break;
	case ACI_CHANGE_CYCLE:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			uvsChangeCycle();
		}
		break;
	case ACI_REPAIR:
		if (!vangers::legacy::act_int_log()) {
			SOUND_DROP();
			FakeOfMight();
		}
		break;
	}
}

void aciPutBufSpr(
	int x,
	int y,
	int sx,
	int sy,
	int bsx,
	void *src,
	void *dest,
	int col,
	int col_sz
) {
	int i, j, dest_index, src_index;
	unsigned src_col;
	unsigned char *src_buf, *dest_buf;

	dest_index = x + y * bsx;
	src_index = 0;

	src_buf = (unsigned char *)src;
	dest_buf = (unsigned char *)dest;

	if (!col_sz) {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				src_col = src_buf[src_index + j];
				if (src_col)
					dest_buf[dest_index + j] = col + src_col;
			}
			dest_index += bsx;
			src_index += sx;
		}
	} else {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				src_col = src_buf[src_index + j];
				if (src_col)
					dest_buf[dest_index + j] = col + (src_col >> col_sz);
			}
			dest_index += bsx;
			src_index += sx;
		}
	}
}

void aPutChar32(int x, int y, int font, int color, int color_size, int str, int bsx, void *buf) {
	aciXConv->init();
	*aciXConv < (char)str < "\0";

	aPutStr32(x, y, font, color, color_size, aciXConv->address(), bsx, buf, 0);
}

void aOutText32(int x, int y, int color, void *text, int font, int hspace, int vspace) {
	int s, xs, ys, offs = 0, sz = strlen((char *)text), X = 0, Y = 0;
	int color_size, chr;

	unsigned char *str_buf;

	if (aScrFonts32[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	color_size = (color >> 16) & 0xFF;
	color &= 0xFFFF;

	unsigned char *p = aScrFonts32[font]->data;
	xs = aScrFonts32[font]->SizeX;
	ys = aScrFonts32[font]->SizeY;

	str_buf = (unsigned char *)text;

	X = x;
	Y = y;

	for (s = 0; s < sz; s++) {
		chr = str_buf[s];
		if (chr != '\n') {
			if (chr != '\r') {
				X -= aScrFonts32[font]->LeftOffs[chr];
				offs = xs * ys * chr;
				aciPutSpr32(X, Y, xs, ys, p + offs, color, color_size);
				X += xs + hspace - aScrFonts32[font]->RightOffs[chr];
			}
		} else {
			X = x;
			Y += ys + vspace;
		}
	}
}

void aOutText32clip(int x, int y, int color, void *text, int font, int hspace, int vspace) {
	int s, xs, ys, offs = 0, sz = strlen((char *)text), X = 0, Y = 0;
	int color_size, chr;

	unsigned char *str_buf;

	if (aScrFonts32[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	color_size = (color >> 16) & 0xFF;
	color &= 0xFFFF;

	unsigned char *p = aScrFonts32[font]->data;
	xs = aScrFonts32[font]->SizeX;
	ys = aScrFonts32[font]->SizeY;

	str_buf = (unsigned char *)text;

	X = x;
	Y = y;

	for (s = 0; s < sz; s++) {
		chr = str_buf[s];
		if (chr != '\n') {
			if (chr != '\r') {
				X -= aScrFonts32[font]->LeftOffs[chr];
				offs = xs * ys * chr;
				aciPutSpr32clip(X, Y, xs, ys, p + offs, color, color_size);
				X += xs + hspace - aScrFonts32[font]->RightOffs[chr];
			}
		} else {
			X = x;
			Y += ys + vspace;
		}
	}
}

int aTextWidth32(void *text, int font, int hspace) {
	int s, xs, ys, sz = strlen((char *)text), chr;
	int len = 0, max_len = 0;

	unsigned char *str_buf;

	if (aScrFonts32[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	xs = aScrFonts32[font]->SizeX;
	ys = aScrFonts32[font]->SizeY;

	str_buf = (unsigned char *)text;

	for (s = 0; s < sz; s++) {
		chr = str_buf[s];
		if (chr != '\n') {
			if (chr != '\r') {
				len += xs + hspace - aScrFonts32[font]->RightOffs[chr] -
					   aScrFonts32[font]->LeftOffs[chr];
			}
		} else {
			if (len > max_len)
				max_len = len;
			len = 0;
		}
	}
	if (len > max_len)
		max_len = len;
	return max_len;
}

int aTextHeight32(void *text, int font, int vspace) {
	int s, xs, ys, sz = strlen((char *)text), chr;
	int len = 0;

	unsigned char *str_buf;

	if (aScrFonts32[font] == NULL)
		ErrH.Abort("MISSING FONT...");

	xs = aScrFonts32[font]->SizeX;
	ys = aScrFonts32[font]->SizeY;

	str_buf = (unsigned char *)text;

	len = ys + vspace;

	for (s = 0; s < sz; s++) {
		chr = str_buf[s];
		if (chr == '\n') {
			len += ys + vspace;
		}
	}
	return len;
}

void aciPutSpr32(int x, int y, int sx, int sy, void *buf, int col, int col_sz) {
	int i, j, index = 0;
	unsigned cl;
	unsigned char *p = (unsigned char *)buf;

	if (col_sz) {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				cl = p[index];
				cl >>= col_sz;
				if (cl)
					XGR_SetPixelFast(x + j, y + i, col + cl);
				index++;
			}
		}
	} else {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				cl = p[index];
				if (cl)
					XGR_SetPixelFast(x + j, y + i, col + cl);
				index++;
			}
		}
	}
}

void aciPutSpr32clip(int x, int y, int sx, int sy, void *buf, int col, int col_sz) {
	int i, j, index = 0;
	unsigned cl;
	unsigned char *p = (unsigned char *)buf;

	if (col_sz) {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				cl = p[index];
				cl >>= col_sz;
				if (cl)
					XGR_SetPixel(x + j, y + i, col + cl);
				index++;
			}
		}
	} else {
		for (i = 0; i < sy; i++) {
			for (j = 0; j < sx; j++) {
				cl = p[index];
				if (cl)
					XGR_SetPixel(x + j, y + i, col + cl);
				index++;
			}
		}
	}
}

void acsCompressData(char *p) {
	int len, time_len, flags, sz, data;
	unsigned long dest_sz, src_sz;
	XStream fh;

	char *header, *src_buf, *dest_buf;

	fh.open(p, XS_IN);
	sz = fh.size();
	fh > len;

	time_len = (len >> 16) & 0xFF;
	flags = (len >> 24) & 0xFF;
	len &= 0xFF;

	if (flags & ACI_SAVE_COMPRESSED) {
		fh.close();
		return;
	}

	dest_sz = src_sz = sz - time_len - len - sizeof(int);
	dest_sz *= 2;
	header = new char[len + time_len];
	src_buf = new char[src_sz];
	dest_buf = new char[dest_sz];

	fh.read(header, len + time_len);
	fh.read(src_buf, src_sz);
	fh.close();

	// std::cout<<"compress src_sz:"<<src_sz<<std::endl;
	// dest_sz = ZIP_compress(dest_buf,src_sz,src_buf,src_sz);
	/* ZLIB realization (stalkerg)*/
	dest_buf[0] = (char)(8 & 0xFF); // 8 it is DEFLATE method
	dest_buf[1] = (char)((8 >> 8) & 0xFF);
	*(unsigned int *)(dest_buf + 2) = (unsigned int)src_sz;
	dest_sz -= 2 + 4;
	int stat =
		compress((Bytef *)(dest_buf + 2 + 4), (uLongf *)&(dest_sz), (Bytef *)src_buf, src_sz);
	dest_sz += 2 + 4;
	switch (stat) {
	// case Z_OK: std::cout<<"Compress ok."<<std::endl; break;
	case Z_MEM_ERROR:
		std::cout << "not enough memory." << std::endl;
		break;
	case Z_BUF_ERROR:
		std::cout << "not enough room in the output buffer." << std::endl;
		break;
	};
	// std::cout<<"compress dest_sz:"<<dest_sz<<std::endl;
	flags |= ACI_SAVE_COMPRESSED;
	data = len | ((time_len | (flags << 8)) << 16);

	fh.open(p, XS_OUT);
	fh < data;

	fh.write(header, len + time_len);
	fh.write(dest_buf, dest_sz);
	fh.close();

	delete[] header;
	delete[] src_buf;
	delete[] dest_buf;
}

void acsDecompressData(char *p) {
	int len, time_len, flags, sz, data;
	XStream fh;
	unsigned long dest_sz, src_sz;
	char *header, *src_buf, *dest_buf;

	fh.open(p, XS_IN);
	sz = fh.size();
	fh > len;

	time_len = (len >> 16) & 0xFF;
	flags = (len >> 24) & 0xFF;
	len &= 0xFF;

	if (!(flags & ACI_SAVE_COMPRESSED)) {
		fh.close();
		return;
	}

	src_sz = sz - time_len - len - sizeof(int);
	header = new char[len + time_len];
	src_buf = new char[src_sz];

	fh.read(header, len + time_len);
	fh.read(src_buf, src_sz);
	fh.close();

	// dest_sz = ZIP_GetExpandedSize(src_buf);
	dest_sz = *(unsigned int *)(src_buf + 2) + 12; //+12 for size need for zlib
	dest_buf = new char[dest_sz];

	// ZIP_expand(dest_buf,dest_sz,src_buf,src_sz);
	/* ZLIB realisation (stalkerg)*/
	if (*(short *)(src_buf)) { // if label = 0 not compress
		// std::cout<<"acsDecompressData DeCompress "<<p<<" file."<<std::endl;
		int stat = uncompress(
			(Bytef *)dest_buf, (uLongf *)&dest_sz, (Bytef *)(src_buf + 2 + 4), src_sz - 2 - 4
		);
		switch (stat) {
		// case Z_OK: std::cout<<"DeCompress ok."<<std::endl; break;
		case Z_MEM_ERROR:
			std::cout << "not enough memory." << std::endl;
			break;
		case Z_BUF_ERROR:
			std::cout << "not enough room in the output buffer." << std::endl;
			break;
		case Z_DATA_ERROR:
			std::cout << "error data." << std::endl;
			break;
		};
	} else {
		memcpy(dest_buf, src_buf + 2 + 4, (unsigned)(src_sz - 2 - 4));
	}

	flags &= ~ACI_SAVE_COMPRESSED;
	data = len | ((time_len | (flags << 8)) << 16);

	fh.open(p, XS_OUT);
	fh < data;

	fh.write(header, len + time_len);
	fh.write(dest_buf, dest_sz);
	fh.close();

	delete[] header;
	delete[] src_buf;
	delete[] dest_buf;
}

void aciSetRedraw(void) {
	vangers::legacy::act_int_dispatcher()->flags &= ~AS_FULL_REDRAW;
	vangers::legacy::prev_jump_count() = -1;
}

void aciInitStrings(void) {
	if (lang() != RUSSIAN) {
		aciSTR_ON = aciSTR_ON1;
		aciSTR_OFF = aciSTR_OFF1;
		aciSTR_DAY = aciSTR_DAY1;
		aciSTR_UNDEFINED_PRICE = aciSTR_UNDEFINED_PRICE1;
		aciSTR_PRICE = aciSTR_PRICE1;
		aciSTR_EMPTY_SLOT = aciSTR_EMPTY_SLOT1;
		aciSTR_UNNAMED_SAVE = aciSTR_UNNAMED_SAVE1;
		aciSTR_AUTOSAVE = aciSTR_AUTOSAVE1;
		aciSTR_WINS = aciSTR_WINS1;
		aciSTR_LOSSES = aciSTR_LOSSES1;
		aciSTR_LUCK = aciSTR_LUCK1;
		aciSTR_DOMINANCE = aciSTR_DOMINANCE1;
		aciSTR_BROKEN = aciSTR_BROKEN1;
		aciSTR_ENERGY_SHIELD = aciSTR_ENERGY_SHIELD1;
		aciSTR_RESTORING_SPEED = aciSTR_RESTORING_SPEED1;
		aciSTR_MECHANIC_ARMOR = aciSTR_MECHANIC_ARMOR1;
		aciSTR_VELOCITY = aciSTR_VELOCITY1;
		aciSTR_SPIRAL_CAPACITY = aciSTR_SPIRAL_CAPACITY1;
		aciSTR_AIR_RESERVE = aciSTR_AIR_RESERVE1;
		aciSTR_DAMAGE = aciSTR_DAMAGE1;
		aciSTR_LOAD = aciSTR_LOAD1;
		aciSTR_SHOTS = aciSTR_SHOTS1;
		aciSTR_BURST = aciSTR_BURST1;
		aciSTR_WORKING_TIME = aciSTR_WORKING_TIME1;
		aciSTR_SECONDS = aciSTR_SECONDS1;
		aciSTR_IN_PACK = aciSTR_IN_PACK1;
		aciSTR_NO_CASH = aciSTR_NO_CASH1;
		aciSTR_PICKUP_ITEMS_OFF = aciSTR_PICKUP_ITEMS_OFF1;
		aciSTR_PICKUP_WEAPONS_OFF = aciSTR_PICKUP_WEAPONS_OFF1;
		aciSTR_PutThis = aciSTR_PutThis1;
		aciSTR_Ware1 = aciSTR_Ware11;
		aciSTR_Ware2 = aciSTR_Ware21;
		aciSTR_Checkpoints = aciSTR_Checkpoints1;

		aciSTR_RESTRICTIONS = aciSTR_RESTRICTIONS1;
		aciSTR_STATISTICS = aciSTR_STATISTICS1;
		aciSTR_MINUTES = aciSTR_MINUTES1;
	} else {
		aciSTR_ON = aciSTR_ON2;
		aciSTR_OFF = aciSTR_OFF2;
		aciSTR_DAY = aciSTR_DAY2;
		aciSTR_UNDEFINED_PRICE = aciSTR_UNDEFINED_PRICE2;
		aciSTR_PRICE = aciSTR_PRICE2;
		aciSTR_EMPTY_SLOT = aciSTR_EMPTY_SLOT2;
		aciSTR_UNNAMED_SAVE = aciSTR_UNNAMED_SAVE2;
		aciSTR_AUTOSAVE = aciSTR_AUTOSAVE2;
		aciSTR_WINS = aciSTR_WINS2;
		aciSTR_LOSSES = aciSTR_LOSSES2;
		aciSTR_LUCK = aciSTR_LUCK2;
		aciSTR_DOMINANCE = aciSTR_DOMINANCE2;
		aciSTR_BROKEN = aciSTR_BROKEN2;
		aciSTR_ENERGY_SHIELD = aciSTR_ENERGY_SHIELD2;
		aciSTR_RESTORING_SPEED = aciSTR_RESTORING_SPEED2;
		aciSTR_MECHANIC_ARMOR = aciSTR_MECHANIC_ARMOR2;
		aciSTR_VELOCITY = aciSTR_VELOCITY2;
		aciSTR_SPIRAL_CAPACITY = aciSTR_SPIRAL_CAPACITY2;
		aciSTR_AIR_RESERVE = aciSTR_AIR_RESERVE2;
		aciSTR_DAMAGE = aciSTR_DAMAGE2;
		aciSTR_LOAD = aciSTR_LOAD2;
		aciSTR_SHOTS = aciSTR_SHOTS2;
		aciSTR_BURST = aciSTR_BURST2;
		aciSTR_WORKING_TIME = aciSTR_WORKING_TIME2;
		aciSTR_SECONDS = aciSTR_SECONDS2;
		aciSTR_IN_PACK = aciSTR_IN_PACK2;
		aciSTR_NO_CASH = aciSTR_NO_CASH2;
		aciSTR_PICKUP_ITEMS_OFF = aciSTR_PICKUP_ITEMS_OFF2;
		aciSTR_PICKUP_WEAPONS_OFF = aciSTR_PICKUP_WEAPONS_OFF2;
		aciSTR_PutThis = aciSTR_PutThis2;
		aciSTR_Ware1 = aciSTR_Ware12;
		aciSTR_Ware2 = aciSTR_Ware22;
		aciSTR_Checkpoints = aciSTR_Checkpoints2;

		aciSTR_RESTRICTIONS = aciSTR_RESTRICTIONS2;
		aciSTR_STATISTICS = aciSTR_STATISTICS2;
		aciSTR_MINUTES = aciSTR_MINUTES2;
	}
}

char *aciGetItemEscave(int p2) {
	int id;
	aciLocationInfo *locData;
	char *ptr = uvsGetNameByID(p2 & 0x0000FFFF, id);

	id = vangers::legacy::act_int_dispatcher()->get_locdata_id(ptr);
	locData = vangers::legacy::act_int_dispatcher()->get_locdata(id);
	if (locData)
		return locData->nameID2;
	else
		return NULL; // NEED SEE!!! ""
}

void aciReadItmText(void) {
	invItem *p;
	p = aciItmTextQueue[aciItmTextQueueCur];
	aciItmTextQueueCur++;
	if (aciItmTextQueueCur >= aciItmTextQueueSize)
		aciItmTextQueueCur = aciItmTextQueueSize = 0;
	if (p && p->evAction != ActIntAction::none)
		vangers::legacy::act_int_dispatcher()->send_event(p->evAction, 0, p->item_ptr);
}

void aciInitItmTextQueue(void) {
	int i;
	invItem *p;
	for (i = 0; i < ACI_ITEM_QUEUE_MAX; i++) {
		aciItmTextQueue[i] = NULL;
	}
	aciItmTextQueueSize = aciItmTextQueueCur = 0;

	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	while (p) {
		if (aciItmTextQueueSize < ACI_ITEM_QUEUE_MAX && p->ID == ACI_TABUTASK &&
			(p->flags & INV_ITEM_NEW)) {
			aciItmTextQueue[aciItmTextQueueSize] = p;
			aciItmTextQueueSize++;
		}
		p = (invItem *)p->prev;
	}
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	while (p) {
		if (aciItmTextQueueSize < ACI_ITEM_QUEUE_MAX &&
			(p->ID == ACI_ELEEPOD || p->ID == ACI_BEEBOORAT || p->ID == ACI_ZEEX) &&
			(p->flags & INV_ITEM_NEW)) {
			aciItmTextQueue[aciItmTextQueueSize] = p;
			aciItmTextQueueSize++;
		}
		p = (invItem *)p->prev;
	}
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	while (p) {
		p->flags &= ~INV_ITEM_NEW;
		p = (invItem *)p->prev;
	}
}

void aciAddTabutask(int num) {
	invItem *p;
	uvsActInt *u;
	listElem *el = (listElem *)vangers::legacy::g_item();
	if (!(vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN))
		return;

	p = vangers::legacy::act_int_dispatcher()->get_iitem(ACI_TABUTASK);
	if (p->uvsDataPtr) {
		u = (uvsActInt *)p->uvsDataPtr;
	} else {
		u = new uvsActInt;
		u->type = ACI_TABUTASK;
		p->uvsDataPtr = u;

		u->link(el);
		vangers::legacy::g_item() = (uvsActInt *)el;
	}
	uvsTabuCreate(u, num);
	SOUND_DROP();
}

void aciCompleteTabutask(void) {
	invItem *p;
	if (!vangers::legacy::act_int_dispatcher()->curMatrix)
		return;
	p = (invItem *)vangers::legacy::act_int_dispatcher()->curMatrix->items->last;
	while (p) {
		if (p->ID == ACI_TABUTASK) {
			if (vangers::legacy::act_int_dispatcher()->flags & AS_ISCREEN) {
				if (p->uvsDataPtr)
					uvsTabuComplete(((uvsActInt *)p->uvsDataPtr)->param2);
			} else {
				if (p->item_ptr)
					uvsTabuComplete(p->item_ptr->data1);
			}
			SOUND_DROP();
			return;
		}
		p = (invItem *)p->prev;
	}
}

void aciRemoveUvsItem(uvsActInt *ptr) {
	switch (ptr->type) {
	case ACI_PROTRACTOR:
	case ACI_MECHANIC_MESSIAH:
	case ACI_FUNCTION83:
	case ACI_SPUMMY:
	case ACI_BOOT_SECTOR:
	case ACI_PEELOT:
	case ACI_LEEPURINGA:
	case ACI_SANDOLL_PART1:
	case ACI_SANDOLL_PART2:
	case ACI_LAST_MOGGY_PART1:
	case ACI_LAST_MOGGY_PART2:
	case ACI_QUEEN_FROG_PART1:
	case ACI_QUEEN_FROG_PART2:
	case ACI_LAWN_MOWER_PART1:
	case ACI_LAWN_MOWER_PART2:
	case ACI_WORMASTER_PART1:
	case ACI_WORMASTER_PART2:
	case ACI_PALOCHKA:
	case ACI_PIPKA:
	case ACI_NOBOOL:
	case ACI_BOORAWCHIK:
	case ACI_PEREPONKA:
	case ACI_ZEEFICK:
		return;
	default:
		ptr->delink(vangers::legacy::g_item());
		delete ptr;
		break;
	}
}

void aciVMapPrepare(void) {
	vangers::legacy::act_int_dispatcher()->curLocData->init_map_data();
}

void aciInitEndGame(int id) {
	char *ptr;
	ShowImageRTO *p = (ShowImageRTO *)xtGetRuntimeObject(RTO_SHOW_IMAGE_ID);
	LoadingRTO3 *lp = (LoadingRTO3 *)xtGetRuntimeObject(RTO_LOADING3_ID);

	//	int sz;
	//	XStream fh;

	if (!aciImgText) {
		aciImgText = new aciScreenText;
		aciImgText->MaxStrLen = 55;
		aciImgText->MaxPageStr = 19;
		aciImgText->color = 239 | (1 << 16);
		aciImgText->DeltaY = -2;
		aciImgText->font = 3;
	}
	switch (vangers::legacy::game_over_id()) {
	case GAME_OVER_EXPLOSION:
		if (lang() == RUSSIAN)
			p->SetName("img/img7.bmp");
		else
			p->SetName("img/img0.bmp");

		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_INFERNAL_LOCKED:
		p->SetName("img/img1.bmp");
		ptr = dgD->getInvText(DG_FINAL, 3);
		if (ptr) {
			aciImgText->alloc(ptr, strlen(ptr));
			p->SetFlag(0, IMG_RTO_SHOW_TEXT | IMG_RTO_KEEP_IMAGE);
		}
		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_SPOBS_LOCKED:
		p->SetName("img/img2.bmp");
		ptr = dgD->getInvText(DG_FINAL, 4);
		if (ptr) {
			aciImgText->alloc(ptr, strlen(ptr));
			p->SetFlag(0, IMG_RTO_SHOW_TEXT | IMG_RTO_KEEP_IMAGE);
		}
		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_ALL_LOCKED:
		p->SetName("img/img3.bmp");
		ptr = dgD->getInvText(DG_FINAL, 5);
		if (ptr) {
			aciImgText->alloc(ptr, strlen(ptr));
			p->SetFlag(0, IMG_RTO_SHOW_TEXT | IMG_RTO_KEEP_IMAGE);
		}
		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_LUCKY:
		p->SetName("img/img4.bmp");
		ptr = dgD->getInvText(DG_FINAL, 2);
		if (ptr) {
			aciImgText->alloc(ptr, strlen(ptr));
			p->SetFlag(0, IMG_RTO_SHOW_TEXT | IMG_RTO_KEEP_IMAGE);
		}
		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_LAMPASSO:
		p->SetName("img/img5.bmp");
		ptr = dgD->getInvText(DG_FINAL, 1);
		if (ptr) {
			aciImgText->alloc(ptr, strlen(ptr));
			p->SetFlag(0, IMG_RTO_SHOW_TEXT | IMG_RTO_KEEP_IMAGE);
		}
		p->SetFlag(0, IMG_RTO_CDTRACK_TIME);
		break;
	case GAME_OVER_ABORT:
		lp->SetNext(RTO_MAIN_MENU_ID);
		break;
	case GAME_OVER_NETWORK:
		iMultiFlag = 1;
		lp->SetNext(RTO_MAIN_MENU_ID);
		break;
	default:
		lp->SetNext(RTO_MAIN_MENU_ID);
		break;
	}
	p->SetFlag(0, IMG_RTO_CD_IMAGE);
	vangers::legacy::game_over_id() = 0;
}

int aciTextQuant(void) {
	int ret = 0;
	ShowImageRTO *p = (ShowImageRTO *)xtGetRuntimeObject(RTO_SHOW_IMAGE_ID);

	if (aciImgText->flags & ACI_TEXT_INIT) {
		ret = 0;
		if (ShowImageMouseFlag || ShowImageKeyFlag) {
			if (aciImgText->flags & ACI_TEXT_END)
				ret = 1;
			else {
				aciImgText->NextPage();
				if (aciImgText->flags & ACI_TEXT_END) {
					if (p->imageData) {
						XGR_PutSpr(0, 0, p->imageSX, p->imageSY, p->imageData, XGR_BLACK_FON);
					} else {
						XGR_Fill(0);
					}
					XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
				}
			}

			ShowImageMouseFlag = ShowImageKeyFlag = 0;
		}
		aciImgText->Quant();
		if (!(aciImgText->flags & ACI_TEXT_REDRAW)) {
			if (p->imageData) {
				XGR_PutSpr(0, 0, p->imageSX, p->imageSY, p->imageData, XGR_BLACK_FON);
			} else {
				XGR_Fill(0);
			}
			aciImgText->redraw();
			XGR_Flush(0, 0, XGR_MAXX, XGR_MAXY);
		}
	} else {
		if (ShowImageMouseFlag || ShowImageKeyFlag)
			ret = 1;
	}
	return ret;
}

void aciPrepareScreenText(char *ptr, int sz, int max_len) {
	int i, offs_start, offs_end, offs;

	//	  XStream fh("text0.dat",XS_OUT);
	//	  fh.write(ptr,sz);
	//	  fh.close();

	offs_start = offs_end = 0;
	while (offs_start < sz - 1) {
		while (ptr[offs_end] != '\n') {
			offs_end++;
			if (offs_end >= sz) {
				offs_end = sz - 1;
				break;
			}
		}
		if (offs_end - offs_start > max_len) {
			offs = offs_start + max_len;
			for (i = 0; i < max_len; i++) {
				if (ptr[offs] == ' ' || ptr[offs] == '\t') {
					break;
				}
				offs--;
				if (offs <= offs_start) {
					break;
				}
			}
			ptr[offs] = '\n';
			if (offs > offs_start) {
				offs_start = offs;
				offs_end = offs + 1;
			} else {
				offs_start = offs_end;
				offs_end++;
			}
		} else {
			offs_start = offs_end;
			offs_end++;
		}
	}

	//	  fh.open("text1.dat",XS_OUT);
	//	  fh.write(ptr,sz);
	//	  fh.close();
}

void aciPrepareEndImage(void) {
	StopCDTRACK();
	ShowImageRTO *p;

	p = (ShowImageRTO *)xtGetRuntimeObject(RTO_SHOW_IMAGE_ID);
	p->SetNumFiles(1);
	if (lang() == RUSSIAN)
		p->SetName("img/img8.bmp", 0);
	else
		p->SetName("img/img6.bmp", 0);
	p->SetFlag(0, IMG_RTO_CD_IMAGE);
	p->SetNext(XT_TERMINATE_ID);
}

char *aciLoadPackedFile(XStream &fh, int &out_sz) // Text decompress
{
	int sz;
	char *p, *ptr;

	sz = fh.size();
	p = new char[sz];
	fh.read(p, sz);

	out_sz = *(unsigned int *)(p + 2);
	long long_out_sz = out_sz;
	ptr = new char[out_sz];

	// ZIP_expand(ptr,out_sz,p,sz);
	/* ZLIB realisation (stalkerg)*/
	if (*(short *)(p)) { // if label = 0 not compress
		// std::cout<<"aciLoadPackedFile DeCompress "<<fh.file_name<<" file."<<std::endl;
		int stat =
			uncompress((Bytef *)ptr, (uLongf *)&long_out_sz, (Bytef *)(p + 2 + 4), sz - 2 - 4);
		switch (stat) {
		// case Z_OK: std::cout<<"DeCompress ok."<<std::endl; break;
		case Z_MEM_ERROR:
			std::cout << "DeCompress not enough memory." << std::endl;
			break;
		case Z_BUF_ERROR:
			std::cout << "DeCompress not enough room in the output buffer." << std::endl;
			break;
		case Z_DATA_ERROR:
			std::cout << "DeCompress error data." << std::endl;
			break;
		};
	} else {
		memcpy(ptr, p + 2 + 4, (unsigned)(sz - 2 - 4));
	}

	delete[] p;

	return ptr;
}

void aciDisableParametersMenu(void) {
	fncMenu *m = (fncMenu *)vangers::legacy::act_int_dispatcher()->menuList->last;

	while (m) {
		if (m->flags & FM_MAIN_MENU)
			m->delete_item(FMENU_PARAMETERS);
		m = (fncMenu *)m->prev;
	}
}

int sdlEventToCode(SDL_Event *event) {
	switch (event->type) {
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		return event->key.scancode;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		switch (event->button.button) {
		case SDL_BUTTON_LEFT:
			return iMOUSE_LEFT_PRESS_CODE;
		case SDL_BUTTON_RIGHT:
			return iMOUSE_RIGHT_PRESS_CODE;
		}
		break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
	case SDL_EVENT_GAMEPAD_BUTTON_UP:
		return event->gbutton.button | SDLK_GAMEPAD_BUTTON_MASK;
	case SDL_EVENT_MOUSE_MOTION:
		if (event->motion.state & SDL_BUTTON_LMASK)
			return iMOUSE_LEFT_MOVE;
		else if (event->motion.state & SDL_BUTTON_RMASK)
			return iMOUSE_RIGHT_MOVE;
		else
			return iMOUSE_MOVE_CODE;
	}
	return -1;
}
