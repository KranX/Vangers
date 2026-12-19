/*
		uniVang-STAND Source File
		(C)1997 by K-D Lab
		Author: K-D Lab::KranK, KoTo
*/

#include "../global.h"

// XStream VOVA("VOVA.LST", XS_OUT);

#ifdef _LEGACY_VS_DEBUG
// #define _DEMO_
#	define STAND_REPORT
#	define TABU_REPORT
#	define TOTAL_CASH
#	define ALL_ITEM_IN_SHOP
#	define CHANGE_CYCLE_ON_NETWORK
#endif
// #define MAX_ITEM_ON_WORLD 100 //unused
#define CIRT_FOR_CONLARVER 16
#define CASH_FOR_DOLLY 20000

#include "../common.h"
#include "../network.h"

#include <vector>

#include "core/bunch_rules.h"
#include "core/clock_rules.h"
#include "core/shop_rules.h"
#include "core/universe.h"
// #include "..\win32f.h"

#include "../actint/credits.h"
#include "../actint/item_api.h"

#ifdef _ROAD_
#	include "../units/uvsapi.h"
#	include "../units/compas.h"
#	include "../units/mechos.h"
#	include "../units/hobj.h"
#	include "../runtime.h"
#endif

#include "../3d/3d_math.h"
#include "../3d/3dobject.h"
#include "../3d/parser.h"
#include "../core/bunch_rules.h"
#include "../core/diagen_rules.h"
#include "../core/item_rules.h"
#include "../core/mech_trade.h"
#include "../core/quest_rules.h"
#include "../core/reward_rules.h"
#include "../core/theft_rules.h"
#include "../core/trade_rules.h"
#include "../core/vanger_rules.h"
#include "../core/world_generation.h"
#include "../core/world_item_rules.h"
#include "../sound/hsound.h"
#include "../terra/vmap.h"
#include "diagen.h"
#include "univang.h"

#ifdef VANGERS_SCRIPTING
#	include "live_bridge.h"
#endif

static_assert(
	static_cast<int>(vangers::core::KronSpetle) == static_cast<int>(UVS_KRON_FLAG::SPETLE) &&
		static_cast<int>(vangers::core::KronFly) == static_cast<int>(UVS_KRON_FLAG::FLY) &&
		static_cast<int>(vangers::core::KronRitual) == static_cast<int>(UVS_KRON_FLAG::RITUAL) &&
		static_cast<int>(vangers::core::KronRaffa) == static_cast<int>(UVS_KRON_FLAG::RAFFA) &&
		static_cast<int>(vangers::core::KronElipod) == static_cast<int>(UVS_KRON_FLAG::ELIPOD) &&
		static_cast<int>(vangers::core::KronBeebo) == static_cast<int>(UVS_KRON_FLAG::BEEBO) &&
		static_cast<int>(vangers::core::KronZeex) == static_cast<int>(UVS_KRON_FLAG::ZEEX) &&
		static_cast<int>(vangers::core::KronAlien) == static_cast<int>(UVS_KRON_FLAG::ALIEN) &&
		static_cast<int>(vangers::core::KronElerec) == static_cast<int>(UVS_KRON_FLAG::ELEREC) &&
		static_cast<int>(vangers::core::KronPip) == static_cast<int>(UVS_KRON_FLAG::PIP) &&
		static_cast<int>(vangers::core::KronKern) == static_cast<int>(UVS_KRON_FLAG::KERN) &&
		static_cast<int>(vangers::core::KronZeexL) == static_cast<int>(UVS_KRON_FLAG::ZEEXL),
	"core KronFlag values must match UVS_KRON_FLAG"
);

static_assert(
	static_cast<int>(vangers::core::TreasureInShop) == static_cast<int>(uvsTreasureInShop) &&
		static_cast<int>(vangers::core::TreasureInGamer) == static_cast<int>(uvsTreasureInGamer),
	"core TreasureState values must match uvsTreasure*"
);

static_assert(
	static_cast<int>(vangers::core::VangerShapeBunchSlave) ==
			static_cast<int>(UVS_VANGER_SHAPE::BUNCH_SLAVE) &&
		static_cast<int>(vangers::core::VangerShapeRanger) ==
			static_cast<int>(UVS_VANGER_SHAPE::RANGER) &&
		static_cast<int>(vangers::core::VangerShapeThief) ==
			static_cast<int>(UVS_VANGER_SHAPE::THIEF) &&
		static_cast<int>(vangers::core::VangerShapeCaravan) ==
			static_cast<int>(UVS_VANGER_SHAPE::CARAVAN),
	"core VangerShape values must match UVS_VANGER_SHAPE"
);

static_assert(vangers::core::kRangerMax == V_RANGER_MAX, "ranger threshold must match");

const int TABUTASK_BAD = ACI_TABUTASK_FAILED;
const int TABUTASK_GOOD = ACI_TABUTASK_SUCCESSFUL;

int RACE_WAIT = 300;
int uvsVersion = 14;
int uvsLoadVersion = 0;
int BaseBunchCount = 0;
int uvsCurrentWorldUnableBefore = 0;
int uvsEndHarvest = 0;
int uvsQuantFlag = 0;

int uvsTabuTaskX = 0;
int uvsTabuTaskY = 0;
int uvsTabuTaskFlag = 0;
// int uvsGamerActive = 1;

/* ----------------------------- EXTERN SECTION ---------------------------- */
extern int ChangeArmor;
extern int dgAbortStatus;

void LoadingMessage(int flush = 0);
void ChangeVanger(void);
/* --------------------------- PROTOTYPE SECTION --------------------------- */
// void WaitGame(int, int);
int uvsSecretON(void);
void uvs_aciChangeOneItem(int, int, int, int);
int uvs_aciKillOneItem(int id, int x, int y);
void uvs_aciChangeOneItem(int id_from, int id_to, int x, int y);
void uvs_aciChangeOneItem(int id_from, int id_to, uvsActInt *ptr);
void uvsDeleteItem(listElem *&pe, int type, int count);

void uvsCheckAllItem(void);

char *get_string(XStream &pfile);
void put_string(XStream &, char *);
void ReadPriceList(void);

void aciSaveData(void);
int thief_on_world(void);
void uvsSetTownName(char *);
void uvsChangeGoodsInList(int world);

int uvsReturnTreasureStatus(int Type, int TreasureStatus = uvsTreasureInGamer);
int GetItem_as_name(char *);
int GetMechos_as_name(char *);
int ItemCount(listElem *Pitem, int ItemType, int what = 0);
uvsItem *GetItem(listElem *, int, int);
uvsItem *GetItem_as_type(listElem *pe, int status, int work = 0, int index = 0);
uvsVanger *FindFreeVanger(void);
uvsEscave *uvsGetEscaveByID(int type);
uvsSpot *uvsGetSpotByID(int type);

int uvsCheckItem(int type);
void uvsCheckVangerTabuTask(uvsVanger *, int);
void uvsCheckItemOnTabuTask(listElem *&, int ID, int IDCount, int what = 1);
void uvsChangeTabuTask(int, int);
void uvsRestoreTabuTask(void);

void uvsPassagerFromStatistic(void);
int uvsPoponkaIDON(listElem *Pitem);

int uvsKillerNow(void);
int get_power(int);
int ActInt_to_Item(int);
int uvsMechosType_to_AciInt(int);

void uvsRestoreVanger(void);
void FirstShopPrepare(int how);
void uvsMechosSave(XStream &);
void uvsMechosLoad(XStream &);

void MLReset(void);

int GeneralMapReload = 0;

const int uvsVANGER_ARRIVAL = 0;
const int uvsVANGER_FAILED = 1;
const int uvsVANGER_KILLED = 2;

/* --------------------------- DEFINITION SECTION -------------------------- */

const char *BIOS_NAMES[BIOS_MAX] = {"Eleepods", "Beeboorats", "Zeexes"};

#ifdef _DEMO_
const int CAR_COLOR[24] = {0, 1, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
// const int CAR_DEMO[24] = {1, 1, 0, 0, 0, 0, 2, 1,  0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
// 0};
const int CAR_DEMO[24] = {1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
// const int CAR_COLOR[5] = {0, 1, 2, 0, 1};
#endif

static const char *PrmSignature = "uniVang-ParametersFile_Ver_1";
static const char *PrmNoneGame = "none";
static const char *PrmWrongMsg = "Wrong Parameter File";
static const char *PrmWrongValue = "Wrong Value in Parameter File";

static uvsEscave *_pe_ = NULL;
static uvsSpot *_ps_ = NULL;
static const char *uvsLastEscaveName = "";
static int uvsGoodsON = 0;

// static int BONUS[V_RACE_VANGER] = {1130, 410, 310, 110, 30, 20};

static const char *PrmGameName[GAME_MAX] = {
	"RACE",
	"HARVEST",
};

static const char *PrmTargetWorkName[UVS_TABUTASK_WORK::NONE + 1] = {"KILL",
	"DEFENSE",
	"GO_OUT",
	"DELIVER",
	"DELIVER_ONE",
	"GO_WITHOUT_DAMAGE",
	"GO_WITHOUT_GRIB",
	"GO_FLY",
	"CHANGE_CYCLE",
	"SHOT_ANY",
	"END_RACE_RAFFA",
	"END_RACE",
	"END_RACE_WEAPON",
	"KILL_BEEB",
	"KILL_GOLD_BEEB",
	"DELIVER_OR",
	"DELIVER_BAD_CIRT",
	"ARK_NOY",
	"END_CYCLE_IN_WATER",
	"none"};

static const char *PrmTargetName[UVS_TARGET::NONE] = {"none",
	"ESCAVE",
	"SPOT",
	"PASSAGE",
	"DOLLY",
	"VANGER",
	"ITEM",
	"FLY_FARMER",
	"BEEB",
	"GRIB",
	"RAFFA",
	"HIVE",
	"CRYPT",
	"VANGERS",
	"RACE",
	"WHIRLPOOL",
	"SWAMP",
	"SHEILD"};

static const char *PrmFileName[] = {
	"worlds.prm",	// 0
	"escaves.prm",	// 1
	"spots.prm",	// 2
	"passages.prm", // 3
	"bunches.prm",	// 4
	"vangers.prm",	// 5
	"item.prm",		// 6
	"car.prm",		// 7
	"price.prm",	// 8
	"crypt.prm",	// 9
	"tabutask.prm"	// 10
};

// zmod2005
// static char* uvsStrings[] = {
//	"Day"
//	};

#ifdef STAND_REPORT
XStream stand("stand.dmp", XS_OUT);
#endif

#ifdef TABU_REPORT
XStream tabu("tabu_event", XS_OUT);
#endif

static listElem *WorldTail = NULL;
listElem *EscaveTail = NULL;
listElem *SpotTail = NULL;
listElem *PassageTail = NULL;
static listElem *BunchTail = NULL;
listElem *TabuTaskTypeTail = NULL;
uvsTabuTaskType **TabuTable;

listElem *DollyTail = NULL;

const char *uvsTownName = NULL;

uvsActInt *GCharItem = NULL;
// uvsMechosList* GGamerList = NULL;

int uvsSaveWorldCount(void) {
	return uvsVersion >= 15 ? WORLD_MAX : LEGACY_WORLD_MAX;
}

int uvsLoadWorldCount(void) {
	return uvsLoadVersion >= 15 ? WORLD_MAX : LEGACY_WORLD_MAX;
}

void uvsReadPassagerStatistic(XStream &pfile, int *statistic) {
	const int count = uvsLoadWorldCount();
	for (int index = 0; index < count; ++index) {
		pfile > statistic[index];
	}
	for (int index = count; index < WORLD_MAX; ++index) {
		statistic[index] = 0;
	}
}

void uvsWritePassagerStatistic(XStream &pfile, const int *statistic) {
	const int count = uvsSaveWorldCount();
	for (int index = 0; index < count; ++index) {
		pfile < statistic[index];
	}
}

bool uvsAppendWorld(uvsWorld *world) {
	if (world == nullptr || vangers::legacy::current_world() < 0 || vangers::legacy::current_world() >= WORLD_MAX) {
		return false;
	}
	world->gIndex = vangers::legacy::current_world();
	vangers::legacy::world_table()[vangers::legacy::current_world()++] = world;
	world->link(WorldTail);
	return true;
}

int uvsWorldTableCount(void) {
	int count = 0;
	for (int index = 0; index < WORLD_MAX; ++index) {
		if (vangers::legacy::world_table()[index] != nullptr) {
			count = index + 1;
		}
	}
	return count;
}

static int currentVanger = 1;
static int DollyIndex = 1;
time_t uvsFirstTime = 0;

static unsigned int ChainMap[MAIN_WORLD_MAX * MAIN_WORLD_MAX] = {0xFFFFFFFF,
	0xFFFFFFFF,
	0xFFFFFFF1,
	0xFFFFFFF1,
	0xFFFFFFFF,
	0xFFFFFFFF,
	0xFFFFFFFF,
	0xFFFFFFFF,
	0xFFFFFFF1,
	0xFFFFFFFF,
	0xFFFFFFFF,
	0xFFFFFFF1,
	0xFFFFFFF1,
	0xFFFFFFFF,
	0xFFFFFFF1,
	0xFFFFFFFF};


int cVngNumber;
int c_All_Number;				// число рабов
int c_S_Number;					// число рабов
int c_R_Number;					// число рэнжеров
int c_A_Number;					// число Воров
int MAX_TABUTASK = 0;			// количество tabutask
int MAX_MECHOS_MAIN = 0;		//  число типов мехосов
int MAX_MECHOS_RAFFA = 0;		//  число типов мехосов
int MAX_MECHOS_CONSTRACTOR = 0; //  число типов мехосов

int MAX_PART_MACHOS = 2; // число запчастей к машине

int uvsPoponkaID = 0;

uvsElement *ETail = NULL;		// список всех динамических объектов
uvsElement *deleteETail = NULL; // список всех удаляемых динамических объектов

void PrmFile::init(const char *name) {
	Parser *prs = new Parser(name); // TODO memory leak
	len = prs->length();
	buf = prs->address();

	int i = 0, mode = 1;
	char c;
	while (i < len) {
		c = buf[i];
		if (c == '\"') {
			buf[i++] = '\0';
			while (i < len) {
				if (buf[i] == '\"')
					break;
				i++;
			}
			if (i == len)
				ErrH.Abort("Wrong PRM format, second <\"> is absent");
			else
				buf[i] = '\0';
		} else if (c == ' ' || c == '\t' || c == '\r' || c == ',' || c == '\n')
			buf[i] = '\0';
		i++;
	}
	i = 0;
	while (i < len) {
		c = buf[i];
		if (mode) {
			if (c == '/' && buf[i + 1] == '*') {
				buf[i] = '\0';
				mode = 0;
			}
		} else {
			if (c == '*' && buf[i + 1] == '/') {
				buf[i] = buf[i + 1] = '\0';
				i++;
				mode = 1;
			} else if (c != '\n')
				buf[i] = '\0';
		}
		i++;
	}
	index = 0;
}

char *PrmFile::getAtom(void) {
	char *p = buf + index;
	while (index < len && !(*p))
		p++, index++;
	if (index == len)
		return NULL;
	char *ret = p;
	while (index < len && *p)
		p++, index++;
	return ret;
}

void listElem::link(listElem *&tail) {
	if (!tail) {
		tail = this;
	} else {
		tail->prev->next = this;
		prev = tail->prev;
	}
	next = NULL;
	tail->prev = this;
}

void uvsElement::elink(uvsElement *&tail) {
	if (!tail)
		tail = this;
	else {
		tail->eprev->enext = this;
		eprev = tail->eprev;
	}
	enext = NULL;
	tail->eprev = this;
}

void uvsElement::delink(uvsElement *&tail) {
	if (tail == this)
		tail = this->enext;
	if (eprev->enext)
		eprev->enext = enext;
	if (enext) {
		enext->eprev = eprev;
	} else if (tail) {
		tail->eprev = eprev;
	}
	if (tail)
		tail->eprev->enext = NULL;
}

void uvsElement::eunlink(uvsElement *&tail) {
	if (this == tail)
		tail = enext;
	if (eprev->enext)
		eprev->enext = enext;
	if (enext)
		enext->eprev = eprev;
}

listElem *listElem::seekName(const char *name) {
	listElem *p = this;
	char *s;
	while (p) {
		s = p->GetName();
		if (!strcmp(name, s))
			return p;
		p = p->next;
	}
	return NULL;
}

int getRW(int n) {
	int r = n;

	while (r == n)
		r = RND(MAIN_WORLD_MAX);

	return r;
}

void uniVangPrepare(void) {
	std::cout << "uniVangPrepare" << std::endl;
	uvsEscave *pe;
	PrmFile pfile;
	char *atom;
	int i;

	vangers::legacy::current_world_unable() = 0;
	uvsCurrentWorldUnableBefore = 0;
	vangers::legacy::cur_location_name() = "";
	uvsLastEscaveName = "";
	DollyIndex = 1;
	uvsQuantFlag = 0;
	uvsPoponkaID = RND(DG_POPONKA_MAX);
	uniVangDelete();

	vangers::legacy::current_world() = 0;

	if (vangers::legacy::network_on()) {
		NetStatisticInit();
		NetStatisticGameStart();

		vangers::legacy::rndval() = vangers::legacy::my_server_data().InitialRND | 1;

		switch (vangers::legacy::my_server_data().GameType) {
		case VAN_WAR:
			break;
		case MECHOSOMA:
			break;
		case PASSEMBLOSS:
			break;
		case HUNTAGE:
			break;
		case MUSTODONT:
			vangers::legacy::unikume_mechos() = 0;
			break;
		};
	}

	uvsTownName = NULL;
	// item initing
	pfile.init(PrmFileName[6]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[6]);

	vangers::legacy::max_item_type() = atoi(pfile.getAtom());
	vangers::legacy::item_table() = new uvsItemType *[vangers::legacy::max_item_type()];

	for (i = 0; i < vangers::legacy::max_item_type(); i++) {
		vangers::legacy::item_table()[i] = new uvsItemType(&pfile);
	} //  end for i
	pfile.finit();

	// worlds initing
	pfile.init(PrmFileName[0]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[0]);
	uvsWorld *pw;
	vangers::legacy::base_world_count() = 0;
	while ((atom = pfile.getAtom()) != NULL) {
		(pw = new uvsWorld(&pfile, atom))->link(WorldTail);
		++vangers::legacy::base_world_count();
	}
	pfile.finit();

#ifdef VANGERS_SCRIPTING
	// Replace existing world size powers before towns validate their positions
	// against the world bounds, then append pack worlds so towns, passages and
	// the compass graph see them.
	uvsLiveApplyWorldDefinitions();
	uvsLiveApplyWorldAdditions();
#endif

	// escaves initing
	pfile.init(PrmFileName[1]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[1]);
	while ((atom = pfile.getAtom()) != NULL)
		(pe = new uvsEscave(&pfile, atom))->link(EscaveTail);
	pfile.finit();

	// spots initing
	pfile.init(PrmFileName[2]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[2]);
	uvsSpot *ps;
	while ((atom = pfile.getAtom()) != NULL)
		(ps = new uvsSpot(&pfile, atom))->link(SpotTail);
	pfile.finit();

#ifdef VANGERS_SCRIPTING
	// Add pack towns before the per-world stationary arrays are linked.
	uvsLiveApplyTownAdditions();
#endif

	// passages initing
	pfile.init(PrmFileName[3]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[3]);
	uvsPassage *pp;
	while ((atom = pfile.getAtom()) != NULL)
		(pp = new uvsPassage(&pfile, atom))->link(PassageTail);
	pfile.finit();

#ifdef VANGERS_SCRIPTING
	// Add pack passages before the per-world passage arrays are linked below.
	uvsLiveApplyPassageDefinitions();
#endif

	// mechos initing
	pfile.init(PrmFileName[7]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[7]);

	MAX_MECHOS_MAIN = atoi(pfile.getAtom());
	MAX_MECHOS_RAFFA = atoi(pfile.getAtom());
	MAX_MECHOS_CONSTRACTOR = atoi(pfile.getAtom());
	vangers::legacy::max_mechos_type() = MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA + MAX_MECHOS_CONSTRACTOR;
	vangers::legacy::mechos_table() = new uvsMechosType *[vangers::legacy::max_mechos_type()];

	for (i = 0; i < vangers::legacy::max_mechos_type(); i++) {
		vangers::legacy::mechos_table()[i] = new uvsMechosType(&pfile);
	} //  end for i
	pfile.finit();

#ifdef VANGERS_SCRIPTING
	// Insert data-only mod mechs before the shop distribution pass. Main and
	// raffa groups keep their boundaries; models are resolved through
	// LiveMechModelName() so a mod can reuse an existing model.
	uvsLiveApplyMechDefinitions();
#endif

	// TabuTask Initing
	MAX_TABUTASK = 0;
	pfile.init(PrmFileName[10]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[10]);
	uvsTabuTaskType *pt;
	while ((atom = pfile.getAtom()) != NULL)
		(pt = new uvsTabuTaskType(&pfile, atom))->link(TabuTaskTypeTail);
	pfile.finit();

	if (_pe_)
		_pe_->TabuTaskCount = MAX_TABUTASK - _pe_->TabuTaskID;
	if (_ps_)
		_ps_->TabuTaskCount = MAX_TABUTASK - _ps_->TabuTaskID;

#ifdef VANGERS_SCRIPTING
	// Append pack task offers to the last base task town before TabuTable is
	// built; base task ids never move.
	uvsLiveApplyTabutaskDefinitions();
#endif

	_ps_ = NULL;
	_pe_ = NULL;

	TabuTable = new uvsTabuTaskType *[MAX_TABUTASK];
	pt = (uvsTabuTaskType *)TabuTaskTypeTail;
	for (i = 0; i < MAX_TABUTASK; i++) {
		TabuTable[i] = pt;
		pt = (uvsTabuTaskType *)pt->next;
	}
	// stationary objects linking
	pw = (uvsWorld *)WorldTail;
	int __t = 1;
	int _t = 1;
	while (pw) {
		i = 0;
		if (pw->escTmax) {
			if (pw->escT != NULL) {
				delete[] pw->escT;
			}
			pw->escT = new uvsEscave *[pw->escTmax];
			pe = (uvsEscave *)EscaveTail;
			while (pe) {
				if (__t)
					pe->link_good();
				if (pe->Pworld == pw) {
					if (i == pw->escTmax)
						ErrH.Abort(PrmWrongMsg, XERR_USER, -1, "escave graiter when MAX");
					pw->escT[i++] = pe;
				}
				pe = (uvsEscave *)pe->next;
			}
			__t = 0;
		}
		i = 0;
		if (pw->sptTmax) {
			pw->sptT = new uvsSpot *[pw->sptTmax];
			ps = (uvsSpot *)SpotTail;
			while (ps) {
				if (_t)
					ps->link_good();
				if (ps->Pworld == pw) {
					if (i == pw->sptTmax)
						ErrH.Abort(PrmWrongMsg, XERR_USER, -1, "spot graiter when MAX");
					pw->sptT[i++] = ps;
				}
				ps = (uvsSpot *)ps->next;
			}
			_t = 0;
		}
		i = 0;
		pw->pssT = new uvsPassage *[pw->pssTmax];
		pp = (uvsPassage *)PassageTail;
		while (pp) {
			if (pp->Pworld == pw) {
				if (i == pw->pssTmax)
					ErrH.Abort(PrmWrongMsg, XERR_USER, -1, "passage graiter when MAX");
				pw->pssT[i++] = pp;
			}
			pp = (uvsPassage *)pp->next;
		}
		pw = (uvsWorld *)pw->next;
	}

#ifdef VANGERS_SCRIPTING
	// Reposition existing escaves/spots after their per-world arrays are built.
	// Town ownership and trade lists stay untouched.
	uvsLiveApplyTownDefinitions();
#endif

	// znfo генерация итемов в мире
	for (i = 0; i < vangers::legacy::max_item_type(); i++) {
		vangers::core::ItemGenerationClass item_class = vangers::core::ItemGenerationClass::Other;
		int special_world = -2;
		bool all_items = false;
#ifdef ALL_ITEM_IN_SHOP
		all_items = true;
#endif
		if (vangers::legacy::item_table()[i]->type == UVS_ITEM_STATUS::WEAPON) {
			if (!all_items) {
				item_class = (i == UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT ||
								 i == UVS_ITEM_TYPE::SPEETLE_SYSTEM_LIGHT ||
								 i == UVS_ITEM_TYPE::GHORB_GEAR_LIGHT)
								 ? vangers::core::ItemGenerationClass::LightWeapon
								 : vangers::core::ItemGenerationClass::HeavyWeapon;
			}
		} else if (vangers::legacy::item_table()[i]->type == UVS_ITEM_STATUS::DEVICE) {
			item_class = vangers::core::ItemGenerationClass::Device;
			if (all_items) {
				special_world = 0;
			} else {
				switch (i) {
				case UVS_ITEM_TYPE::COPTE_RIG:
					special_world = 2;
					break;
				case UVS_ITEM_TYPE::CROT_RIG:
					special_world = 0;
					break;
				case UVS_ITEM_TYPE::CUTTE_RIG:
					special_world = 1;
					break;
				case UVS_ITEM_TYPE::RADAR_DEVICE:
					special_world = -1;
					break;
				default:
					special_world = -2;
					break;
				}
			}
		}
		const bool needs_roll =
			!all_items &&
			(item_class == vangers::core::ItemGenerationClass::HeavyWeapon ||
				(item_class == vangers::core::ItemGenerationClass::Device && special_world == -1));
		const int roll = needs_roll ? RND(3) : 0;
		const std::vector<int> worlds = vangers::core::PlanItemWorlds(
			item_class, all_items, special_world, roll, MAIN_WORLD_MAX
		);
		for (int world : worlds) {
			if (world >= 0 && world < MAIN_WORLD_MAX && vangers::legacy::world_table()[world] != nullptr) {
				vangers::legacy::world_table()[world]->generate_item(i);
			}
		}
	} //  end for i

	// bunches initing
	pfile.init(PrmFileName[4]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[4]);
	uvsBunch *pb;
	BaseBunchCount = 0;
	while ((atom = pfile.getAtom()) != NULL) {
		(pb = new uvsBunch(&pfile, atom))->link(BunchTail);
		++BaseBunchCount;
	}
	pfile.finit();

#ifdef VANGERS_SCRIPTING
	// Base bunches are linked now; give pack towns their independent clone.
	uvsLiveApplyTownBunches();
#endif

	currentVanger = 1;
	// vangers initing
	pfile.init(PrmFileName[5]);
	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[5]);

	pe = (uvsEscave *)EscaveTail;
	cVngNumber = atoi(pfile.getAtom());
	int meanN = cVngNumber / (MAIN_WORLD_MAX - 1); // среднее число с-вангеров на мир (эскэйв)
	int j = 0;
	uvsVanger *v;
	uvsMechos *pm;
	meanN = 0;

	// zNfo инициализация мехосов
	for (int k = 0; k < MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA; k++) {
		pe = vangers::legacy::world_table()[RND(3)]->escT[0];

#ifdef ALL_ITEM_IN_SHOP
		if (1) {
#else

		if ((vangers::legacy::mechos_table()[k]->type == UVS_CAR_TYPE::RAFFA) ||
			(!strcmp(vangers::legacy::mechos_table()[k]->name, "OxidizeMonk")) ||
			(!strcmp(vangers::legacy::mechos_table()[k]->name, "Piercator")) || vangers::legacy::network_on()) {
#endif
			pe = (uvsEscave *)EscaveTail;
			while (pe) {
				for (i = 0; i < 4; i++) {
					if (meanN++ < cVngNumber)
						(v = new uvsVanger(pe))->elink(ETail);

					(pm = new uvsMechos(k))->link(pe->Pshop->Pmechos);
					pm->sort();
					if ((MAX_MECHOS_MAIN) / 2 >= pm->type || pm->type >= MAX_MECHOS_MAIN)
						pm->status |= UVS_MECHOS_USED::USES;

					//					if (NetworkON)
					pm->status |= UVS_MECHOS_USED::USES;
				} //  end for i
				pe = (uvsEscave *)pe->next;
			} //  end while
		} else {
			for (i = 0; i < 4; i++) {
				if (meanN++ < cVngNumber)
					(v = new uvsVanger(pe))->elink(ETail);

				(pm = new uvsMechos(k))->link(pe->Pshop->Pmechos);
				pm->sort();
				if ((MAX_MECHOS_MAIN) / 2 >= pm->type || pm->type >= MAX_MECHOS_MAIN)
					pm->status |= UVS_MECHOS_USED::USES;

				//				if (NetworkON)
				pm->status |= UVS_MECHOS_USED::USES;
			} //  end for i
		}
	} //  end for k
	/*	pe = (uvsEscave*) EscaveTail;

		for( i = 0; i < cVngNumber; i++){
			(v = new uvsVanger(pe)) -> elink(ETail);
	//		(pm = new uvsMechos(RND(MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA))) -> link(pe -> Pshop ->
	Pmechos);
	//		if ( (MAX_MECHOS_MAIN)/2 >= pm -> type	||  pm -> type >= MAX_MECHOS_MAIN) pm -> status
	|= UVS_MECHOS_USED::USES;

			if (NetworkON)
				pm -> status |= UVS_MECHOS_USED::USES;

			if(++j == meanN){
				j = 0;
				if(pe -> next){
					pe = (uvsEscave*)pe -> next;
				}//  end if
			}//  end if
		}//  end for i*/

	pe = (uvsEscave *)EscaveTail;
	j = RND(MAX_MECHOS_CONSTRACTOR);

	for (i = 0; i < MAX_MECHOS_CONSTRACTOR; i++, j++) {
		if (j == MAX_MECHOS_CONSTRACTOR)
			j = 0;
		(pm = new uvsMechos(MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA + j))->link(pe->Pshop->Pmechos);
		pm->status |= UVS_MECHOS_USED::USES;

		if (vangers::legacy::network_on() && vangers::legacy::unikume_mechos())
			vangers::legacy::mechos_table()[pm->type]->constractor = 3;

		if (pe->next) {
			pe = (uvsEscave *)pe->next;
		} else {
			pe = (uvsEscave *)EscaveTail;
		} //  end if
	} //  end for i

	pfile.finit();

	ReadPriceList();

#ifdef _ROAD_

	if (vangers::legacy::network_on()) {
		// zNfo инициализация своего РНД

		vangers::legacy::rndval() *= SDL_GetTicks();
		vangers::legacy::rndval() |= 1;

		vangers::legacy::random_world() = 0;
		vangers::legacy::quantity() = 0;
		vangers::legacy::current_world() = 0;
		vangers::legacy::gamer_result().luck = 100;
		vangers::legacy::network_change_world() = 0;

		switch (vangers::legacy::my_server_data().GameType) {
		case VAN_WAR:
			aciUpdateCurCredits(vangers::legacy::my_server_data().Van_War.InitialCash);
			if (vangers::legacy::my_server_data().Van_War.Nascency == 255 || vangers::legacy::my_server_data().Van_War.Nascency == -1)
				vangers::legacy::random_world() = vangers::legacy::my_server_data().Van_War.Nascency;
			else
				vangers::legacy::current_world() = vangers::legacy::my_server_data().Van_War.Nascency;

			if (vangers::legacy::my_server_data().Van_War.WorldAccess)
				vangers::legacy::network_change_world() = 1;
			break;
		case MECHOSOMA:
			aciUpdateCurCredits(vangers::legacy::my_server_data().Mechosoma.InitialCash);
			vangers::legacy::current_world() = vangers::legacy::my_server_data().Mechosoma.World;
			vangers::legacy::quantity() = vangers::legacy::my_server_data().Mechosoma.One_at_a_time;
			vangers::legacy::network_change_world() = 1;
			break;
		case PASSEMBLOSS:
			aciUpdateCurCredits(vangers::legacy::my_server_data().Passembloss.InitialCash);
			//			CurrentWorld = my_server_data.Passembloss.RandomEscave;
			if (vangers::legacy::my_server_data().Passembloss.RandomEscave == 255 ||
				vangers::legacy::my_server_data().Passembloss.RandomEscave == -1)
				vangers::legacy::random_world() = vangers::legacy::my_server_data().Passembloss.RandomEscave;
			else
				vangers::legacy::current_world() = vangers::legacy::my_server_data().Passembloss.RandomEscave;
			break;
		case HUNTAGE:
			aciUpdateCurCredits(vangers::legacy::my_server_data().Huntage.InitialCash);
			break;
		case MUSTODONT:
			aciUpdateCurCredits(vangers::legacy::my_server_data().Mustodont.InitialCash);
			vangers::legacy::unikume_mechos() = vangers::legacy::my_server_data().Mustodont.UniqueMechosName + vangers::legacy::max_mechos_type() -
							   MAX_MECHOS_CONSTRACTOR;
			break;
		};

		if (vangers::legacy::random_world())
			vangers::legacy::current_world() = RND(3);
	} else
		vangers::legacy::current_world() = 0;

	vangers::legacy::world_table()[vangers::legacy::current_world()]->GamerVisit++;

	vangers::legacy::gamer() = v;

	v->gIndex = 0;

	v->shape = UVS_VANGER_SHAPE::GAMER;
	vangers::legacy::gamer()->status = UVS_VANGER_STATUS::IN_SHOP; // znfo - ванго в магазе
	v->Pworld = vangers::legacy::world_table()[vangers::legacy::current_world()];
	v->Pescave = v->Pworld->escT[0];

#	ifdef _DEMO_
	v->Pescave->Pbunch->currentStage = 0;
#	endif

	// zNfo  DEFAULT MECHOS
	//  16 = моток
	int MechosID = 0;
	if (vangers::legacy::network_on())
		switch (z_my_server_data.mod_id) {
		case Z_MODS_RAFARUN_ID: {
			MechosID = 16;
			break;
		} // моток
		case Z_MODS_TRAKTRIAL_ID: {
			MechosID = 7;
			break;
		} // аттрактор
		case Z_MODS_NEPTUN_ID: {
			MechosID = 21;
			break;
		} // жаба
		case Z_MODS_TEST_ID: {
			MechosID = 5;
			break;
		} // дряхлый душегуб
		default:
			MechosID = 5; // дряхлый душегуб
		}
	v->Pescave->Pshop->sellMechos(v->Pmechos, MechosID);
	v->Pmechos->type = MechosID;
	// zNfo  /DEFAULT MECHOS

	v->Pmechos->sort();
	vangers::legacy::current_cycle() = v->Pworld->escT[0]->Pbunch->currentStage;

	int ObjNum = 0;
	pp = (uvsPassage *)PassageTail;
	while (pp) {
		ObjNum++;
		pp = (uvsPassage *)pp->next;
	}
	pe = (uvsEscave *)EscaveTail;
	while (pe) {
		ObjNum++;
		pe = (uvsEscave *)pe->next;
	}
	ps = (uvsSpot *)SpotTail;
	while (ps) {
		ObjNum++;
		ps = (uvsSpot *)ps->next;
	}
#else
	vangers::legacy::current_world() = -1;
#endif

	vangers::legacy::con_timer().Start();
	vangers::legacy::gamer_result().Init();

#ifdef VANGERS_SCRIPTING
	// Append data-only mod items after the base tables and world generation are
	// complete. Base indices stay untouched; the live commands resolve the new
	// names through MAX_ITEM_TYPE.
	uvsLiveApplyItemDefinitions();
#endif
}

void GeneralSystemInit(void);
void GeneralSystemFree(void);
void GeneralSystemClose(void);
void GeneralSystemOpen(void);

extern int light_modulation;
extern int WorldLightParam[WORLD_MAX][3];

void uvsAddStationaryObjs(void) {
#ifdef _ROAD_

	GeneralSystemOpen();

#endif
}

void uvsRestoreVanger(void) {
#ifdef _ROAD_
	uvsElement *p = ETail;
	uvsVanger *v;

	v = vangers::legacy::gamer();
	if (!vangers::legacy::network_on()) {
		if (v->Pescave) {
			addVanger(v, v->Pescave, 1);
		} else {
			addVanger(v, v->Pspot, 1);
		}
	} else {
#	ifdef VANGERS_SCRIPTING
		uvsLivePrepareGameModeWorldEntry();
#	endif
		if (v->Pescave) {
			int x, y;
			NetworkGetStart(v->Pescave->name, x, y);
			addVanger(v, x, y, 1);
		} else {
			int x, y;
			NetworkGetStart(v->Pspot->name, x, y);
			addVanger(v, x, y, 1);
		}
	}
	while (p) {
		if (p->type == UVS_OBJECT::VANGER) {
			v = (uvsVanger *)p;
			if (v->shape != UVS_VANGER_SHAPE::GAMER) {
				if (v->Pworld->gIndex == vangers::legacy::current_world() &&
					(v->status == UVS_VANGER_STATUS::MOVEMENT ||
						v->status == UVS_VANGER_STATUS::FREE_MOVEMENT ||
						v->status == UVS_VANGER_STATUS::AIM_HANDLE ||
						v->status == UVS_VANGER_STATUS::RACE_HUNTER ||
						v->status == UVS_VANGER_STATUS::GATHERING ||
						v->status == UVS_VANGER_STATUS::WAIT_GAMER ||
						v->status == UVS_VANGER_STATUS::RACE)) {
					if (v->Pmechos->color < 3 &&
						vangers::legacy::world_table()[v->Pmechos->color]->escT[0]->Pbunch->status ==
							UVS_BUNCH_STATUS::UNABLE &&
						v->shape != UVS_VANGER_SHAPE::GAMER_SLAVE) {
						v->Pmechos->color = 3;
						if (v->shape == UVS_VANGER_SHAPE::BUNCH_SLAVE)
							v->shape = UVS_VANGER_SHAPE::RANGER;
					}
					addVanger(v, v->pos_x, v->pos_y);
				}
			}
		}
		p = p->enext;
	}
	StartWTRACK();
#endif
}

void uvsWorldReload(int newW) {
#ifdef _ROAD_
	uvsElement *p = ETail;
	uvsVanger *v;
	while (p) {
		if (p->type == UVS_OBJECT::VANGER && ((uvsVanger *)p)->shape != UVS_VANGER_SHAPE::GAMER) {
			v = (uvsVanger *)p;
			if (v->Pworld->gIndex == newW && (v->status == UVS_VANGER_STATUS::MOVEMENT ||
												 v->status == UVS_VANGER_STATUS::FREE_MOVEMENT ||
												 v->status == UVS_VANGER_STATUS::AIM_HANDLE ||
												 v->status == UVS_VANGER_STATUS::RACE_HUNTER ||
												 v->status == UVS_VANGER_STATUS::GATHERING ||
												 v->status == UVS_VANGER_STATUS::WAIT_GAMER ||
												 v->status == UVS_VANGER_STATUS::RACE)) {
				if (v->Pmechos->color < 3 &&
					vangers::legacy::world_table()[v->Pmechos->color]->escT[0]->Pbunch->status ==
						UVS_BUNCH_STATUS::UNABLE &&
					v->shape != UVS_VANGER_SHAPE::GAMER_SLAVE) {
					v->Pmechos->color = 3;
					if (v->shape == UVS_VANGER_SHAPE::BUNCH_SLAVE)
						v->shape = UVS_VANGER_SHAPE::RANGER;
				}
				addVanger(v, v->pos_x, v->pos_y);
			}
		}
		p = p->enext;
	}
	vangers::legacy::current_world() = newW;
	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		vangers::legacy::current_cycle() = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch->currentStage;

		if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
			vangers::legacy::current_world_unable() = 1;
		else
			vangers::legacy::current_world_unable() = 0;
	} else {
		vangers::legacy::current_cycle() = 0;
		vangers::legacy::current_world_unable() = 0;
	}

	if (vangers::legacy::network_on() && vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		uvsBunch *pb = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch;

		pb->cycleTable[pb->currentStage].cirtQ = pb->cycleTable[pb->currentStage].cirtMAX;
		sBunchSend(pb->id, pb->cycleTable[pb->currentStage].cirtQ, pb->currentStage);
	}

	StartWTRACK();
#endif
}

uvsWorld *getWorld(int n) {
	// if ( n >= 0 ) return WorldTable[n]; else return NULL;
	int i = 0;
	listElem *p = WorldTail;
	while (i != n && p)
		i++, p = p->next;
	return (uvsWorld *)p;
}

void uvsContimer::Start(void) {
	counter = 0;
	day = 1;
	hour = min = sec = 0;
}

void uvsContimer::load(XStream &pfile) {
	pfile > counter;
	pfile > day > hour > min > sec;
}

void uvsContimer::save(XStream &pfile) {
	pfile < counter;
	pfile < day < hour < min < sec;
}

void uvsBunchCheck(char *subj) {
	/*	listElem* l = BunchTail;
		while(l){
			((uvsBunch*)l) -> Check(subj);
			l = l -> next;
		}*/

	if (vangers::legacy::gamer()->shape != UVS_VANGER_SHAPE::GAMER)
		ErrH.Abort("Bad GAMER", XERR_USER, -1, subj);
}

void uvsBunch::Check(char *subj) {
	std::vector<int> dolly_indices(static_cast<std::size_t>(cycleN));
	for (int i = 0; i < cycleN; ++i)
		dolly_indices[static_cast<std::size_t>(i)] = cycleTable[i].Pdolly->gIndex;

	if (!vangers::core::ValidateBunchDollyIndices(biosNindex, cycleN, dolly_indices.data()))
		ErrH.Abort("Bunch Dolly incorrect", XERR_USER, -1, subj);
}

void uvsContimer::Quant(void) {
	vangers::core::ClockState state;
	state.counter = counter;
	state.sec = sec;
	state.min = min;
	state.hour = hour;
	state.day = day;

	const vangers::core::ClockStep step = vangers::core::AdvanceClock(state);
	counter = step.state.counter;
	sec = step.state.sec;
	min = step.state.min;
	hour = step.state.hour;
	day = step.state.day;

	if (step.events.cirt_tick) {
		listElem *l = BunchTail;
		while (l) {
			((uvsBunch *)l)->QuantCirt(counter);
			l = l->next;
		}
	}

	if (step.events.dominance_decay) {
		vangers::legacy::gamer_result().dominance--;
		ShowDominanceMessage(-1);
		if (vangers::legacy::gamer_result().dominance < -100)
			vangers::legacy::gamer_result().dominance = -100;
	}

	if (step.events.update_resources && vangers::legacy::network_on())
		vangers::legacy::gamer()->Pworld->updateResource();

	if (step.events.mech_change) {
		listElem *l = EscaveTail;
		while (l) {
			((uvsEscave *)l)->QuantChange(step.events.mech_change_hour);
			l = l->next;
		}
	}

	if (step.events.restore_tabutasks)
		uvsRestoreTabuTask();
}

char *uvsContimer::GetTime(void) {
	sTime.init();
	// sTime < uvsStrings[0] < strdup(" ") <= day < strdup(", ");//zmod2005
	sTime < "Day " <= day < ", ";
	if (hour < 10)
		sTime < "0";
	sTime <= hour < ":";
	if (min < 10)
		sTime < "0";
	sTime <= min < ":";
	if (sec < 10)
		sTime < "0";
	sTime <= sec;
	return sTime.GetBuf();
}

uvsItemType::uvsItemType(PrmFile *pfile) {
	char *s;
	s = pfile->getAtom();
	name = new char[strlen(s) + 1];
	strcpy(name, s);

	type = atoi(pfile->getAtom());
	SteelerTypeFull = atoi(pfile->getAtom());
	SteelerTypeEmpty = atoi(pfile->getAtom());
	size = atoi(pfile->getAtom());
	count = atoi(pfile->getAtom());
	param1 = atoi(pfile->getAtom());
	param2 = atoi(pfile->getAtom());
	gamer_use = 0;
}

uvsWorld::uvsWorld(PrmFile *pfile, char *atom) {
	name = new char[strlen(atom) + 1];
	strcpy(name, atom);

	x_size = 1 << atoi(pfile->getAtom());
	y_size = 1 << atoi(pfile->getAtom());

	escTmax = sptTmax = pssTmax = 0;
	escT = NULL;
	sptT = NULL;
	if (vangers::legacy::current_world() < WORLD_MAX) {
		gIndex = vangers::legacy::current_world();
		vangers::legacy::world_table()[vangers::legacy::current_world()++] = this;
	} else {
		gIndex = -1;
		ErrH.Abort("uvsWorld::uvsWorld : not have it world in list");
	}
	Pitem = NULL;
	//	Pcrypt = NULL;
	Panymal = NULL;
	GamerVisit = 0;
	locked = 0;
}

uvsWorld::~uvsWorld(void) {
	uvsElement *pe;
	if (name)
		delete[] name;

	FreeList(Pitem);

	/*	while( Pcrypt ){
			pc = Pcrypt;
			Pcrypt = Pcrypt -> next;
			delete (uvsCrypt*)pc;
		}//  while*/

	while (Panymal) {
		pe = Panymal;
		Panymal = Panymal->enext;
		switch (pe->type) {
		case UVS_OBJECT::FLY_FARMER:
			delete (uvsFlyFarmer *)pe;
			break;
		} //  case
	} //  while
}

uvsMechosType::uvsMechosType(PrmFile *pfile) {
	char *s;
	s = pfile->getAtom();
	name = new char[strlen(s) + 1];
	strcpy(name, s);

	type = atoi(pfile->getAtom());
	price = atoi(pfile->getAtom());		 //  цена
	sell_price = atoi(pfile->getAtom()); //  цена
	box[0] = atoi(pfile->getAtom());	 //  вместимость( количество слотов данного вида)
	box[1] = atoi(pfile->getAtom());	 //  вместимость( количество слотов данного вида)
	box[2] = atoi(pfile->getAtom());	 //  вместимость( количество слотов данного вида)
	box[3] = atoi(pfile->getAtom());	 //  вместимость( количество слотов данного вида)
	gamer_use = 0;
	gamer_kill = 0;
	MaxSpeed = atoi(pfile->getAtom());
	MaxArmor = atoi(pfile->getAtom());
	MaxEnergy = atoi(pfile->getAtom());
	DeltaEnergy = atoi(pfile->getAtom());
	DropEnergy = atoi(pfile->getAtom());
	DropTime = atoi(pfile->getAtom());
	MaxFire = atoi(pfile->getAtom());
	MaxWater = atoi(pfile->getAtom());
	MaxOxigen = atoi(pfile->getAtom());
	MaxFly = atoi(pfile->getAtom());
	MaxDamage = atoi(pfile->getAtom());
	MaxTeleport = atoi(pfile->getAtom());
	constractor = 0;
}

uvsWorld::uvsWorld(XStream &pfile) {
	int i, ii, count = 0;

	name = get_string(pfile);
	pfile > x_size;
	x_size = 1 << x_size;
	pfile > y_size;
	y_size = 1 << y_size;

	escTmax = sptTmax = pssTmax = 0;
	escT = NULL;
	sptT = NULL;
	pfile > gIndex;
	pfile > GamerVisit;
	if (gIndex < WORLD_MAX && gIndex != -1) {
		vangers::legacy::world_table()[gIndex] = this;
	} else {
		ErrH.Abort("uvsWorld::uvsWorld : not have it world in list");
	}

	pfile > count;
	uvsItem *pi;
	Pitem = NULL;
	for (i = 0; i < count; i++) {
		((listElem *)(pi = new uvsItem(pfile)))->link(Pitem);
	}

	/*	pfile > count;
		uvsCrypt *pc;
		Pcrypt = NULL;
		for( i = 0; i < count; i++){
			((listElem*)(pc = new uvsCrypt(pfile))) -> link(Pcrypt);
		}*/

	pfile > count;
	Panymal = NULL;
	for (i = 0; i < count; i++) {
		pfile > ii;
		switch (ii) {
		case UVS_OBJECT::FLY_FARMER:
			(new uvsFlyFarmer(pfile))->elink(Panymal);
			break;
		}
	}

	locked = 0;
}

void uvsWorld::save(XStream &pfile) {
	int i, count = 0;

	put_string(pfile, name);
	pfile < get_power(x_size);
	pfile < get_power(y_size);

	pfile < gIndex;
	pfile < GamerVisit;

	listElem *pi = Pitem;
	while (pi) {
		count++;
		pi = pi->next;
	}

	pfile < count;
	pi = Pitem;
	for (i = 0; i < count; i++) {
		((uvsItem *)pi)->save(pfile);
		pi = pi->next;
	}

	/*	count = 0;
		listElem *pc = Pcrypt;
		while(pc){
			count++;
			pc = pc -> next;
		}

		pfile < count;
		pc = Pcrypt;
		for( i = 0; i < count; i++){
			((uvsCrypt*)pc) -> save(pfile);
			pc = pc -> next;
		}
	*/
	count = 0;
	uvsElement *pe = Panymal;
	while (pe) {
		count++;
		pe = pe->enext;
	}

	pfile < count;
	pe = Panymal;
	for (i = 0; i < count; i++) {
		((uvsFlyFarmer *)pe)->save(pfile);
		pe = pe->enext;
	}
}

void uvsWorld::Quant(void) {
	uvsElement *pe = Panymal;

	if (gIndex != vangers::legacy::current_world()) {
		while (pe) {
			pe->Quant();
			pe = pe->enext;
		} //  while
	} //  if
}

uvsDolly *uvsWorld::generateDolly(int biosInd) {
	uvsDolly *pd = (uvsDolly *)DollyTail;
	while (pd) {
		if (pd->Pworld == this && pd->biosNindex == biosInd) {
			return NULL;
			break;
		}
		pd = (uvsDolly *)pd->next;
	}
	(pd = new uvsDolly(this, biosInd))->link(DollyTail);
	return pd;
}

uvsPassage *uvsWorld::getPassage(uvsWorld *aim) {
	for (int i = 0; i < pssTmax; i++)
		if (pssT[i]->Poutput == aim)
			return pssT[i];
	return NULL;
}

uvsEscave::uvsEscave(PrmFile *pfile, char *atom) {
	char *s;
	name = new char[strlen(atom) + 1];
	strcpy(name, atom);

	Pworld = (uvsWorld *)WorldTail->seekName(pfile->getAtom());
	Pshop = new uvsShop();

	Pshop->Price = new int[vangers::legacy::max_item_type() * 3];
	memset(Pshop->Price, 0, vangers::legacy::max_item_type() * 3 * sizeof(int));

	Pshop->ItemHere = new char[vangers::legacy::max_item_type()];
	memset(Pshop->ItemHere, 0, vangers::legacy::max_item_type() * sizeof(char));

	// #ifdef ZMOD_BETA
	//	//znfo - add /conlarver and cirtainer into shop
	//	if (NetworkON && z_my_server_data.mod_id==Z_MODS_TEST_ID) {
	//		if (GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CONLARVER,0) == NULL)
	//			Pshop->addItem(new uvsItem( UVS_ITEM_TYPE::CONLARVER));
	//		if (GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CIRTAINER,0) == NULL)
	//			Pshop->addItem(new uvsItem( UVS_ITEM_TYPE::CIRTAINER));
	//	}
	// #endif

	memset(PassagerStatistic, 0, WORLD_MAX * sizeof(int));
	PassagerFrom = 0;
	PassagerWait = 0;
	lastTabuTaskGood = 0;

	for (int i = 0; i < vangers::legacy::max_item_type(); i++)
		Pshop->Price[vangers::legacy::max_item_type() * 2 + i] = vangers::core::RollPriceWord(vangers::legacy::rndval());

	pos_x = atoi(pfile->getAtom());
	pos_y = atoi(pfile->getAtom());

	if (!Pworld)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	TradeCount = 0;
	Ptrade = NULL;
	Pgood = NULL;
	TabuTaskGood = 0;

	Pworld->escTmax++;
	Pitem = NULL;
	GamerVisit = 0;

	s = pfile->getAtom();
	uvsItem *pi = NULL;
	Pitem = NULL;

	if (strcmp(s, PrmNoneGame)) {
		int type;
		type = GetItem_as_name(s);

		if (type == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "TREASURE Name");
		pi = new uvsItem(type);
		pi->param1 = 0;
		pi->param2 = Pworld->gIndex;

		pi->link(Pitem);
	}

	s = pfile->getAtom();
	uvsTradeItem *pt;

	while (strcmp(s, PrmNoneGame)) {
		TradeCount++;
		(pt = new uvsTradeItem)->link(Ptrade);

		pt->type = GetItem_as_name(s);
		if (pt->type == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "GOODS Name");

		s = pfile->getAtom();
		pt->town_name = new char[strlen(s) + 1];
		strcpy(pt->town_name, s);

		s = pfile->getAtom();
	}

	locked = 0;
}

uvsEscave::~uvsEscave(void) {
	listElem *le;
	if (name)
		delete[] name;
	;
	delete Pshop;

	while (Ptrade) {
		le = Ptrade;
		Ptrade = Ptrade->next;
		delete ((uvsTradeItem *)le);
	}

	while (Pgood) {
		le = Pgood;
		Pgood = Pgood->next;
		delete ((uvsTradeItem *)le);
	}
}

uvsSpot::uvsSpot(PrmFile *pfile, char *atom) {
	name = new char[strlen(atom) + 1];
	strcpy(name, atom);

	TradeCount = 0;
	Pgood = NULL;
	Ptrade = NULL;
	Pitem = NULL;
	TabuTaskGood = 0;
	lastTabuTaskGood = 0;

	PassagerFrom = 0;
	PassagerWait = 0;
	Pworld = (uvsWorld *)WorldTail->seekName(pfile->getAtom());

	if (Pworld->escTmax) {
		Pshop = new uvsShop();

		Pshop->Price = new int[vangers::legacy::max_item_type() * 3];
		memset(Pshop->Price, 0, vangers::legacy::max_item_type() * 3 * sizeof(int));

		Pshop->ItemHere = new char[vangers::legacy::max_item_type()];
		memset(Pshop->ItemHere, 0, vangers::legacy::max_item_type() * sizeof(char));
		Pshop->ItemHere[0] = 1;

		for (int i = 0; i < vangers::legacy::max_item_type(); i++)
			Pshop->Price[vangers::legacy::max_item_type() * 2 + i] = vangers::core::RollPriceWord(vangers::legacy::rndval());
	} else
		Pshop = NULL;

	memset(PassagerStatistic, 0, WORLD_MAX * sizeof(int));

	pos_x = atoi(pfile->getAtom());
	pos_y = atoi(pfile->getAtom());

	if (!Pworld)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	Pworld->sptTmax++;
	locked = 0;
	GamerVisit = 0;

	char *s = pfile->getAtom();
	uvsItem *pi = NULL;
	Pitem = NULL;
	if (strcmp(s, PrmNoneGame)) {
		int type = GetItem_as_name(s);

		if (type == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "TREASURE Name");

		pi = new uvsItem(type);
		pi->param1 = 0;
		pi->param2 = Pworld->gIndex;

		pi->link(Pitem);
	}

	s = pfile->getAtom();
	uvsTradeItem *pt;

	while (strcmp(s, PrmNoneGame)) {
		TradeCount++;
		(pt = new uvsTradeItem)->link(Ptrade);

		pt->type = GetItem_as_name(s);
		if (pt->type == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "GOODS Name");

		s = pfile->getAtom();
		pt->town_name = new char[strlen(s) + 1];
		strcpy(pt->town_name, s);

		s = pfile->getAtom();
	}
}

void uvsEscave::link_good(void) {
	listElem *pt = Ptrade;
	uvsTradeItem *pl;
	uvsEscave *pe;
	uvsSpot *ps;

	while (pt) {
		if ((ps = (uvsSpot *)SpotTail->seekName(((uvsTradeItem *)pt)->town_name))) {
			(pl = new uvsTradeItem)->link(ps->Pgood);
			pl->type = ((uvsTradeItem *)pt)->type;
		} else if ((pe = (uvsEscave *)EscaveTail->seekName(((uvsTradeItem *)pt)->town_name))) {
			(pl = new uvsTradeItem)->link(pe->Pgood);
			pl->type = ((uvsTradeItem *)pt)->type;
		} else
			ErrH.Abort("uvsEscave::link_good - not town");
		pt = pt->next;
	} //  end while
}

int uvsEscave::SeekID(int type) {
	if (TabuTaskID <= type && ((TabuTaskID + TabuTaskCount) > type))
		return TabuTaskID;
	return -1;
}

int uvsSpot::SeekID(int type) {
	if (TabuTaskID <= type && ((TabuTaskID + TabuTaskCount) > type))
		return TabuTaskID;
	return -1;
}

int uvsEscave::ItemCoef(int type) {
	listElem *pt = Ptrade;

	while (pt) {
		if (((uvsTradeItem *)pt)->type == type) {
			int price = Pshop->Price[vangers::legacy::max_item_type() * 2 + type];
			return vangers::core::TradeCoef(price, Pbunch->currentStage);
		}
		pt = pt->next;
	} //  end while
	return 0;
}

int uvsSpot::ItemCoef(int type) {
	listElem *pt = Ptrade;

	while (pt) {
		if (((uvsTradeItem *)pt)->type == type) {
			int price = Pshop->Price[vangers::legacy::max_item_type() * 2 + type];
			return vangers::core::TradeCoef(price, Pworld->escT[0]->Pbunch->currentStage);
		}
		pt = pt->next;
	} //  end while
	return 0;
}

void uvsSpot::link_good(void) {
	listElem *pt = Ptrade;
	uvsTradeItem *pl;
	uvsEscave *pe;
	uvsSpot *ps;

	while (pt) {
		if ((ps = (uvsSpot *)SpotTail->seekName(((uvsTradeItem *)pt)->town_name))) {
			(pl = new uvsTradeItem)->link(ps->Pgood);
			pl->type = ((uvsTradeItem *)pt)->type;
		} else if ((pe = (uvsEscave *)EscaveTail->seekName(((uvsTradeItem *)pt)->town_name))) {
			(pl = new uvsTradeItem)->link(pe->Pgood);
			pl->type = ((uvsTradeItem *)pt)->type;
		} else
			ErrH.Abort("uvsSpot::link_good - not town");
		pt = pt->next;
	} //  end while
}

uvsSpot::~uvsSpot(void) {
	listElem *le;
	if (name)
		delete[] name;
	if (Pshop)
		delete Pshop;
	if (Pitem)
		delete (uvsItem *)Pitem;

	while (Ptrade) {
		le = Ptrade;
		Ptrade = Ptrade->next;
		delete ((uvsTradeItem *)le);
	}

	while (Pgood) {
		le = Pgood;
		Pgood = Pgood->next;
		delete ((uvsTradeItem *)le);
	}
}

int uvsEscave::may_go_away(uvsMechos *&Pm, int shape) {
	uvsMechos *_m = Pm;
	const vangers::core::EscaveDeparturePlan plan = vangers::core::PlanEscaveDeparture(
		locked != 0,
		Pworld->locked != 0,
		shape == UVS_VANGER_SHAPE::BUNCH_SLAVE,
		shape == UVS_VANGER_SHAPE::RANGER,
		Pbunch->biosNindex
	);
	if (!plan.can_leave)
		return 0;

	if (plan.sell_mech)
		Pshop->sellMechos(Pm);
	if (Pm && Pm != _m)
		Pm->color = plan.color;
	return Pm ? 1 : 0;
}

int uvsSpot::may_go_away(uvsMechos *&Pm) {
	const vangers::core::SpotDeparturePlan plan =
		vangers::core::PlanSpotDeparture(Pm != NULL, locked != 0, Pworld->locked != 0);
	if (plan.missing_mech)
		ErrH.Abort("uvsSpot::may_go_away - no mechos");

	return plan.can_leave ? 1 : 0;
}

uvsEscave::uvsEscave(XStream &pfile) {
	char *s;
	int count;

	name = get_string(pfile);
	s = get_string(pfile);
	TradeCount = 0;
	Ptrade = NULL;
	Pgood = NULL;
	Pworld = (uvsWorld *)WorldTail->seekName(s);
	Pshop = new uvsShop(pfile);
	delete[] s;

	// #ifdef ZMOD_BETA
	//	//znfo - add conlarver and cirtainer into shop
	//	if (NetworkON && z_my_server_data.mod_id==Z_MODS_TEST_ID) {
	//		if (GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CONLARVER,0) == NULL)
	//			Pshop->addItem(new uvsItem( UVS_ITEM_TYPE::CONLARVER));
	//		if (GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CIRTAINER,0) == NULL)
	//			Pshop->addItem(new uvsItem( UVS_ITEM_TYPE::CIRTAINER));
	//	}
	// #endif

	pfile > pos_x;
	pfile > pos_y;

	if (!Pworld)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	Pworld->escTmax++;
	pfile > locked;
	pfile > GamerVisit;

	pfile > count;
	uvsItem *pi;
	Pitem = NULL;
	int i;

	for (i = 0; i < count; i++) {
		((listElem *)(pi = new uvsItem(pfile)))->link(Pitem);
	}

	pfile > TradeCount;
	pfile > TabuTaskGood;

	if (uvsLoadVersion > 11)
		pfile > lastTabuTaskGood;
	else
		lastTabuTaskGood = TabuTaskGood;

	uvsTradeItem *pt;

	for (i = 0; i < TradeCount; i++) {
		(pt = new uvsTradeItem)->link(Ptrade);

		pfile > pt->type;
		pt->town_name = get_string(pfile);
	}

	uvsReadPassagerStatistic(pfile, PassagerStatistic);

	if (uvsLoadVersion > 7)
		pfile > PassagerFrom;
	else
		PassagerFrom = 0;

	if (uvsLoadVersion > 8)
		pfile > PassagerWait;
	else
		PassagerWait = 0;
}

uvsSpot::uvsSpot(XStream &pfile) {
	char *s;
	name = get_string(pfile);
	s = get_string(pfile);
	TradeCount = 0;
	Ptrade = NULL;
	Pgood = NULL;
	Pworld = (uvsWorld *)WorldTail->seekName(s);
	if (Pworld->escTmax) {
		Pshop = new uvsShop(pfile);
	} else
		Pshop = NULL;
	delete[] s;

	pfile > pos_x;
	pfile > pos_y;

	if (!Pworld)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	Pworld->sptTmax++;
	pfile > locked;
	pfile > GamerVisit;

	int count;
	pfile > count;
	uvsItem *pi;
	Pitem = NULL;
	int i;

	for (i = 0; i < count; i++) {
		((listElem *)(pi = new uvsItem(pfile)))->link(Pitem);
	}

	pfile > TradeCount;
	pfile > TabuTaskGood;

	if (uvsLoadVersion > 11)
		pfile > lastTabuTaskGood;
	else
		lastTabuTaskGood = TabuTaskGood;

	uvsTradeItem *pt;

	for (i = 0; i < TradeCount; i++) {
		(pt = new uvsTradeItem)->link(Ptrade);

		pfile > pt->type;
		pt->town_name = get_string(pfile);
	}

	uvsReadPassagerStatistic(pfile, PassagerStatistic);

	if (uvsLoadVersion > 7)
		pfile > PassagerFrom;
	else
		PassagerFrom = 0;

	if (uvsLoadVersion > 8)
		pfile > PassagerWait;
	else
		PassagerWait = 0;
}

void uvsEscave::save(XStream &pfile) {
	int i;
	int count;

	put_string(pfile, name);
	put_string(pfile, Pworld->name);
	Pshop->save(pfile);

	pfile < pos_x;
	pfile < pos_y;

	pfile < locked;
	pfile < GamerVisit;

	listElem *pi = Pitem;
	count = 0;
	while (pi) {
		count++;
		pi = pi->next;
	}

	pfile < count;
	pi = Pitem;
	for (int i = 0; i < count; i++) {
		((uvsItem *)pi)->save(pfile);
		pi = pi->next;
	}

	pfile < TradeCount;
	pfile < TabuTaskGood;
	pfile < lastTabuTaskGood;
	uvsTradeItem *pt = (uvsTradeItem *)Ptrade;

	for (i = 0; i < TradeCount; i++) {
		pfile < pt->type;
		put_string(pfile, pt->town_name);
		pt = (uvsTradeItem *)(pt->next);
	}

	uvsWritePassagerStatistic(pfile, PassagerStatistic);

	pfile < PassagerFrom;
	pfile < PassagerWait;
}

void uvsSpot::save(XStream &pfile) {
	put_string(pfile, name);
	put_string(pfile, Pworld->name);
	if (Pshop)
		Pshop->save(pfile);

	pfile < pos_x;
	pfile < pos_y;

	pfile < locked;
	pfile < GamerVisit;

	listElem *pi = Pitem;
	int count = 0;
	while (pi) {
		count++;
		pi = pi->next;
	}

	pfile < count;
	pi = Pitem;
	int i;
	for (i = 0; i < count; i++) {
		((uvsItem *)pi)->save(pfile);
		pi = pi->next;
	}

	pfile < TradeCount;
	pfile < TabuTaskGood;
	pfile < lastTabuTaskGood;

	uvsTradeItem *pt = (uvsTradeItem *)Ptrade;

	for (i = 0; i < TradeCount; i++) {
		pfile < pt->type;
		put_string(pfile, pt->town_name);
		pt = (uvsTradeItem *)(pt->next);
	}

	uvsWritePassagerStatistic(pfile, PassagerStatistic);
	pfile < PassagerFrom;
	pfile < PassagerWait;
}

void uvsShop::addMechos(uvsMechos *Pm) {
	((listElem *)Pm)->link(Pmechos);
}

void uvsShop::addItem(uvsItem *Pi) {
	((listElem *)Pi)->link(Pitem);
}

int uvsShop::FindMechos(int Type) {
	listElem *pm = Pmechos;
	while (pm) {
		if (((uvsMechos *)pm)->type == Type)
			return 1;
		pm = pm->next;
	}
	return 0;
}

void uvsShop::updateList(listElem *pl) {
	while (pl) {
		ItemHere[((uvsItem *)pl)->type] = 1;
		pl = pl->next;
	}
}

void uvsShop::get_list_from_ActInt(uvsActInt *&Mechos, uvsActInt *&Item) {
	uvsActInt *pa;
	uvsItem *pl;
	int dead_world = (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE);
	// Pmechos = NULL;

	int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	pa = Mechos;
	while (pa) {
		const vangers::core::MechosConstructorDecode decoded =
			vangers::core::DecodeMechosConstructor(Mechos->type, first_constr);
		Mechos->type = decoded.type;
		if (decoded.is_constructor) {
			vangers::legacy::mechos_table()[Mechos->type]->constractor = decoded.constructor;
		}
		(new uvsMechos(Mechos->type))->link(Pmechos);
		Mechos = (uvsActInt *)Mechos->next;
		delete (uvsActInt *)pa;
		pa = Mechos;
	}
	Mechos = NULL;

	pa = Item;
	while (pa) {
		int tmp_type = ActInt_to_Item(Item->type);
		const bool passenger_good = tmp_type == UVS_ITEM_TYPE::ELEEPOD ||
									tmp_type == UVS_ITEM_TYPE::BEEBOORAT ||
									tmp_type == UVS_ITEM_TYPE::ZEEX;
		const vangers::core::ShopImportDecision decision = vangers::core::PlanShopImport(
			vangers::legacy::item_table()[tmp_type]->type == UVS_ITEM_STATUS::GOODS,
			tmp_type == UVS_ITEM_TYPE::CONLARVER,
			dead_world != 0,
			passenger_good
		);

		if (decision.create_item) {
			(pl = new uvsItem(tmp_type))->link(Pitem);

			if (decision.copy_params) {
				pl->param1 = Item->param1;
				pl->param2 = Item->param2;
			}
		} else if (decision.reset_passenger_wait) {
			if (vangers::legacy::gamer()->Pescave)
				vangers::legacy::gamer()->Pescave->PassagerWait = 0;
			else
				vangers::legacy::gamer()->Pspot->PassagerWait = 0;
		} //  end if

		Item = (uvsActInt *)Item->next;
		delete (uvsActInt *)pa;
		pa = Item;
	}
	Item = NULL;
	updateList(Pitem);
}

void uvsVanger::addInventory(void) {
	//	DBGCHECK;
	int i;
	uvsItem *pi;
	char *ItemHere;

	if (Pescave)
		ItemHere = Pescave->Pshop->ItemHere;
	else
		ItemHere = Pspot->Pshop->ItemHere;

	if (!vangers::core::InventoryGrantAllowed(
			vangers::legacy::mechos_table()[Pmechos->type]->type == ((int)UVS_CAR_TYPE::RAFFA)
		))
		return;

	if (shape == UVS_VANGER_SHAPE::KILLER) {
		for (int i = 0; i < vangers::core::kKillerLoadout.heavy; ++i) {
			pi = new uvsItem(UVS_ITEM_TYPE::SPEETLE_SYSTEM_HEAVY);
			if (!addItem(pi))
				delete pi;
		}
		for (int i = 0; i < vangers::core::kKillerLoadout.light; ++i) {
			pi = new uvsItem(UVS_ITEM_TYPE::SPEETLE_SYSTEM_LIGHT);
			if (!addItem(pi))
				delete pi;
		}
		for (int i = 0; i < vangers::core::kKillerLoadout.ammo; ++i) {
			pi = new uvsItem(UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO1);
			addItem(pi, 1);
		}
	}

	i = vangers::core::SelectStockedSlot(
		[](int count) { return RND(count); },
		6,
		[ItemHere](int index) { return ItemHere[index] != 0; }
	);
	pi = new uvsItem(i);

	if (!addItem(pi)) {
		((uvsItem *)pi)->type = 0;
		if (!addItem(pi))
			delete pi;
	}

	if (!ItemHere[UVS_ITEM_TYPE::TERMINATOR]) {
		i = vangers::core::SelectStockedSlot(
			[](int count) { return RND(count); },
			6,
			[ItemHere](int index) { return ItemHere[index] != 0; }
		);
		pi = new uvsItem(i);
	} else {
		pi = new uvsItem(UVS_ITEM_TYPE::TERMINATOR);
	}

	if (!addItem(pi))
		delete (uvsItem *)pi;

	if (vangers::core::InventoryGrantsCopte(!RND(3), ItemHere[UVS_ITEM_TYPE::COPTE_RIG] != 0)) {
		pi = new uvsItem(UVS_ITEM_TYPE::COPTE_RIG);
		if (!addItem(pi))
			delete (uvsItem *)pi;
	}

	if (vangers::core::InventoryGrantsRadar(
			shape == UVS_VANGER_SHAPE::KILLER,
			shape == UVS_VANGER_SHAPE::CARAVAN,
			shape == UVS_VANGER_SHAPE::RANGER,
			shape == UVS_VANGER_SHAPE::THIEF
		) &&
		(ItemHere[UVS_ITEM_TYPE::RADAR_DEVICE])) {
		pi = new uvsItem(UVS_ITEM_TYPE::RADAR_DEVICE);

		if (!addItem(pi))
			delete (uvsItem *)pi;
	}
	//	DBGCHECK;
}

static vangers::core::TabutaskEraseTarget mapTabutaskTarget(int target);
static vangers::core::TabutaskEraseWork mapTabutaskWork(int work);

#ifdef VANGERS_SCRIPTING
static int uvsLiveTabutaskIndex(const uvsTabuTaskType *task) {
	if (task == nullptr || TabuTable == nullptr) {
		return -1;
	}
	for (int index = 0; index < MAX_TABUTASK; ++index) {
		if (TabuTable[index] == task) {
			return index;
		}
	}
	return -1;
}
#endif

void uvsTabuTaskType::activateVANGER(void) {
	uvsVanger *pv = FindFreeVanger();

	const vangers::core::TabutaskActivationPlan plan =
		vangers::core::PlanTabutaskActivation(mapTabutaskWork(work_on_target), pv->Pescave != NULL);
	if (plan.target == vangers::core::TabutaskActivationTarget::None && !plan.go_new_escave)
		return;

	if (plan.go_new_escave)
		pv->goNewEscave();

	switch (plan.target) {
	case vangers::core::TabutaskActivationTarget::FirstSpot:
		pv->set_target(pv->Pworld->sptT[0], UVS_TARGET::SPOT);
		break;
	case vangers::core::TabutaskActivationTarget::FirstEscave:
		pv->set_target(pv->Pworld->escT[0], UVS_TARGET::ESCAVE);
		break;
	case vangers::core::TabutaskActivationTarget::CurrentTown:
		if (pv->Pescave)
			pv->set_target(pv->Pescave, UVS_TARGET::ESCAVE);
		else
			pv->set_target(pv->Pspot, UVS_TARGET::SPOT);
		break;
	case vangers::core::TabutaskActivationTarget::None:
		break;
	}

	if (plan.position == vangers::core::TabutaskActivationPosition::CurrentTown) {
		if (pv->Pescave) {
			pv->pos_x = pv->Pescave->pos_x + 1024;
			pv->pos_y = pv->Pescave->pos_y;
		} else {
			pv->pos_x = pv->Pspot->pos_x + 1024;
			pv->pos_y = pv->Pspot->pos_y;
		}
	} else if (plan.position == vangers::core::TabutaskActivationPosition::FirstPassage) {
		pv->pos_x = pv->Pworld->pssT[0]->pos_x + 1024;
		pv->pos_y = pv->Pworld->pssT[0]->pos_y;
	}

	if (plan.add_inventory)
		pv->addInventory();
	if (plan.free_movement)
		pv->status = UVS_VANGER_STATUS::FREE_MOVEMENT;
	Ptarget = (uvsTarget *)pv;
}

void uvsTabuTaskType::activateDOLLY(void) {
	switch (work_on_target) {
	case UVS_TABUTASK_WORK::CHANGE_CYCLE:
		*real_count = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->nextCycle() + 1;
		break;
	};
}

static vangers::core::TabutaskEraseTarget mapTabutaskTarget(int target) {
	using Target = vangers::core::TabutaskEraseTarget;
	switch (target) {
	case UVS_TARGET::PASSAGE:
		return Target::Passage;
	case UVS_TARGET::RACE:
		return Target::Race;
	case UVS_TARGET::VANGERS:
		return Target::Vangers;
	case UVS_TARGET::ESCAVE:
		return Target::Escave;
	case UVS_TARGET::SPOT:
		return Target::Spot;
	case UVS_TARGET::DOLLY:
		return Target::Dolly;
	case UVS_TARGET::VANGER:
		return Target::Vanger;
	case UVS_TARGET::ITEM:
		return Target::Item;
	case UVS_TARGET::FLY_FARMER:
		return Target::FlyFarmer;
	case UVS_TARGET::SHEILD:
		return Target::Sheild;
	case UVS_TARGET::SWAMP:
		return Target::Swamp;
	case UVS_TARGET::WHIRLPOOL:
		return Target::Whirlpool;
	case UVS_TARGET::BEEB:
		return Target::Beeb;
	case UVS_TARGET::GRIB:
		return Target::Grib;
	case UVS_TARGET::HIVE:
		return Target::Hive;
	case UVS_TARGET::CRYPT:
		return Target::Crypt;
	case UVS_TARGET::RAFFA:
		return Target::Raffa;
	default:
		return Target::None;
	}
}

static vangers::core::TabutaskEraseWork mapTabutaskWork(int work) {
	using Work = vangers::core::TabutaskEraseWork;
	switch (work) {
	case UVS_TABUTASK_WORK::GO_OUT:
		return Work::GoOut;
	case UVS_TABUTASK_WORK::KILL:
		return Work::Kill;
	case UVS_TABUTASK_WORK::DEFENSE:
		return Work::Defense;
	case UVS_TABUTASK_WORK::DELIVER:
		return Work::Deliver;
	case UVS_TABUTASK_WORK::DELIVER_ONE:
		return Work::DeliverOne;
	case UVS_TABUTASK_WORK::DELIVER_OR:
		return Work::DeliverOr;
	case UVS_TABUTASK_WORK::END_CYCLE_IN_WATER:
		return Work::EndCycleInWater;
	case UVS_TABUTASK_WORK::CHANGE_CYCLE:
		return Work::ChangeCycle;
	default:
		return Work::None;
	}
}

int uvsTabuTaskType::Erase(int param1, int &param2) {
	const vangers::core::TabutaskErasePlan plan = vangers::core::PlanTabutaskErase(
		status == UVS_TABUTASK_STATUS::ACTIVE,
		mapTabutaskTarget(target),
		mapTabutaskWork(work_on_target)
	);
	if (!plan.active) {
		return 0;
	}

	if (plan.resolution == vangers::core::TabutaskResolution::Bad) {
		param2 |= ((int)(UVS_TABUTASK_STATUS::BAD) << 16);
		ShowTaskMessage(-luck);
		vangers::legacy::gamer_result().luck -= luck;
		if (vangers::legacy::gamer_result().luck < 0)
			vangers::legacy::gamer_result().luck = 0;
	} else if (plan.resolution == vangers::core::TabutaskResolution::Good) {
		param2 |= ((int)(UVS_TABUTASK_STATUS::GOOD) << 16);
		ShowTaskMessage(-luck);
		vangers::legacy::gamer_result().luck -= luck;
		if (vangers::legacy::gamer_result().luck < 0)
			vangers::legacy::gamer_result().luck = 0;

		if (plan.demote_target && ((uvsVanger *)Ptarget)->shape == UVS_VANGER_SHAPE::TABUTASK)
			((uvsVanger *)Ptarget)->shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;
	}

	status = UVS_TABUTASK_STATUS::SLEEP;
#ifdef VANGERS_SCRIPTING
	uvsLiveNotifyTabutaskEvent(
		UVS_LIVE_TABUTASK_ERASE,
		uvsLiveTabutaskIndex(this),
		plan.resolution == vangers::core::TabutaskResolution::Good
			? 1
			: (plan.resolution == vangers::core::TabutaskResolution::Bad ? -1 : 0)
	);
#endif
	return 1;
}

int uvsTabuTaskType::checkCycleEvent(int param1, int &param2) {
	const vangers::core::TabutaskCyclePlan plan = vangers::core::PlanTabutaskCycle(
		param1,
		cycle,
		status == UVS_TABUTASK_STATUS::ACTIVE,
		mapTabutaskTarget(target),
		mapTabutaskWork(work_on_target),
		FuckOFFinWater() != 0
	);
	if (!plan.triggers) {
		return 0;
	}

	if (plan.resolution == vangers::core::TabutaskResolution::Bad) {
		param2 |= ((int)(UVS_TABUTASK_STATUS::BAD) << 16);
		ShowTaskMessage(-luck);
		vangers::legacy::gamer_result().luck -= luck;
		if (vangers::legacy::gamer_result().luck < 0)
			vangers::legacy::gamer_result().luck = 0;
		status = UVS_TABUTASK_STATUS::SLEEP;
	} else if (plan.resolution == vangers::core::TabutaskResolution::Good) {
		param2 |= ((int)(UVS_TABUTASK_STATUS::GOOD) << 16);
		uvsChangeTownTabuTask(param2 & 0x0000FFFF);
		ShowTaskMessage(luck);
		vangers::legacy::gamer_result().luck += luck;
		if (vangers::legacy::gamer_result().luck > 100)
			vangers::legacy::gamer_result().luck = 100;
		status = UVS_TABUTASK_STATUS::OK;
	}

	if (plan.demote_target && ((uvsVanger *)Ptarget)->shape == UVS_VANGER_SHAPE::TABUTASK)
		((uvsVanger *)Ptarget)->shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;

#ifdef VANGERS_SCRIPTING
	uvsLiveNotifyTabutaskEvent(
		UVS_LIVE_TABUTASK_CYCLE,
		uvsLiveTabutaskIndex(this),
		plan.resolution == vangers::core::TabutaskResolution::Good
			? 1
			: (plan.resolution == vangers::core::TabutaskResolution::Bad ? -1 : 0)
	);
#endif
	return 1;
}

void uvsTabuTaskType::activate(void) {
	int i;

	if (status == UVS_TABUTASK_STATUS::ACTIVE)
		return;

	status = UVS_TABUTASK_STATUS::ACTIVE;

	switch (target) {
	case UVS_TARGET::RACE:
		break;
	case UVS_TARGET::DOLLY:
		*real_count = 0;
		activateDOLLY();
		break;
	case UVS_TARGET::VANGER:
		*real_count = 0;
		activateVANGER();
		break;
	case UVS_TARGET::VANGERS:
	case UVS_TARGET::ESCAVE:
	case UVS_TARGET::SPOT:
	case UVS_TARGET::PASSAGE:
	case UVS_TARGET::ITEM:
	case UVS_TARGET::FLY_FARMER:
	case UVS_TARGET::BEEB:
	case UVS_TARGET::GRIB:
	case UVS_TARGET::HIVE:
	case UVS_TARGET::CRYPT:
	case UVS_TARGET::WHIRLPOOL:
	case UVS_TARGET::SWAMP:
	case UVS_TARGET::SHEILD:
	case UVS_TARGET::RAFFA:
		for (i = 0; i < item_number; i++)
			real_count[i] = 0;
		break;
	case UVS_TARGET::NONE:
		break;
	};

#ifdef VANGERS_SCRIPTING
	uvsLiveNotifyTabutaskEvent(UVS_LIVE_TABUTASK_ACTIVATE, uvsLiveTabutaskIndex(this), 0);
#endif
}

void uvsVanger::get_list_from_ActInt(uvsActInt *&Item, uvsActInt *&Mechos) {
	uvsActInt *pa;
	uvsItem *pi;
	int _tabu_taskID_;
	int _tabu_taskCOUNT_;

	if (Pescave) {
		_tabu_taskID_ = Pescave->TabuTaskID;
		_tabu_taskCOUNT_ = Pescave->TabuTaskCount;
	} else {
		_tabu_taskID_ = Pspot->TabuTaskID;
		_tabu_taskCOUNT_ = Pspot->TabuTaskCount;
	}

	// Pitem = NULL;
	pa = Item;
	while (pa) {
		Item = (uvsActInt *)Item->next;
		(pi = new uvsItem(ActInt_to_Item(pa->type)))->link(Pitem);

		uvsDomChangeFromItem(pi->type, 1, 0);

		pi->param1 = pa->param1;
		pi->param2 = pa->param2;

		pi->pos_x = pa->pos_x;
		pi->pos_y = pa->pos_y;

		//		if ( (pi -> type == UVS_ITEM_TYPE::TABUTASK) && ((pi -> param2 & 0xFFFF0000)  ==
		// 0)){ 			TabuTable[pi -> param2 ] -> activate();
		//		}

		delete (uvsActInt *)pa;
		pa = Item;
	}
	Item = NULL;

	if (Mechos) {
		const int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
		const vangers::core::MechosConstructorDecode decoded =
			vangers::core::DecodeMechosConstructor(Mechos->type, first_constr);
		Mechos->type = decoded.type;
		Pmechos = new uvsMechos(Mechos->type);
		if (decoded.is_constructor)
			vangers::legacy::mechos_table()[Mechos->type]->constractor = decoded.constructor;

		SetMotorFile(vangers::legacy::mechos_table()[Pmechos->type]->type);
#ifndef _DEMO_
		Pmechos->color = Mechos->param1;
#else
		Pmechos->color = CAR_COLOR[Mechos->type];
#endif
		Pmechos->teleport = Mechos->param2;
		delete Mechos;
	}
	Mechos = NULL;

	//	uvsCheckItemOnTabuTask(Pitem, _tabu_taskID_, _tabu_taskCOUNT_, 0);

	pi = (uvsItem *)Pitem;

	uvsTabuTaskFlag = 0;
	while (pi) {
		const bool is_tabutask = pi->type == UVS_ITEM_TYPE::TABUTASK;
		const bool high_word_zero = (pi->param2 & 0xFFFF0000) == 0;
		const bool status_zero = is_tabutask && high_word_zero && !TabuTable[pi->param2]->status;
		const vangers::core::TabutaskItemScan scan =
			vangers::core::PlanTabutaskItemScan(is_tabutask, high_word_zero, status_zero);
		if (scan.activate) {
			if (scan.pending) {
				uvsTabuTaskX = pi->pos_x;
				uvsTabuTaskY = pi->pos_y;
				uvsTabuTaskFlag = 1;
			}

			TabuTable[pi->param2]->activate();
		}

		pi = (uvsItem *)pi->next;
	}

	pa = vangers::legacy::g_treasure_item();

	while (pa) {
		uvsActInt *pl = pa;
		pa = (uvsActInt *)pa->next;

		if (vangers::core::PlanTreasureImportItem(pl->type == ACI_RUBOX) ==
			vangers::core::TreasureImportItemAction::RemoveRubox) {
			vangers::legacy::gamer_result().rubbox_count--;
			pl->delink(vangers::legacy::g_treasure_item());
			delete pl;
		}
	} //  end while

	uvsItem *const town_item = Pescave ? (uvsItem *)Pescave->Pitem : (uvsItem *)Pspot->Pitem;
	const bool has_item = town_item != NULL;
	const bool stolen = has_item && vangers::core::TreasureWasStolen(town_item->param1);
	const vangers::core::TreasureImportFinalizePlan treasure_import =
		vangers::core::PlanTreasureImportFinalize(vangers::legacy::g_treasure_item() != NULL, has_item, stolen);

	if (treasure_import.clear_import) {
		if (town_item)
			town_item->param1 = 0;
		delete (uvsActInt *)vangers::legacy::g_treasure_item();
		vangers::legacy::g_treasure_item() = NULL;

	} else if (treasure_import.stolen_penalty) {
		Pworld->escT[0]->Pbunch->status |= (int)UVS_BUNCH_STATUS::KILL_GAMER;

		ShowDominanceMessage(-15);
		vangers::legacy::gamer_result().dominance = vangers::core::TheftDominancePenalty(vangers::legacy::gamer_result().dominance);

		if (treasure_import.reset_to_gamer)
			town_item->param1 = vangers::core::TreasureInGamer;
	}
}

void uvsShop::prepare_list_for_ActInt(uvsActInt *&Mechos, uvsActInt *&Item, int where) {
	listElem *pe;
	listElem *pb;
	listElem *pn;
	listElem *pl;
	uvsActInt *pd = NULL;
	uvsBunch *pm;
	int cq, mq;
	int priceQ;
	int color = -1;
	int raffa_on = 0;
	int dead_world = (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE);
	int m_count = 0;

#ifdef TOTAL_CASH
	aciUpdateCurCredits(799999);
#endif

	char *lm = new char[vangers::legacy::max_mechos_type()];
	char *li = new char[vangers::legacy::max_item_type()];

	memset(lm, 0, vangers::legacy::max_mechos_type());
	memset(li, 0, vangers::legacy::max_item_type());

	pb = NULL;
	pe = Pmechos;

	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		pm = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch;
		color = vangers::legacy::current_world();

		cq = pm->cycleTable[pm->currentStage].cirtQ;
		mq = pm->cycleTable[pm->currentStage].cirtMAX;
		priceQ = pm->cycleTable[pm->currentStage].priceQ;
	} else {
		pm = NULL;
		cq = mq = 1;
		priceQ = 100;
	}

	while (pe) {
		m_count++;
		if (vangers::legacy::mechos_table()[((uvsMechos *)pe)->type]->type == UVS_CAR_TYPE::RAFFA)
			raffa_on = 1;
#ifdef _DEMO_
		if (CAR_DEMO[((uvsMechos *)pe)->type])
#endif
			if ((!lm[((uvsMechos *)pe)->type]) || dead_world) {
				pn = new uvsActInt;

				int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;

				if ((((uvsMechos *)pe)->type) >= first_constr) {
					int _type = (((uvsMechos *)pe)->type) - first_constr;
					((uvsActInt *)pn)->type =
						first_constr + (_type << 2) +
						vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->constractor;

					if (vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->constractor == 3)
						((uvsActInt *)pn)->price = vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->price;
					else
						((uvsActInt *)pn)->price = 1;
					((uvsActInt *)pn)->sell_price =
						vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->sell_price;
					((uvsActInt *)pn)->param1 = color;
				} else {
					((uvsActInt *)pn)->type = (((uvsMechos *)pe)->type);

					((uvsActInt *)pn)->price = vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->price;
					((uvsActInt *)pn)->sell_price =
						vangers::legacy::mechos_table()[(((uvsMechos *)pe)->type)]->sell_price;
					((uvsActInt *)pn)->param1 = color;
				}

				if (((uvsActInt *)pn)->price != 1 && !vangers::legacy::network_on()) {
					vangers::core::MechTradePrice adjusted = vangers::core::AdjustMechTradePrice(
						((uvsActInt *)pn)->price,
						((uvsActInt *)pn)->sell_price,
						cq,
						mq,
						vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance,
						true
					);
					((uvsActInt *)pn)->price = adjusted.buy;
					((uvsActInt *)pn)->sell_price = adjusted.sell;

					if (((uvsActInt *)pn)->sell_price > ((uvsActInt *)pn)->price)
						((uvsActInt *)pn)->sell_price = ((uvsActInt *)pn)->price;

					if (dead_world)
						((uvsActInt *)pn)->sell_price = ((uvsActInt *)pn)->price = 0;
				}

//			 lm[((uvsMechos*)pe) -> type] = 1;
#ifdef _DEMO_
				((uvsActInt *)pn)->param1 = CAR_COLOR[(((uvsMechos *)pe)->type)];
#endif
				//			if (( ((uvsMechos*)pe) -> type) >= first_constr && dead_world){
				//				delete pn;
				//			} else
				pn->link(pb);
			}

		pl = pe;
		pe = pe->next;
		if (!lm[((uvsMechos *)pl)->type]) {
			lm[((uvsMechos *)pl)->type] = 1;

			((uvsMechos *)pl)->delink(Pmechos);
			/*;if ( pl == Pmechos ) Pmechos = pe;
			if(pl -> prev -> next) pl -> prev -> next = pe;
			if(pe)
				pe -> prev = pl -> prev;*/

			delete ((uvsMechos *)pl);
		}
	}

	if (!raffa_on && where) {
		pn = new uvsActInt;
		int _type_ = MAX_MECHOS_MAIN + RND(MAX_MECHOS_RAFFA);
		((uvsActInt *)pn)->type = _type_;

		((uvsActInt *)pn)->price = vangers::legacy::mechos_table()[_type_]->price;
		((uvsActInt *)pn)->sell_price = vangers::legacy::mechos_table()[_type_]->sell_price;
#ifndef _DEMO_
		((uvsActInt *)pn)->param1 = color;
#else
		((uvsActInt *)pn)->param1 = CAR_COLOR[((uvsActInt *)pn)->type];
#endif

		if (!vangers::legacy::network_on()) {
			vangers::core::MechTradePrice adjusted = vangers::core::AdjustMechTradePrice(
				((uvsActInt *)pn)->price,
				((uvsActInt *)pn)->sell_price,
				cq,
				mq,
				vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance,
				true,
				true
			);
			((uvsActInt *)pn)->price = adjusted.buy;
			((uvsActInt *)pn)->sell_price = adjusted.sell;
		} //  end if

		const vangers::core::MechTradePrice clamp = vangers::core::ClampMechTradePrice(
			((uvsActInt *)pn)->price, ((uvsActInt *)pn)->sell_price, dead_world != 0
		);
		((uvsActInt *)pn)->price = clamp.buy;
		((uvsActInt *)pn)->sell_price = clamp.sell;

		pn->link(pb);
	}

	Mechos = (uvsActInt *)pb;
	pb = NULL;

	delete[] lm;

	pe = Pitem;
	uvsItem *ps;

	int _coef_ = RND(11);

	while (pe) {
		int item_on = 0;

#ifndef ALL_ITEM_IN_SHOP
		if (!vangers::legacy::network_on() && ((uvsItem *)pe)->type == UVS_ITEM_TYPE::CIRTAINER) {
			item_on = 1;
			switch (vangers::legacy::gamer()->Pworld->gIndex) {
			case 0:
				// if (GamerResult.game_elr_result > 100)
				if (vangers::legacy::world_table()[0]->escT[0]->Pbunch->cycleTable[1].Pgame->all > 1)
					item_on = 0;
				break;
			case 1:
				if (vangers::legacy::gamer_result().game_ker_result >= 100)
					item_on = 0;
				if (vangers::legacy::gamer_result().game_pip_result >= 100)
					item_on = 0;
				break;
			case 2:
				if (vangers::legacy::gamer_result().game_zyk_result >= 100)
					item_on = 0;
				break;
			};
		}
#endif

		//		if( !( (!uvsItemTable[ ((uvsItem*)pe) -> type ] -> size && uvsItemTable[
		//((uvsItem*)pe) -> type ] -> type == UVS_ITEM_STATUS::WEAPON && (((uvsItem*)pe) -> type*2 >
		// ConTimer.hour) && (ConTimer.day == 1)) || 			(uvsItemTable[ ((uvsItem*)pe) ->
		// type ] -> type
		//== UVS_ITEM_STATUS::DEVICE && (((uvsItem*)pe) -> type - UVS_ITEM_TYPE::COPTE_RIG + 1) >
		// ConTimer.day) || item_on) ){
		if (!item_on) {
			pn = new uvsActInt;
			uvsActInt *entry = (uvsActInt *)pn;
			uvsItem *item = (uvsItem *)pe;
			const uvsItemType *item_type = vangers::legacy::item_table()[item->type];
			entry->type = item->ActIntType();
			entry->param1 = item->param1;
			entry->param2 = item->param2;
			switch (item_type->type) {
			case UVS_ITEM_STATUS::DEVICE:
			case UVS_ITEM_STATUS::WEAPON:
				if (!dead_world) {
					entry->param1 = item_type->param1;
					entry->param2 = item_type->param2;
				}
				break;
			case UVS_ITEM_STATUS::AMMO:
				entry->param1 = item_type->param1;
				entry->param2 = item_type->param2;
				break;
			default:
				break;
			};

			vangers::core::ShopItemPriceInput price_input;
			price_input.base_buy = Price[item->type];
			price_input.base_sell = Price[item->type + vangers::legacy::max_item_type()];
			price_input.status = item_type->type;
			price_input.param2 = entry->param2;
			price_input.terminator =
				item->type == UVS_ITEM_TYPE::TERMINATOR || item->type == UVS_ITEM_TYPE::TERMINATOR2;
			price_input.dead_world = dead_world != 0;
			price_input.network = vangers::legacy::network_on() != 0;
			price_input.cq = cq;
			price_input.mq = mq;
			price_input.goods_coefficient = _coef_;
			price_input.dominance = vangers::legacy::gamer_result().dominance;
			price_input.add_dominance = vangers::legacy::gamer_result().add_dominance;
			const vangers::core::ShopItemPrice item_price =
				vangers::core::ComputeShopItemPrice(price_input);
			entry->price = item_price.buy;
			entry->sell_price = item_price.sell;

			if (vangers::legacy::item_table()[(((uvsItem *)pe)->type)]->type != UVS_ITEM_STATUS::WEAPON ||
				!li[((uvsItem *)pe)->type] || dead_world) {
				if ((((uvsItem *)pe)->type) != UVS_ITEM_TYPE::TERMINATOR2 &&
					(((uvsItem *)pe)->type) != UVS_ITEM_TYPE::TERMINATOR)
					li[((uvsItem *)pe)->type] = 1;

				pn->link(pb);

				ps = (uvsItem *)pe;
				pe = pe->next;
				ps->delink(Pitem);
				delete ps;
			} else {
				pe = pe->next;
				delete pn;
			}
		} else {
			pe = pe->next;
		} //  end if

	} //  end while

	if (pd)
		pd->link(pb);
	/*	FreeList( Pitem );
		Pitem = NULL;*/

	Item = (uvsActInt *)pb;

	if (where) {
		pe = vangers::legacy::gamer()->Pescave->Pitem;
	} else {
		pe = vangers::legacy::gamer()->Pspot->Pitem;
	}

	if (vangers::legacy::g_treasure_item())
		ErrH.Abort("uvsShop::prepare_list_for_ActInt - unresolved treasure");

	pb = NULL;
	if (pe && !((uvsItem *)pe)->param1 &&
		vangers::core::LuckRollSucceeds(vangers::legacy::gamer_result().luck, vangers::legacy::gamer_result().add_luck, RND(100))) {
		pn = new uvsActInt;
		((uvsActInt *)pn)->type = (((uvsItem *)pe)->ActIntType());
		((uvsActInt *)pn)->param1 = 0;
		((uvsActInt *)pn)->param2 = (((uvsItem *)pe)->param2);

		((uvsActInt *)pn)->price = 1;
		((uvsActInt *)pn)->sell_price = 1;

		((uvsItem *)pe)->param1 = uvsTreasureInShop;

		pn->link(pb);
	}

	//	if (GamerResult.rubbox_count < 2 && !where && (!strcmp(Gamer ->Pspot -> name, "Ogorod")) &&
	//(GamerResult.luck + GamerResult.add_luck > RND(30)) ){
	if (!where &&
		vangers::core::RubboxEligible(
			vangers::legacy::gamer_result().rubbox_count, dgD->bStatus, !strcmp(vangers::legacy::gamer()->Pspot->name, "Ogorod")
		) &&
		vangers::core::LuckRollSucceeds(vangers::legacy::gamer_result().luck, vangers::legacy::gamer_result().add_luck, RND(30))) {
		pn = new uvsActInt;
		((uvsActInt *)pn)->type = ACI_RUBOX;
		((uvsActInt *)pn)->param1 = vangers::legacy::item_table()[UVS_ITEM_TYPE::RUBBOX]->param1;
		((uvsActInt *)pn)->param2 = vangers::legacy::item_table()[UVS_ITEM_TYPE::RUBBOX]->param2;
		((uvsActInt *)pn)->price = 1;
		((uvsActInt *)pn)->sell_price = 1;

		vangers::legacy::gamer_result().rubbox_count++;
		pn->link(pb);
	}

	vangers::legacy::g_treasure_item() = (uvsActInt *)pb;
	delete[] li;
}

void uvsVanger::prepare_list_for_ActInt(
	uvsActInt *&Item,
	uvsActInt *&Mechos,
	uvsShop *ps,
	int where
) {
	listElem *pe;
	listElem *pb;
	listElem *pn;
	listElem *pg;
	uvsBunch *pm;
	int cq, mq;
	int priceQ;
	int _tabu_taskID_;
	int _tabu_taskCOUNT_;
	int dead_world;

	if (where) {
		pg = Pescave->Pgood;
		_tabu_taskID_ = Pescave->TabuTaskID;
		_tabu_taskCOUNT_ = Pescave->TabuTaskCount;
	} else {
		pg = Pspot->Pgood;
		_tabu_taskID_ = Pspot->TabuTaskID;
		_tabu_taskCOUNT_ = Pspot->TabuTaskCount;
	}

	if (Pworld->escTmax)
		dead_world = (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE);
	else {
		dead_world = 0;
		_tabu_taskID_ = -1;
		_tabu_taskCOUNT_ = 0;
	}

	if (Pworld->escTmax) {
		pm = Pworld->escT[0]->Pbunch;

		cq = pm->cycleTable[pm->currentStage].cirtQ;
		mq = pm->cycleTable[pm->currentStage].cirtMAX;
		priceQ = pm->cycleTable[pm->currentStage].priceQ;
	} else {
		pm = NULL;
		cq = mq = 1;
		priceQ = 100;
	}
	pb = NULL;

	if (Pmechos) {
		pn = new uvsActInt;
		int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;

		const vangers::core::MechConstructorEncode encoded = vangers::core::EncodeMechosConstructor(
			Pmechos->type,
			first_constr,
			vangers::legacy::mechos_table()[Pmechos->type]->constractor,
			vangers::legacy::mechos_table()[Pmechos->type]->price
		);
		((uvsActInt *)pn)->type = encoded.type;
		((uvsActInt *)pn)->price = encoded.price;
		((uvsActInt *)pn)->sell_price = vangers::legacy::mechos_table()[Pmechos->type]->sell_price;
		((uvsActInt *)pn)->param1 = Pmechos->color;
		((uvsActInt *)pn)->param2 = Pmechos->teleport;

		if (!vangers::legacy::network_on()) {
			vangers::core::MechTradePrice adjusted = vangers::core::AdjustMechTradePrice(
				((uvsActInt *)pn)->price,
				((uvsActInt *)pn)->sell_price,
				cq,
				mq,
				vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance,
				vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax != 0,
				true
			);
			((uvsActInt *)pn)->price = adjusted.buy;
			((uvsActInt *)pn)->sell_price = adjusted.sell;
		} //  end if

		if (ChangeArmor != -1) {
			((uvsActInt *)pn)->sell_price =
				((uvsActInt *)pn)->sell_price *
				(1.0 + (((ChangeArmor >> 16) - vangers::legacy::mechos_table()[Pmechos->type]->MaxArmor) /
						   double(vangers::legacy::mechos_table()[Pmechos->type]->MaxArmor * 2.0)));
		}

		const vangers::core::MechTradePrice clamp = vangers::core::ClampMechTradePrice(
			((uvsActInt *)pn)->price, ((uvsActInt *)pn)->sell_price, dead_world != 0
		);
		((uvsActInt *)pn)->price = clamp.buy;
		((uvsActInt *)pn)->sell_price = clamp.sell;

		pn->link(pb);
	}

	Mechos = (uvsActInt *)pb;

	pb = NULL;
	pe = Pitem;

	while (pe) {
		pn = new uvsActInt;
		((uvsActInt *)pn)->type = (((uvsItem *)pe)->ActIntType());
		((uvsActInt *)pn)->param1 = (((uvsItem *)pe)->param1);
		((uvsActInt *)pn)->param2 = (((uvsItem *)pe)->param2);
		((uvsActInt *)pn)->pos_x = (((uvsItem *)pe)->pos_x);
		((uvsActInt *)pn)->pos_y = (((uvsItem *)pe)->pos_y);

		if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
			((uvsActInt *)pn)->price = ps->Price[(((uvsItem *)pe)->type)];
			((uvsActInt *)pn)->sell_price = ps->Price[(((uvsItem *)pe)->type) + vangers::legacy::max_item_type()];

			switch (vangers::legacy::item_table()[(((uvsItem *)pe)->type)]->type) {
			case UVS_ITEM_STATUS::DEVICE:
			case UVS_ITEM_STATUS::WEAPON: {
				const bool terminator = ((uvsItem *)pe)->type == UVS_ITEM_TYPE::TERMINATOR ||
										((uvsItem *)pe)->type == UVS_ITEM_TYPE::TERMINATOR2;
				const vangers::core::ExportPrice adjusted = vangers::core::AdjustDeviceExportPrice(
					((uvsActInt *)pn)->price,
					((uvsActInt *)pn)->sell_price,
					((uvsActInt *)pn)->param2,
					vangers::legacy::item_table()[((uvsItem *)pe)->type]->param2,
					terminator,
					vangers::legacy::network_on() != 0,
					cq,
					mq
				);
				((uvsActInt *)pn)->price = adjusted.buy;
				((uvsActInt *)pn)->sell_price = adjusted.sell;
				break;
			}
			case UVS_ITEM_STATUS::AMMO: {
				const vangers::core::ExportPrice adjusted = vangers::core::AdjustAmmoExportPrice(
					((uvsActInt *)pn)->price,
					((uvsActInt *)pn)->sell_price,
					((uvsActInt *)pn)->param2,
					vangers::legacy::network_on() != 0,
					cq,
					mq
				);
				((uvsActInt *)pn)->price = adjusted.buy;
				((uvsActInt *)pn)->sell_price = adjusted.sell;
				break;
			}
			case UVS_ITEM_STATUS::ARTIFACT:
				break;
			case UVS_ITEM_STATUS::GOODS:
				if (((uvsItem *)pe)->type == UVS_ITEM_TYPE::ELEECH ||
					((uvsItem *)pe)->type == UVS_ITEM_TYPE::WEEZYK) {
					((uvsActInt *)pn)->sell_price *=
						vangers::core::GoodPriceCoefficient(((uvsItem *)pe)->param1);
				} else if (((uvsItem *)pe)->type == UVS_ITEM_TYPE::TABUTASK) {
					int _ID_ = ((uvsItem *)pe)->param2 & 0x0000FFFF;
					((uvsActInt *)pn)->sell_price = 0;

					if (vangers::core::TabutaskCashEligible(
							_ID_,
							_tabu_taskID_,
							_tabu_taskCOUNT_,
							((uvsActInt *)pn)->type,
							TABUTASK_GOOD
						)) {
						((uvsActInt *)pn)->sell_price = TabuTable[_ID_]->cash;
					}
				} else if (!dgAbortStatus &&
						   (((uvsItem *)pe)->type == UVS_ITEM_TYPE::ELEEPOD ||
							   ((uvsItem *)pe)->type == UVS_ITEM_TYPE::BEEBOORAT ||
							   ((uvsItem *)pe)->type == UVS_ITEM_TYPE::ZEEX)) {
					const vangers::core::PassengerBountyKind bounty_kind =
						((uvsItem *)pe)->type == UVS_ITEM_TYPE::ELEEPOD
							? vangers::core::PassengerBountyKind::Eleepod
						: ((uvsItem *)pe)->type == UVS_ITEM_TYPE::BEEBOORAT
							? vangers::core::PassengerBountyKind::Beeboorat
							: vangers::core::PassengerBountyKind::Zeex;
					const vangers::core::PassengerBountyPlan bounty =
						vangers::core::PlanPassengerBounty(
							bounty_kind,
							dgAbortStatus != 0,
							_tabu_taskID_,
							((uvsItem *)pe)->param2 >> 16
						);
					if (bounty.delivered) {
						uvs_aciKillOneItem(
							((uvsActInt *)pn)->type,
							((uvsActInt *)pn)->pos_x,
							((uvsActInt *)pn)->pos_y
						);

						aciUpdateCurCredits(aciGetCurCredits() + bounty.credits);
						delete (uvsActInt *)pn;
						pn = NULL;
					}
					break;
				} else {
					uvsTradeItem *pl = (uvsTradeItem *)pg;
					while (pl) {
						if (pl->type == ((uvsItem *)pe)->type) {
							const int coef = (((uvsItem *)pe)->param1 & 0x0000FFFF);
							((uvsActInt *)pn)->sell_price =
								vangers::core::ApplyExportTradeCoefficient(
									((uvsActInt *)pn)->sell_price, coef
								);
							break;
						} //  end if
						pl = (uvsTradeItem *)pl->next;
					} //  end while

					if (!pl) {
						int coef = ((uvsItem *)pe)->GetCoef();

						if (coef < 0)
							ErrH.Abort("uvsItem :: dont have town");

						((uvsActInt *)pn)->sell_price =
							vangers::core::SellPrice(((uvsActInt *)pn)->sell_price, coef);
					} //  end  if

					if (((uvsItem *)pe)->type == UVS_ITEM_TYPE::KERNOBOO ||
						((uvsItem *)pe)->type == UVS_ITEM_TYPE::PIPETKA) {
						((uvsActInt *)pn)->sell_price *= ((uvsItem *)pe)->param2;
						((uvsActInt *)pn)->price *= ((uvsItem *)pe)->param2;
					}
					//					((uvsActInt*)pn) -> price = ((uvsActInt*)pn) -> sell_price;
				} //  end if
				break;
			case UVS_ITEM_STATUS::THING:
			case UVS_ITEM_STATUS::TREASURE:
			case UVS_ITEM_STATUS::MECHOS_PART:
				break;
			};
		} else {
			((uvsActInt *)pn)->price = 1;
			((uvsActInt *)pn)->sell_price = 1;
		}

		if (pn) {
			if (((uvsItem *)pe)->type != UVS_ITEM_TYPE::TABUTASK && !vangers::legacy::network_on()) {
				const vangers::core::ExportPrice adjusted = vangers::core::AdjustExportDominance(
					((uvsActInt *)pn)->price,
					((uvsActInt *)pn)->sell_price,
					vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance
				);
				((uvsActInt *)pn)->price = adjusted.buy;
				((uvsActInt *)pn)->sell_price = adjusted.sell;
			}

			const bool rotten = ((uvsActInt *)pn)->type == ACI_DEAD_ELEECH ||
								((uvsActInt *)pn)->type == ACI_ROTTEN_KERNOBOO ||
								((uvsActInt *)pn)->type == ACI_ROTTEN_PIPETKA ||
								((uvsActInt *)pn)->type == ACI_ROTTEN_WEEZYK;
			const vangers::core::ExportPrice finalized = vangers::core::FinalizeExportPrice(
				((uvsActInt *)pn)->price, ((uvsActInt *)pn)->sell_price, rotten, dead_world != 0
			);
			((uvsActInt *)pn)->price = finalized.buy;
			((uvsActInt *)pn)->sell_price = finalized.sell;

			pn->link(pb);
		}
		pe = pe->next;
	}

	Item = (uvsActInt *)pb;

	if (Pworld->escTmax) {
		if (where)
			aciUpdateCurCredits(aciGetCurCredits() + sellCirt() * 400);
		uvsCheckItemOnTabuTask(Pitem, _tabu_taskID_, _tabu_taskCOUNT_);
		if (!dgAbortStatus)
			vangers::legacy::gamer_result().game_result = game_result(vangers::legacy::cur_location_name());
		else
			vangers::legacy::gamer_result().game_result = 0;
	}

	if (Pmechos) {
		delete Pmechos;
		Pmechos = NULL;
	}

	FreeList(Pitem);
	Pitem = NULL;

	/*	if (where){
			pe = Pescave -> Pitem;
		} else {
			pe = Pspot -> Pitem;
		}

		if (GTreasureItem) ErrH.Abort("uvsVanger::prepare_list_for_ActInt - unresolved treasure");

		pb = NULL;
		if(pe && !((uvsItem*)pe) -> param1 && (GamerResult.luck + GamerResult.add_luck > RND(100))
	   ){ pn = new uvsActInt;
			 ((uvsActInt*)pn) -> type = ( ((uvsItem*)pe) -> ActIntType());
			 ((uvsActInt*)pn) -> param1 = 0;
			 ((uvsActInt*)pn) -> param2 = ( ((uvsItem*)pe) -> param2);

			 ((uvsActInt*)pn) -> price = 1;
			 ((uvsActInt*)pn) -> sell_price = 1;

			 ((uvsItem*)pe) -> param1 = uvsTreasureInShop;

			 pn -> link(pb);
		}

		if (!where && (!strcmp(Pspot -> name, "Ogorod")) && (GamerResult.luck + GamerResult.add_luck
	   > RND(30)) ){ pn = new uvsActInt;
			 ((uvsActInt*)pn) -> type = ACI_RUBOX;
			 ((uvsActInt*)pn) -> param1 = uvsItemTable[UVS_ITEM_TYPE::RUBBOX] -> param1;
			 ((uvsActInt*)pn) -> param2 = uvsItemTable[UVS_ITEM_TYPE::RUBBOX] -> param2;
			 ((uvsActInt*)pn) -> price = 1;
			 ((uvsActInt*)pn) -> sell_price = 1;
			 pn -> link(pb);
		}

		GTreasureItem = (uvsActInt*)pb;*/
}

void uvsShop::sellMechos(uvsMechos *&Pm, int type) {
	int last_type = type;
	int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	if (!Pmechos)
		return;

	if (!type)
		type = ~0;

	if (Pm) {
		addMechos(Pm);
	}

	if (last_type) {
		std::vector<uvsMechos *> mechos;
		for (uvsMechos *p = (uvsMechos *)Pmechos; p; p = (uvsMechos *)p->next)
			mechos.push_back(p);
		const int choice = vangers::core::SelectStatusMechForSale(
			static_cast<int>(mechos.size()),
			[&](int i) { return mechos[i]->type >= first_constr; },
			[&](int i) { return vangers::legacy::mechos_table()[mechos[i]->type]->price; },
			[&](int i) { return (mechos[i]->status & type) != 0; }
		);
		Pm = choice >= 0 ? mechos[choice] : NULL;
	} else {
		char *MechosHere = new char[first_constr];
		memset(MechosHere, 0, first_constr);

		uvsMechos *_pm_ = (uvsMechos *)Pmechos;
		while (_pm_) {
			if (_pm_->type < first_constr)
				MechosHere[_pm_->type] = 1;
			_pm_ = (uvsMechos *)_pm_->next;
		} //  end while

		const int _i_ = vangers::core::SelectStockedSlot(
			[](int n) { return static_cast<int>(RND(n)); },
			first_constr,
			[&](int type) { return MechosHere[type] != 0; }
		);

		_pm_ = (uvsMechos *)Pmechos;
		while (_pm_) {
			if (_pm_->type == _i_)
				break;
			_pm_ = (uvsMechos *)_pm_->next;
		} //  end while

		delete[] MechosHere;
		Pm = _pm_;
	}

	if (Pm && (Pm->type < first_constr)) {
		Pm->delink(Pmechos);
		Pm->sort();
		/*		if (((listElem*)Pm) == Pmechos ){
					Pmechos = Pmechos -> next;
					if (Pmechos)
						Pmechos -> prev = Pm -> prev;
				} else {
					if (Pm -> next)
						Pm -> next -> prev = Pm -> prev;
					else
						Pmechos -> prev = Pm -> prev;
					Pm -> prev -> next = Pm -> next;
				}*/
	} else {
		Pm = (uvsMechos *)Pmechos;

		if (Pm->type >= first_constr) {
			Pm = new uvsMechos(0);
			Pm->sort();
			return;
		} else {
			Pm->delink(Pmechos);
			Pm->sort();
			return;
		}

		/*		Pmechos = Pmechos -> next;
				if (Pmechos)
					Pmechos -> prev = Pm -> prev;*/
		return;
	}
}

/*void uvsShop::sellItem(uvsItem*& Pi, int& cash){
	if ( !Pitem ) return;

	//if (Pi) additem( Pi );

	Pi = (uvsItem*)Pitem;
	Pitem = Pitem -> next;
	if(Pitem) {
		Pitem -> prev = (listElem*)Pi -> prev;
	}
} */

uvsPassage::uvsPassage(PrmFile *pfile, char *atom) {
	name = new char[strlen(atom) + 1];
	strcpy(name, atom);

	Pworld = (uvsWorld *)WorldTail->seekName(pfile->getAtom());
	Poutput = (uvsWorld *)WorldTail->seekName(pfile->getAtom());

	pos_x = atoi(pfile->getAtom());
	pos_y = atoi(pfile->getAtom());

	if (!Pworld || !Poutput)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	Pworld->pssTmax++;
	locked = 0;
	// world_locked = 0;
}

uvsPassage::~uvsPassage(void) {
	if (name) {
		delete[] name;
	}
}

uvsPassage::uvsPassage(XStream &pfile) {
	char *s;
	name = get_string(pfile);
	s = get_string(pfile);

	Pworld = (uvsWorld *)WorldTail->seekName(s);
	delete[] s;

	s = get_string(pfile);
	Poutput = (uvsWorld *)WorldTail->seekName(s);
	delete[] s;

	pfile > pos_x;
	pfile > pos_y;

	if (!Pworld || !Poutput)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "World Name");
	if (pos_x < 0 || pos_x >= Pworld->x_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_x");
	if (pos_y < 0 || pos_y >= Pworld->y_size)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "pos_y");

	Pworld->pssTmax++;
	pfile > locked;
	// world_locked = 0;
}

void uvsPassage::save(XStream &pfile) {
	put_string(pfile, name);
	put_string(pfile, Pworld->name);
	put_string(pfile, Poutput->name);

	pfile < pos_x;
	pfile < pos_y;

	pfile < locked;
}

uvsCultGame::uvsCultGame(PrmFile *pfile, char *atom) {
	int i;
	char *s;
	listElem *ps;

	for (i = 0; i < GAME_MAX; i++)
		if (!strcmp(atom, PrmGameName[i]))
			break;
	if (i == GAME_MAX)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Game Name");
	GameType = i;

	switch (GameType) {
	case UVS_GAME_TYPE::RACE:
		s = pfile->getAtom();
		ps = (uvsEscave *)EscaveTail->seekName(s);
		if (!ps) {
			ps = (uvsSpot *)SpotTail->seekName(s);
			if (!ps)
				ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Town");
			townBeg = ps;
			typeTownBeg = UVS_TOWN::SPOT;
		} else {
			townBeg = ps;
			typeTownBeg = UVS_TOWN::ESCAVE;
		}

		s = pfile->getAtom();
		i = GetItem_as_name(s);
		if (i == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "GOODS Name");
		GoodsTypeBeg = i;

		GoodsTypeBegCount = atoi(pfile->getAtom());

		s = pfile->getAtom();
		ps = (uvsEscave *)EscaveTail->seekName(s);
		if (!ps) {
			ps = (uvsSpot *)SpotTail->seekName(s);
			if (!ps)
				ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Town");
			townEnd = (listElem *)ps;
			typeTownEnd = UVS_TOWN::SPOT;
		} else {
			townEnd = (listElem *)ps;
			typeTownEnd = UVS_TOWN::ESCAVE;
		}

		s = pfile->getAtom();
		i = GetItem_as_name(s);
		if (i == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "GOODS Name");
		GoodsTypeEnd = i;

		GoodsTypeEndCount = atoi(pfile->getAtom());
		result = 0;
		if (GoodsTypeBegCount)
			GoodsBegCount = GoodsTypeBegCount;
		else
			GoodsBegCount = V_RACE_VANGER;
		GoodsEndCount = 0;

		s = pfile->getAtom();
		i = GetItem_as_name(s);
		// if ( i == -1 )
		//	ErrH.Abort(PrmWrongValue,XERR_USER,-1,"GOODS Name");
		GoodsTypeLast = i;

		total = start = flag = first = all = sucks = 0;
		score = NULL;
		break;
	case UVS_GAME_TYPE::HARVEST:
		townBeg = NULL;
		typeTownBeg = -1;

		s = pfile->getAtom();
		i = GetItem_as_name(s);
		if (i == -1)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "GOODS Name");
		GoodsTypeBeg = i;

		GoodsTypeBegCount = atoi(pfile->getAtom());

		s = pfile->getAtom();
		ps = (uvsEscave *)EscaveTail->seekName(s);
		if (!ps) {
			ps = (uvsSpot *)SpotTail->seekName(s);
			if (!ps)
				ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Town");
			townEnd = (listElem *)ps;
			typeTownEnd = UVS_TOWN::SPOT;
		} else {
			townEnd = (listElem *)ps;
			typeTownEnd = UVS_TOWN::ESCAVE;
		}

		GoodsTypeEnd = -1;

		s = pfile->getAtom();
		i = GetItem_as_name(s);
		GoodsTypeLast = i;

		score = new uchar[V_MAX_VANGER];
		memset(score, 0, V_MAX_VANGER);

		total = start = flag = first = all = sucks = 0;
		break;
	}
}

uvsBunch::uvsBunch(PrmFile *pfile, char *atom) {
	status = 0;
	Pescave = (uvsEscave *)EscaveTail->seekName(atom);
	Pescave->Pbunch = this;

	char *s = pfile->getAtom();
	int i;
	for (i = 0; i < BIOS_MAX; i++)
		if (!strcasecmp(s, BIOS_NAMES[i]))
			break;
	if (i == BIOS_MAX)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Bios Name");
	biosNindex = i;

	cycleN = atoi(pfile->getAtom());
	if (cycleN <= 0)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "cycleN");

	cycleTable = new uvsCultStage[cycleN];
	for (i = 0; i < cycleN; i++) {
		s = pfile->getAtom();
		cycleTable[i].name = new char[strlen(s) + 1];
		strcpy(cycleTable[i].name, s);

		cycleTable[i].cirtMAX = atoi(pfile->getAtom());
		cycleTable[i].time = atoi(pfile->getAtom()) * 60;
		cycleTable[i].priceQ = atoi(pfile->getAtom());
		cycleTable[i].GamerCirt = 0;

		if (cycleTable[i].cirtMAX <= 0)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "cirtQ");
		cycleTable[i].cirtQ = 0;

		s = pfile->getAtom();
		cycleTable[i].pal_name = new char[strlen(s) + 1];
		strcpy(cycleTable[i].pal_name, s);

		s = pfile->getAtom();
		if (strcmp(s, PrmNoneGame)) {
			cycleTable[i].Pgame = new uvsCultGame(pfile, s);

			// ErrH.Abort(PrmWrongValue,XERR_USER,-1,"Game");
		} else
			cycleTable[i].Pgame = NULL;
	}

	currentStage = RND(cycleN);

	for (i = 0; i < cycleN; i++) {
		int out = 0;
		while (!out) {
			out = 1;
			cycleTable[i].Pdolly =
				vangers::legacy::world_table()[getRW(Pescave->Pworld->gIndex)]->generateDolly(biosNindex);
			if (cycleTable[i].Pdolly == NULL)
				out = 0;
		} //  end while
	} //  end for i

	randVRes();

	if (cycleTable[currentStage].Pgame)
		begin_game();
}

uvsBunch::~uvsBunch(void) {
	int i;
	if (cycleN) {
		for (i = 0; i < cycleN; i++) {
			cycleTable[i].free();
		}
		delete[] cycleTable;
	}
}

void uvsCultStage::free(void) {
	if (name) {
		delete[] name;
	}
	name = NULL;
	if (pal_name) {
		delete[] pal_name;
	}
	pal_name = NULL;
	if (Pgame) {
		delete Pgame;
	}
	Pgame = NULL;
	Pdolly = NULL;
}

uvsBunch::uvsBunch(XStream &pf, PrmFile *pfile, char *atom) {
	Pescave = (uvsEscave *)EscaveTail->seekName(atom);
	Pescave->Pbunch = this;

	char *s = pfile->getAtom();
	int i, j;

	for (i = 0; i < BIOS_MAX; i++)
		if (!strcasecmp(s, BIOS_NAMES[i]))
			break;
	if (i == BIOS_MAX)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Bios Name");
	biosNindex = i;

	cycleN = atoi(pfile->getAtom());
	if (cycleN <= 0)
		ErrH.Abort(PrmWrongValue, XERR_USER, -1, "cycleN");

	cycleTable = new uvsCultStage[cycleN];
	for (i = 0; i < cycleN; i++) {
		s = pfile->getAtom();
		cycleTable[i].name = new char[strlen(s) + 1];
		strcpy(cycleTable[i].name, s);

		cycleTable[i].cirtMAX = atoi(pfile->getAtom());
		cycleTable[i].time = atoi(pfile->getAtom()) * 60;
		cycleTable[i].priceQ = atoi(pfile->getAtom());
		if (cycleTable[i].cirtMAX <= 0)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "cirtQ");
		// cycleTable[i].cirtQ = 0;

		s = pfile->getAtom();
		cycleTable[i].pal_name = new char[strlen(s) + 1];
		strcpy(cycleTable[i].pal_name, s);

		s = pfile->getAtom();
		if (strcmp(s, PrmNoneGame)) {
			cycleTable[i].Pgame = new uvsCultGame(pfile, s);

			// ErrH.Abort(PrmWrongValue,XERR_USER,-1,"Game");
		} else
			cycleTable[i].Pgame = NULL;
	}

	loadState(pf);
	randVRes();
}

void uvsBunch::loadState(XStream &pf) {
	int i, j;
	for (i = 0; i < cycleN; i++) {
		pf > cycleTable[i].cirtQ;
		pf > cycleTable[i].GamerCirt;

		if (uvsLoadVersion < 5)
			cycleTable[i].GamerCirt = 4;

		if (cycleTable[i].Pgame) {
			pf > cycleTable[i].Pgame->GoodsBegCount;
			pf > cycleTable[i].Pgame->GoodsEndCount;
			pf > cycleTable[i].Pgame->result;
			pf > cycleTable[i].Pgame->total;
			pf > cycleTable[i].Pgame->flag;
			pf > cycleTable[i].Pgame->first;
			pf > cycleTable[i].Pgame->all;
			pf > cycleTable[i].Pgame->sucks;
			pf > cycleTable[i].Pgame->start;

			if (cycleTable[i].Pgame->GameType == UVS_GAME_TYPE::HARVEST) {
				for (j = 0; j < cycleTable[i].Pgame->total; j++)
					pf > cycleTable[i].Pgame->score[j];
			}
		}

		int cd;
		pf > cd;
		//		cd = biosNindex*3 + i + 1;
		uvsDolly *pd = (uvsDolly *)DollyTail;

		while (pd) {
			if (pd->gIndex == cd)
				break;
			pd = (uvsDolly *)pd->next;
		}
		if (!pd)
			ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Dolly");
		cycleTable[i].Pdolly = pd;
	}

	pf > currentStage;
	pf > vngResource;
	pf > status;
}

void uvsBunch::save(XStream &pfile) {
	int i, j;
	for (i = 0; i < cycleN; i++) {
		pfile < cycleTable[i].cirtQ;
		pfile < cycleTable[i].GamerCirt;

		if (cycleTable[i].Pgame) {
			pfile < cycleTable[i].Pgame->GoodsBegCount;
			pfile < cycleTable[i].Pgame->GoodsEndCount;
			pfile < cycleTable[i].Pgame->result;
			pfile < cycleTable[i].Pgame->total;
			pfile < cycleTable[i].Pgame->flag;
			pfile < cycleTable[i].Pgame->first;
			pfile < cycleTable[i].Pgame->all;
			pfile < cycleTable[i].Pgame->sucks;
			pfile < cycleTable[i].Pgame->start;

			if (cycleTable[i].Pgame->GameType == UVS_GAME_TYPE::HARVEST) {
				for (j = 0; j < cycleTable[i].Pgame->total; j++)
					pfile < cycleTable[i].Pgame->score[j];
			}
		}
		pfile < cycleTable[i].Pdolly->gIndex;
	}

	pfile < currentStage;
	pfile < vngResource;
	pfile < status;
}

namespace {

uvsBunch *FindBunchByTown(const char *name) {
	if (name == nullptr) {
		return nullptr;
	}
	for (listElem *entry = BunchTail; entry != nullptr; entry = entry->next) {
		uvsBunch *bunch = static_cast<uvsBunch *>(entry);
		if (bunch->Pescave != nullptr && bunch->Pescave->name != nullptr &&
			std::strcmp(bunch->Pescave->name, name) == 0) {
			return bunch;
		}
	}
	return nullptr;
}

uvsDolly *FindDollyForWorld(uvsWorld *world, int bios) {
	if (world == nullptr) {
		return nullptr;
	}
	for (listElem *entry = DollyTail; entry != nullptr; entry = entry->next) {
		uvsDolly *dolly = static_cast<uvsDolly *>(entry);
		if (dolly->Pworld == world && dolly->biosNindex == bios) {
			return dolly;
		}
	}
	return nullptr;
}

uvsCultGame *
CloneCultGame(const uvsCultGame *source, const uvsEscave *template_town, uvsEscave *town) {
	if (source == nullptr) {
		return nullptr;
	}
	uvsCultGame *copy = new uvsCultGame;
	copy->GameType = source->GameType;
	copy->typeTownBeg = source->typeTownBeg;
	copy->typeTownEnd = source->typeTownEnd;
	copy->townBeg = source->townBeg;
	copy->townEnd = source->townEnd;
	if (copy->townBeg == static_cast<const listElem *>(template_town)) {
		copy->townBeg = town;
	}
	if (copy->townEnd == static_cast<const listElem *>(template_town)) {
		copy->townEnd = town;
	}
	copy->GoodsTypeBeg = source->GoodsTypeBeg;
	copy->GoodsTypeEnd = source->GoodsTypeEnd;
	copy->GoodsTypeLast = source->GoodsTypeLast;
	copy->GoodsTypeBegCount = source->GoodsTypeBegCount;
	copy->GoodsTypeEndCount = source->GoodsTypeEndCount;
	copy->GoodsBegCount = source->GoodsBegCount;
	copy->GoodsEndCount = source->GoodsEndCount;
	copy->start = source->start;
	copy->result = source->result;
	copy->total = source->total;
	copy->flag = source->flag;
	copy->first = source->first;
	copy->all = source->all;
	copy->sucks = source->sucks;
	if (source->score != nullptr) {
		copy->score = new uchar[V_MAX_VANGER];
		std::memcpy(copy->score, source->score, V_MAX_VANGER);
	}
	return copy;
}

} // namespace

bool uvsCloneBunchForTown(uvsEscave *town, const uvsEscave *template_town) {
	if (town == nullptr || template_town == nullptr || template_town->Pbunch == nullptr) {
		return false;
	}
	uvsBunch *source = template_town->Pbunch;
	uvsBunch *clone = new uvsBunch;
	clone->Pescave = town;
	clone->biosNindex = source->biosNindex;
	clone->cycleN = source->cycleN;
	clone->cycleTable = new uvsCultStage[source->cycleN];
	for (int index = 0; index < source->cycleN; ++index) {
		const uvsCultStage &stage = source->cycleTable[index];
		uvsCultStage &copy = clone->cycleTable[index];
		if (stage.name != nullptr) {
			copy.name = new char[std::strlen(stage.name) + 1];
			std::strcpy(copy.name, stage.name);
		}
		if (stage.pal_name != nullptr) {
			copy.pal_name = new char[std::strlen(stage.pal_name) + 1];
			std::strcpy(copy.pal_name, stage.pal_name);
		}
		copy.time = stage.time;
		copy.cirtMAX = stage.cirtMAX;
		copy.cirtQ = stage.cirtQ;
		copy.priceQ = stage.priceQ;
		copy.GamerCirt = stage.GamerCirt;
		copy.Pgame = CloneCultGame(stage.Pgame, template_town, town);
		copy.Pdolly = FindDollyForWorld(town->Pworld, source->biosNindex);
		if (copy.Pdolly == nullptr && town->Pworld != nullptr) {
			copy.Pdolly = town->Pworld->generateDolly(source->biosNindex);
		}
		if (copy.Pdolly == nullptr && town->Pworld != nullptr) {
			copy.Pdolly = new uvsDolly(town->Pworld, source->biosNindex);
			copy.Pdolly->link(DollyTail);
		}
	}
	clone->currentStage = source->currentStage;
	clone->vngResource = source->vngResource;
	clone->status = source->status;
	int next_id = 1;
	for (listElem *entry = BunchTail; entry != nullptr; entry = entry->next) {
		next_id = std::max(next_id, static_cast<uvsBunch *>(entry)->id + 1);
	}
	clone->id = next_id;
	clone->template_name = template_town->name != nullptr ? template_town->name : "";
	town->Pbunch = clone;
	clone->link(BunchTail);
	return true;
}

void uvsWorld::updateResource(void) {
	int i;

	if (!escTmax)
		return;

	if (gIndex == 1) {
		uvsItem *item = (uvsItem *)escT[0]->Pitem;
		if (vangers::core::ShouldReleaseBoorawchick(gIndex, item->param1, uvsTreasureInWait)) {
			item->param1 = 0;
			vangers::legacy::gamer_result().BoorawchickGoHimself = 1;
		} //  end if
	} //  end if

	for (i = 0; i < escTmax; i++) {
		escT[i]->Pshop->updateResource();

		escT[i]->PassagerWait = vangers::core::AdvancePassengerWait(
			escT[i]->PassagerWait, [](int n) { return RND(n); }
		);
	}

	for (i = 0; i < sptTmax; i++) {
		sptT[i]->Pshop->updateResource();

		sptT[i]->PassagerWait = vangers::core::AdvancePassengerWait(
			sptT[i]->PassagerWait, [](int n) { return RND(n); }
		);
	}
}

void uvsWorld::ChangeGoodsInList(int world) {
	listElem *pi = Pitem;

	while (pi) {
		uvsChangeGoodsParam(
			((uvsItem *)pi)->type, ((uvsItem *)pi)->param1, ((uvsItem *)pi)->param2, world
		);
		pi = pi->next;
	}
}

void uvsWorld::ChangeTabuTaskInList(int type, int status) {
	listElem *pi = Pitem;

	while (pi) {
		if (((uvsItem *)pi)->type == UVS_ITEM_TYPE::TABUTASK && (((uvsItem *)pi)->param2 == type)) {
			vangers::legacy::gamer_result().luck = vangers::core::ApplyTabutaskLuck(
				vangers::legacy::gamer_result().luck,
				TabuTable[((uvsItem *)pi)->param2 & 0x0000FFFF]->luck,
				status == UVS_TABUTASK_STATUS::BAD
			);
			((uvsItem *)pi)->param2 |= (status << 16);
		}
		pi = pi->next;
	} //  end while
}

void uvsShop::updateResource(void) {
	int i, j;
	uvsItem *pi;

	for (i = UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT; i <= UVS_ITEM_TYPE::CRUSTEST_CANNON; i++) {
		const bool missing = GetItem(Pitem, i, 0) == NULL;
		const bool roll3_zero = missing ? (RND(3) == 0) : false;
		if (vangers::core::ShopWeaponRestock(missing, ItemHere[i] != 0, roll3_zero)) {
			addItem(pi = new uvsItem(i));
		}
	}
	for (i = UVS_ITEM_TYPE::TERMINATOR; i <= UVS_ITEM_TYPE::TERMINATOR2; i++) {
		const bool missing = GetItem(Pitem, i, 0) == NULL;
		const bool roll3_zero = missing ? (RND(3) == 0) : false;
		if (vangers::core::ShopWeaponRestock(missing, ItemHere[i] != 0, roll3_zero)) {
			addItem(pi = new uvsItem(i));
		}
	}

	/*	for( i = UVS_ITEM_TYPE::AMPUTATOR; i <= UVS_ITEM_TYPE::DEGRADATOR; i++){
			if (  GetItem( Pitem, i, 0) == NULL  && !RND(3) && ItemHere[i]) {
				addItem(pi = new uvsItem(i));
			}
		}*/

	for (i = UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO0; i <= UVS_ITEM_TYPE::GLUEK; i++) {
#ifdef _DEMO_
		if (i != UVS_ITEM_TYPE::CRUSTEST_CANNON_AMMO)
#endif
			if (GetItem(Pitem, i, 0) == NULL) {
				const int count = vangers::core::ShopAmmoRestockCount(RND(10));
				for (j = 0; j < count; j++) {
					addItem(pi = new uvsItem(i));
					// pi -> param2 = uvsItemTable[pi -> type] -> count;
				}
			}
	}

	if (GetItem(Pitem, UVS_ITEM_TYPE::CIRTAINER, 0) == NULL)
		addItem(new uvsItem(UVS_ITEM_TYPE::CIRTAINER));
}

void uvsBunch::QuantCirt(int counter) {
	for (int i = 0; i < cycleN; i++) {
		cycleTable[i].cirtQ = vangers::core::BunchCirtDecay(
			cycleTable[i].cirtQ, i == currentStage, counter, cycleTable[i].time
		);
	}
}

void uvsEscave::QuantChange(int counter) {
	listElem *pm = Pshop->Pmechos;
	const int main_half = MAX_MECHOS_MAIN / 2;

	while (pm) {
		if (vangers::core::MechUsableForQuest(((uvsMechos *)pm)->type, counter, main_half))
			((uvsMechos *)pm)->status |= UVS_MECHOS_USED::USES;
		pm = pm->next;
	}
}

void uvsBunch::begin_game(void) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;

	switch (pg->GameType) {
	case UVS_GAME_TYPE::RACE:
		begin_race();
		break;
	case UVS_GAME_TYPE::HARVEST:
		begin_harvest();
		break;
	}
}

int uvsBunch::addGOODS_any(uvsCultGame *pg) {
	uvsElement *e = ETail;
	while (e) {
		if (((uvsVanger *)e)->type == UVS_OBJECT::VANGER &&
			vangers::core::CanReceiveCultGoods(
				((uvsVanger *)e)->status == UVS_VANGER_STATUS::ESCAVE_WAITING,
				((uvsVanger *)e)->status == UVS_VANGER_STATUS::SPOT_WAITING
			)) {
#ifdef _ROAD_
			if (((uvsVanger *)e)->shape != UVS_VANGER_SHAPE::GAMER) {
#endif
				if (((uvsVanger *)e)->addGOODS(pg))
					return 1;
#ifdef _ROAD_
			}
#endif
		} //  end if
		e = e->enext;
	} //  end while
	return 0;
}

void uvsBunch::begin_race(void) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	char *name;

	if (pg->typeTownBeg == UVS_TOWN::ESCAVE)
		name = ((uvsEscave *)(pg->townBeg))->name;
	else
		name = ((uvsSpot *)(pg->townBeg))->name;

#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime();
	stand < "\nRace begin in " < name < "\n\n";
#endif

	pg->GoodsBegCount =
		vangers::core::RaceStartGoodsCount(pg->GoodsTypeBegCount == 0, pg->GoodsTypeBegCount);
	pg->GoodsEndCount = pg->GoodsTypeEndCount;
	pg->result = 0;
	pg->start = 1;
	pg->total = 0;
	pg->flag = 0;

	// Gamer is created after the bunches in uniVangPrepare, so it is still
	// null while the initial race state is generated.
	const vangers::core::RaceStartBranch race_branch = vangers::core::PlanRaceStartBranch(
		pg->GoodsTypeBegCount == 0,
		!strcmp(vangers::legacy::cur_location_name(), name),
		vangers::legacy::gamer() != nullptr && vangers::legacy::gamer()->status == UVS_VANGER_STATUS::IN_SHOP
	);

	if (race_branch == vangers::core::RaceStartBranch::StartGoods) {
		uvsEndHarvest = 1;

		if (GCharItem)
			delete GCharItem;

		if (pg->typeTownBeg == UVS_TOWN::ESCAVE) {
			GCharItem = new uvsActInt;
			GCharItem->type = uvsSetItemType(pg->GoodsTypeBeg, 0, 0);
			GCharItem->param1 = Pescave->Pworld->gIndex << 16;
			GCharItem->price = ((uvsEscave *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg];
			GCharItem->sell_price =
				((uvsEscave *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg + vangers::legacy::max_item_type()];
			//			((uvsEscave*)(pg -> townBeg)) -> Pshop -> addItem( new uvsItem(pg ->
			// GoodsTypeBeg));
		} else {
			GCharItem = new uvsActInt;
			GCharItem->type = uvsSetItemType(pg->GoodsTypeBeg, 0, 0);
			GCharItem->param1 = Pescave->Pworld->gIndex << 16;
			GCharItem->price = ((uvsSpot *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg];
			GCharItem->sell_price =
				((uvsSpot *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg + vangers::legacy::max_item_type()];
			//			((uvsSpot*)(pg -> townBeg)) -> Pshop -> addItem( new uvsItem(pg ->
			// GoodsTypeBeg));
		}
	} else if (race_branch == vangers::core::RaceStartBranch::GamerGoods) {
		uvsEndHarvest = 1;

		if (GCharItem)
			delete GCharItem;
		GCharItem = NULL;
		vangers::legacy::gamer_result().get_weezyk = 1;
		pg->flag = 1;

		if (vangers::core::RaceStartLotteryWins(
				vangers::legacy::gamer_result().luck, vangers::legacy::gamer_result().add_luck, RND(100), pg->GoodsBegCount != 0
			)) {
			pg->GoodsBegCount--;
			vangers::legacy::gamer_result().get_weezyk = 2;
			pg->flag = 2;

			pg->start = 0;
			if (pg->typeTownBeg == UVS_TOWN::ESCAVE) {
				GCharItem = new uvsActInt;
				GCharItem->type = uvsSetItemType(pg->GoodsTypeBeg, 0, 0);
				GCharItem->param1 = Pescave->Pworld->gIndex << 16;
				GCharItem->price = ((uvsEscave *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg];
				GCharItem->sell_price =
					((uvsEscave *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg + vangers::legacy::max_item_type()];
				//			((uvsEscave*)(pg -> townBeg)) -> Pshop -> addItem( new uvsItem(pg ->
				// GoodsTypeBeg));
			} else {
				GCharItem = new uvsActInt;
				GCharItem->type = uvsSetItemType(pg->GoodsTypeBeg, 0, 0);
				GCharItem->param1 = Pescave->Pworld->gIndex << 16;
				GCharItem->price = ((uvsSpot *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg];
				GCharItem->sell_price =
					((uvsSpot *)(pg->townBeg))->Pshop->Price[pg->GoodsTypeBeg + vangers::legacy::max_item_type()];
				//			((uvsSpot*)(pg -> townBeg)) -> Pshop -> addItem( new uvsItem(pg ->
				// GoodsTypeBeg));
			}
		} else
			addGOODS_any(pg);
	}

	uvsVanger *v = FindFreeVanger();
	if (v) {
		v->shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;

		if (pg->typeTownBeg == UVS_TOWN::ESCAVE) {
			v->Pescave = ((uvsEscave *)(pg->townBeg));
			v->Pspot = NULL;
			v->Pworld = v->Pescave->Pworld;
			v->status = UVS_VANGER_STATUS::ESCAVE_WAITING;
		} else {
			v->Pescave = NULL;
			v->Pspot = ((uvsSpot *)(pg->townBeg));
			v->Pworld = v->Pspot->Pworld;
			v->status = UVS_VANGER_STATUS::SPOT_WAITING;
		}

		v->add_to_game(pg);
		v->locTimer = vangers::core::RaceWaitTicks(
			RACE_WAIT, vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance
		);
	}

	uvsElement *e = ETail;
	while (e) {
		if (((uvsVanger *)e)->type == UVS_OBJECT::VANGER &&
			(((uvsVanger *)e)->status == UVS_VANGER_STATUS::ESCAVE_WAITING ||
				((uvsVanger *)e)->status == UVS_VANGER_STATUS::SPOT_WAITING)) {
#ifdef _ROAD_
			if (((uvsVanger *)e)->shape != UVS_VANGER_SHAPE::GAMER) {
#endif
				if (((uvsVanger *)e)->add_to_game(pg))
					((uvsVanger *)e)->locTimer = vangers::core::RaceWaitTicks(
						RACE_WAIT, vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance
					);
				else if (((uvsVanger *)e)->status == UVS_VANGER_STATUS::SPOT_WAITING)
					((uvsVanger *)e)->status = UVS_VANGER_STATUS::SPOT_SLEEPING;
				else
					((uvsVanger *)e)->status = UVS_VANGER_STATUS::ESCAVE_SLEEPING;
#ifdef _ROAD_
			}
#endif
		}
		e = e->enext;
	}
}

void uvsBunch::begin_harvest(void) {
	int i;
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	uvsWorld *pw = Pescave->Pworld;

#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime();
	stand < "\nHarvest begin on " < pw->name < "\n\n";
#endif

	const vangers::core::HarvestStartPlan harvest_start =
		vangers::core::PlanHarvestStart(vangers::legacy::gamer_wait_game() != 0, uvsEndHarvest != 0);
	if (harvest_start.end_harvest) {
		uvsEndHarvest = 1;
	}

	pg->GoodsBegCount = 0; //  количество принимаемого товара в городе1
	pg->GoodsEndCount = 0; //  количество принимаемого товара в городе2
	pg->result = 0;		   //  текущие результат
	pg->total = 0;		   //  количество участников

	if (!pg->score)
		pg->score = new uchar[V_MAX_VANGER];

	pg->score[pg->total++] = harvest_start.score_base + RND(harvest_start.score_range);

	// if ( pw -> gIndex == CurrentWorld ) return;

	// вызвать процедуру KRONa

	const vangers::core::HarvestFarmerSpawn farmer_spawn = vangers::core::PlanHarvestFarmerSpawn(
		vangers::legacy::network_on() != 0, pw->gIndex == vangers::legacy::current_world(), vangers::legacy::kron_active() != 0
	);
	if (farmer_spawn != vangers::core::HarvestFarmerSpawn::NetworkSkip) {
		for (i = 0; i < pg->GoodsTypeBegCount /* + RND(3)*/; i++) {
			if (farmer_spawn == vangers::core::HarvestFarmerSpawn::KronPatrol)
				addFarmer(
					RND(pw->x_size),
					RND(pw->y_size),
					V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1),
					V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1),
					pg->GoodsTypeBeg,
					FLY_FARMER_CORN,
					0
				);
			else
				(new uvsFlyFarmer(pg->GoodsTypeBeg, pw))->elink(pw->Panymal);
		} //  end for i
	} //  end if
}

int uvsBunch::game_exit(void) {
	uvsCultStage &current = cycleTable[currentStage];
	return vangers::core::SelectGameExitStage(
		currentStage,
		cycleN,
		current.Pdolly->status != 0,
		current.Pdolly->Pworld->gIndex,
		[this](int stage) { return cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE; },
		[this](int stage) { return cycleTable[stage].Pgame != NULL; },
		[this](int stage) { return cycleTable[stage].Pgame->GameType == UVS_GAME_TYPE::RACE; },
		[this](int stage) {
#ifdef _ROAD_
			uvsCultGame *pg = cycleTable[stage].Pgame;
			char *name;
			if (pg->typeTownBeg == UVS_TOWN::ESCAVE)
				name = ((uvsEscave *)(pg->townBeg))->name;
			else
				name = ((uvsSpot *)(pg->townBeg))->name;
			return !strcmp(vangers::legacy::cur_location_name(), name);
#else
			(void)stage;
			return false;
#endif
		}
	);
}

int uvsBunch::game_wait_end(void) {
	uvsCultStage &current = cycleTable[currentStage];
	uvsCultGame *pg = current.Pgame;

	return vangers::core::SelectGameWaitEndStage(
		pg != NULL,
		pg != NULL && pg->GameType == UVS_GAME_TYPE::HARVEST,
		current.Pdolly->status == 0,
		current.Pdolly->Pworld->gIndex,
		[this]() { return nextCycle(); }
	);
}

void uvsBunch::end_game(void) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;

	switch (pg->GameType) {
	case UVS_GAME_TYPE::RACE:
		end_race();
		break;
	case UVS_GAME_TYPE::HARVEST:
		end_harvest();
		break;
	}
}

void uvsBunch::end_race(void) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	uvsItem *pi;

#ifdef _ROAD_
	// if ( CurrentWorld != -1 ){
	const bool eleech_goods = pg->GoodsTypeBeg == UVS_ITEM_TYPE::ELEECH;
	vangers::core::RaceEndPenaltyPlan penalty;
	if (vangers::legacy::kron_active()) {
		penalty = vangers::core::PlanRaceEndPenalty(
			uvsapiDestroyItem(pg->GoodsTypeBeg, pg->GoodsTypeLast),
			vangers::legacy::gamer_result().get_eleech != 0,
			eleech_goods,
			vangers::legacy::gamer_result().luck
		);
	} else {
#	ifdef _ROAD_
		penalty = vangers::core::PlanRaceEndPenalty(
			uvs_aciKillItem(
				uvsSetItemType(pg->GoodsTypeBeg, 0, -1), uvsSetItemType(pg->GoodsTypeLast, 0, -1)
			),
			vangers::legacy::gamer_result().get_eleech != 0,
			eleech_goods,
			vangers::legacy::gamer_result().luck
		);
#	endif
	}
	if (penalty.apply) {
		vangers::legacy::gamer_result().luck = penalty.luck;
		ShowLuckMessage(penalty.luck_message);

		if (penalty.count_all)
			pg->all++;
		if (penalty.count_sucks)
			pg->sucks++;
		if (penalty.dead_eleech)
			vangers::legacy::gamer_result().dead_eleech = 1;
		if (penalty.dead_weezyk)
			vangers::legacy::gamer_result().dead_weezyk = 1;
#	ifdef STAND_REPORT
		stand < "\n" < "GAMER NOT FINISHED\n";
#	endif
	}
#endif

	if (GCharItem && vangers::core::RaceEndClearsStartItem(
						 GCharItem->type, uvsSetItemType(pg->GoodsTypeBeg, 0, 0)
					 )) {
		delete GCharItem;
		GCharItem = NULL;
	}
	/*
		if (!pg -> GoodsTypeBegCount) {
			if ( pg -> typeBeg ){
				pi = GetItem( ((uvsEscave*)(pg -> townBeg)) -> Pshop -> Pitem, (pg -> GoodsTypeBeg),
	   0); while ( pi )  {
					((uvsItem*)pi) -> delink(((uvsEscave*)(pg -> townBeg)) -> Pshop -> Pitem);
					delete (uvsItem*)pi;
					pi = GetItem( ((uvsEscave*)(pg -> townBeg)) -> Pshop -> Pitem, (pg ->
	   GoodsTypeBeg), 0);
				}
			} else {
				pi = GetItem( ((uvsSpot*)(pg -> townBeg)) -> Pshop -> Pitem, (pg -> GoodsTypeBeg),
	   0); while ( pi ){
					((uvsItem*)pi) -> delink(((uvsSpot*)(pg -> townBeg)) -> Pshop -> Pitem);
					delete (uvsItem*)pi;
					pi = GetItem( ((uvsSpot*)(pg -> townBeg)) -> Pshop -> Pitem, (pg ->
	   GoodsTypeBeg), 0);
				}
			}
		}*/

	for (int i = 0; i < WORLD_MAX; i++) {
		if (vangers::legacy::world_table()[i] == nullptr) {
			continue;
		}
		listElem *&Item = vangers::legacy::world_table()[i]->Pitem;
		pi = GetItem(Item, (pg->GoodsTypeBeg), 0);
		while (pi) {
			((uvsItem *)pi)->delink(Item);
			delete (uvsItem *)pi;
			pi = GetItem(Item, (pg->GoodsTypeBeg), 0);
		}
	}

	uvsElement *e = ETail;
	while (e) {
		if (((uvsVanger *)e)->type == UVS_OBJECT::VANGER) {
			pi = GetItem(((uvsVanger *)e)->Pitem, pg->GoodsTypeBeg, 0);

			while (pi) {
				((uvsItem *)pi)->delink(((uvsVanger *)e)->Pitem);
				delete (uvsItem *)pi;
				pi = GetItem(((uvsVanger *)e)->Pitem, pg->GoodsTypeBeg, 0);
			} //  end while
		} //  end while
		e = e->enext;
	}

#ifdef STAND_REPORT
	stand < "\n" < vangers::legacy::con_timer().GetTime();
	stand < "\n" < "Race Finished " <= pg->total < "\n\n\n";
#endif
}

void uvsBunch::end_harvest(void) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	uvsItem *pi;
	uvsElement *&Panymal = Pescave->Pworld->Panymal;
	uvsElement *pe;
	int i, count;

	if (vangers::core::ShouldApplyHarvestFinish(
			pg->result,
			vangers::legacy::gamer_result().game_result,
			vangers::legacy::gamer_result().last_game_type == UVS_GAME_ID::PIPETKA,
			vangers::legacy::gamer_result().last_game_type == UVS_GAME_ID::KERNOBOO
		)) {
		uvsEndHarvest = 1;
		count = 1;
		pg->result = vangers::core::HarvestPlace(
			pg->score, pg->total, pg->result - 1, vangers::legacy::gamer_result().game_result
		);
		count = vangers::legacy::gamer_result().game_result;
		vangers::legacy::gamer_result().game_result = pg->result;

		uvsCheckKronIventTabuTask(UVS_KRON_EVENT::END_RACE, count, pg->result, pg->GoodsTypeBeg);

		const bool end_is_spot = pg->typeTownEnd == UVS_TOWN::SPOT;
		const char *end_name = end_is_spot ? ((uvsSpot *)(pg->townEnd))->name : "";
		const bool is_lampasso = end_is_spot && !strcmp(end_name, "Lampasso");
		const bool is_ogorod = end_is_spot && !strcmp(end_name, "Ogorod");
		const vangers::core::HarvestFinishUpdate finish = vangers::core::ApplyHarvestFinish(
			pg->result, pg->total, pg->first, vangers::legacy::gamer_result().luck, pg->all, is_lampasso, is_ogorod
		);
		pg->total = finish.total;
		pg->first = finish.first;
		pg->all = finish.all;
		vangers::legacy::gamer_result().luck = finish.luck;
		if (finish.counted_total) {
			vangers::legacy::gamer_result().game_total = finish.total;
		}
		if (finish.last_game_type != 0) {
			vangers::legacy::gamer_result().last_game_type = finish.last_game_type;
		}
		if (finish.luck_message != 0) {
			ShowLuckMessage(finish.luck_message);
		}
	}

#ifdef _ROAD_
	// if ( CurrentWorld != -1 ){
	if (vangers::legacy::kron_active()) {
		if (uvsapiDestroyItem(pg->GoodsTypeBeg, pg->GoodsTypeLast)) {
			/*			GamerResult.luck -= 10;*/
			if (vangers::legacy::gamer_result().luck < 0)
				vangers::legacy::gamer_result().luck = 0;
		}
	} else {
		if (uvs_aciKillItem(
				uvsSetItemType(pg->GoodsTypeBeg, 0, 1), uvsSetItemType(pg->GoodsTypeLast, 0, 1)
			)) {
			/*			GamerResult.luck -= 10;*/
			if (vangers::legacy::gamer_result().luck < 0)
				vangers::legacy::gamer_result().luck = 0;
		}
	}
#endif

	//  вызвать событие для KRONa

	while (Panymal) {
		pe = Panymal;
		Panymal = Panymal->enext;
		if (vangers::core::HarvestEndRemovesFlyFarmer(pe->type, UVS_OBJECT::FLY_FARMER)) {
			Pescave->Pworld->remove_target(
				(uvsTarget *)((uvsFlyFarmer *)pe), UVS_TARGET::FLY_FARMER
			);
			//			pe -> delink(Pescave -> Pworld -> Panymal);
			delete (uvsFlyFarmer *)pe;
		}
	}
	Panymal = NULL;

	for (i = 0; i < WORLD_MAX; i++) {
		if (vangers::legacy::world_table()[i] == nullptr) {
			continue;
		}
		listElem *&Item = vangers::legacy::world_table()[i]->Pitem;
		pi = GetItem(Item, (pg->GoodsTypeBeg), 0);
		while (pi) {
			pi->delink(Item);
			delete (uvsItem *)pi;
			pi = GetItem(Item, (pg->GoodsTypeBeg), 0);
		} //  while
	} //  for i

	uvsElement *e = ETail;
	while (e) {
		if (((uvsVanger *)e)->type == UVS_OBJECT::VANGER) {
			pi = GetItem(((uvsVanger *)e)->Pitem, pg->GoodsTypeBeg, 0);
			while (pi) {
				((uvsItem *)pi)->delink(((uvsVanger *)e)->Pitem);
				delete (uvsItem *)pi;
				pi = GetItem(((uvsVanger *)e)->Pitem, pg->GoodsTypeBeg, 0);
			} //  while
		}
		e = e->enext;
	} //  while

	VangerUnit *vanger_unit = (VangerUnit *)(vangers::legacy::action_dispatcher().Tail);
	while (vanger_unit) {
		if (vangers::core::HarvestEndResetsFarmer(vanger_unit->aiActionID, AI_ACTION_FARMER)) {
			vanger_unit->aiResolveFind.ClearResolve();
			vanger_unit->uvsPoint->break_harvest();
			vanger_unit->MainOrderInit();
		}
		vanger_unit = (VangerUnit *)(vanger_unit->NextTypeList);
	};

	/*	uvsActInt* pr  = GItem;
		uvsActInt* pl;

		while(pr){

			if (pr -> type == uvsSetItemType(pg -> GoodsTypeBeg, 0, 0) ){
				pl = pr;
				pr = (uvsActInt*)pr -> next;
				pl -> delink(GItem);
				delete pl;
			} else
				pr = (uvsActInt*)pr -> next;
		}*/

#ifdef STAND_REPORT
	stand < "\n" < vangers::legacy::con_timer().GetTime();
	if (vangers::legacy::gamer_result().game_result)
		stand < "\t in " <= pg->result < " position  <- GAMER FINISH  \n";
	stand < "\n" < "Harvest Finished " <= pg->total < " vangers play this.\n\n\n";
#endif

	/*delete (pg -> score);
	pg -> score = NULL;*/
	pg->total = 0;
}

int uvsVanger::addGOODS(uvsCultGame *pg) {
	uvsItem *pi;
	const bool town_matches =
		(pg->typeTownBeg == UVS_TOWN::ESCAVE && ((uvsEscave *)(pg->townBeg)) == Pescave) ||
		(pg->typeTownBeg == UVS_TOWN::SPOT && ((uvsSpot *)(pg->townBeg)) == Pspot);
	if (vangers::core::CanTakeStartGoods(town_matches, pg->GoodsBegCount)) {
		pi = new uvsItem(pg->GoodsTypeBeg);
		pi->param1 = Pworld->gIndex << 16;
		if (!addItem(pi)) {
			delete pi;
			return 0;
		}
		pg->GoodsBegCount--;
		return 1;
	}
	return 0;
}

int uvsVanger::add_to_race(uvsCultGame *pg) {
	const vangers::core::RaceJoinPlan join = vangers::core::PlanRaceJoin(
		(Pmechos->status & UVS_MECHOS_USED::RACE) != 0,
		pg->total,
		pg->GoodsBegCount,
		pg->GoodsTypeBegCount == 1
	);
	if (!join.join)
		return 0;

	if (join.take_goods) {
		addItem(new uvsItem(pg->GoodsTypeBeg), 1);
		pg->GoodsBegCount = join.goods_after;
	}

	pg->total = join.total_after;
#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime();
	stand < "\t add to race -> Vanger::";

	switch (shape) {
	case UVS_VANGER_SHAPE::BUNCH_SLAVE:
		stand < "slave\n";
		break;
	case UVS_VANGER_SHAPE::CARAVAN:
		stand < "caravan\n";
		break;
	case UVS_VANGER_SHAPE::RANGER:
		stand < "ranger\n";
		break;
	case UVS_VANGER_SHAPE::THIEF:
		stand < "thief\n";
		break;
	case UVS_VANGER_SHAPE::TABUTASK:
		stand < "tabutask\n";
		break;
	}
#endif

	addInventory();

	if (join.hunter) {
		if (pg->typeTownBeg == UVS_TOWN::ESCAVE)
			status = UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_ESCAVE;
		else
			status = UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_SPOT;
	} else {
		if (pg->typeTownBeg == UVS_TOWN::ESCAVE)
			status = UVS_VANGER_STATUS::GAME_BEGIN_ESCAVE;
		else
			status = UVS_VANGER_STATUS::GAME_BEGIN_SPOT;
	}

	if (pg->typeTownEnd == UVS_TOWN::ESCAVE) {
		uvsEscave *pe = (uvsEscave *)(pg->townEnd);

		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_ESCAVE;
		ord->target = UVS_TARGET::ESCAVE;
		ord->Ptarget = (uvsTarget *)pe;
		// Pescave = pe;
	} else {
		uvsSpot *pe = (uvsSpot *)(pg->townEnd);

		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_SPOT;
		ord->target = UVS_TARGET::SPOT;
		ord->Ptarget = (uvsTarget *)pe;
		// Pspot = pe;
	}
	return 1;
}

int uvsVanger::add_to_game(uvsCultGame *pg) {
	if (Pescave != (uvsEscave *)(pg->townBeg) && Pspot != (uvsSpot *)(pg->townBeg))
		return 0;

	switch (pg->GameType) {
	case UVS_GAME_TYPE::RACE:
		return add_to_race(pg);
		break;
	}
	return 0;
}

void uvsBunch::Quant(void) {
	const vangers::core::BunchCycleTransition transition = vangers::core::TickBunchCycle(
		status == UVS_BUNCH_STATUS::UNABLE,
		vngResource,
		cycleTable[currentStage].cirtQ,
		cycleTable[currentStage].cirtMAX,
		cycleTable[currentStage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE,
		cycleTable[currentStage].Pgame != NULL,
		vangers::legacy::network_on() != 0
	);
	if (transition.reroll_resource) {
		randVRes();
	} else {
		vngResource = transition.resource;
	}
	cycleTable[currentStage].cirtQ = transition.cirt_q;
	if (!transition.cycle_complete) {
		return;
	}

	uvsWorld *pw = Pescave->Pworld;
	pw->updateResource();
	if (transition.end_game) {
		end_game();
	}

	const int next = vangers::core::NextAvailableStage(currentStage, cycleN, [this](int stage) {
		return cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE;
	});
	if (next < 0) {
		status = UVS_BUNCH_STATUS::UNABLE;
		currentStage = 0;
		// if( Pescave -> Pworld -> gIndex == CurrentWorld ) uvsCurrentCycle = 0;
		if (Pescave->Pworld->gIndex == vangers::legacy::gamer()->Pworld->gIndex) {
			vangers::legacy::current_cycle() = 0;
			vangers::legacy::current_world_unable() = 1;
		}

#ifdef STAND_REPORT
		stand < vangers::legacy::con_timer().GetTime();
		stand < "  bunch  in " < Pescave->name < " on stage " <= currentStage < " unable\n";
#endif
		return;
	}
	currentStage = next;

	uvsChangeGoodsInList(Pescave->Pworld->gIndex);

	if (Pescave->Pworld->gIndex == vangers::legacy::gamer()->Pworld->gIndex) {
		vangers::legacy::current_cycle() = currentStage;
		SOUND_CYCLE();
	}
#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime() < "\t changed cycle in " < Pescave->Pworld->name < " on :: " <
		cycleTable[currentStage].name < "\n\n";
#endif

#ifdef _ROAD_
	if (pw->gIndex == vangers::legacy::current_world()) {
		BunchEvent(BUNCH_CHANGE_CYCLE);
	}
#endif

	if (cycleTable[currentStage].Pgame && !vangers::legacy::network_on())
		begin_game();
};

int uvsBunch::nextCycle(void) {
	if (status == UVS_BUNCH_STATUS::UNABLE)
		return -1;

	const int next = vangers::core::NextAvailableStage(currentStage, cycleN, [this](int stage) {
		return cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE;
	});
	if (next < 0) {
		status = UVS_BUNCH_STATUS::UNABLE;
		currentStage = 0;
		if (Pescave->Pworld->gIndex == vangers::legacy::gamer()->Pworld->gIndex) {
			vangers::legacy::current_cycle() = 0;
			vangers::legacy::current_world_unable() = 1;
		}
		return -1;
	}
	return next;
}

uvsDolly::uvsDolly(uvsWorld *pw, int biosInd) {
	biosNindex = biosInd;
	gIndex = DollyIndex++;
	Pworld = pw;
	type = UVS_OBJECT::DOLLY;

	pos_x = RND(pw->x_size);
	pos_y = RND(pw->y_size);

	status = 0;

	setSpeed();

	tail_cInd = tail_counter = 0;
	memset(tail_x, -1, sizeof(tail_x));
	memset(tail_y, -1, sizeof(tail_y));

	elink(ETail);
}

uvsDolly::uvsDolly(XStream &pfile) {
	int cw;
	pfile > biosNindex;
	pfile > gIndex;
	pfile > cw;

	Pworld = vangers::legacy::world_table()[cw];
	type = UVS_OBJECT::DOLLY;

	pfile > pos_x;
	pfile > pos_y;

	pfile > status;

	setSpeed();

	tail_cInd = tail_counter = 0;
	memset(tail_x, -1, sizeof(tail_x));
	memset(tail_y, -1, sizeof(tail_y));
	elink(ETail);
}

void uvsDolly::save(XStream &pfile) {
	pfile < biosNindex;
	pfile < gIndex;
	pfile < Pworld->gIndex;

	pfile < pos_x;
	pfile < pos_y;

	pfile < status;
}

void uvsDolly::setSpeed(void) {
	x_speed = y_speed = 0;
	// #ifdef ZMOD_BETA
	//	//znfo - dolly motion
	//	if (!NetworkON) {
	//		while(!x_speed && !y_speed){
	//			x_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY*2+1);
	//			y_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY*2+1);
	//		}
	//	} else {
	//		while(!x_speed && !y_speed){
	//			x_speed = V_SPEED_DOLLY - NetRnd.Get(V_SPEED_DOLLY*2+1);
	//			y_speed = V_SPEED_DOLLY - NetRnd.Get(V_SPEED_DOLLY*2+1);
	//		}
	//	}
	// #else
	while (!x_speed && !y_speed) {
		x_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1);
		y_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1);
	}
	// #endif
}

void uvsDolly::Quant(void) {
	const vangers::core::DollyQuantMode quant_mode = vangers::core::DecideDollyQuant(status);
	if (quant_mode == vangers::core::DollyQuantMode::Idle) {
		return;
	}
	if (quant_mode == vangers::core::DollyQuantMode::Abort) {
		ErrH.Abort("uvsDolly::DAST IN MEMORY...");
	}

	if ((Pworld->gIndex == vangers::legacy::current_world()) && vangers::legacy::kron_active()) {
		ActiveQuant();
	} else {
		const vangers::core::DollyStep step = vangers::core::AdvanceDolly(
			pos_x, pos_y, x_speed, y_speed, Pworld->x_size, Pworld->y_size, tail_cInd, tail_counter
		);
		pos_x = step.x;
		pos_y = step.y;
		if (step.tail_marked) {
			tail_x[step.tail_slot] = pos_x;
			tail_y[step.tail_slot] = pos_y;
		}
		tail_cInd = step.tail_index;
		tail_counter = step.tail_counter;

		if (!RND(128))
			setSpeed();
	}
}

uvsFlyFarmer::uvsFlyFarmer(XStream &fin) {
	int cw;
	fin > pos_x;
	fin > pos_y;
	fin > timer;
	fin > corn;
	fin > corn_type;
	fin > cw;

	type = UVS_OBJECT::FLY_FARMER;
	Pworld = vangers::legacy::world_table()[cw];

	setSpeed();
}

void uvsFlyFarmer::save(XStream &fout) {
	fout < type;
	fout < pos_x;
	fout < pos_y;
	fout < timer;
	fout < corn;
	fout < corn_type;
	fout < Pworld->gIndex;
}

void uvsFlyFarmer::setSpeed(void) {
	x_speed = y_speed = 0;
	while (!x_speed && !y_speed) {
		x_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1);
		y_speed = V_SPEED_DOLLY - RND(V_SPEED_DOLLY * 2 + 1);
	}
}

void uvsFlyFarmer::Quant(void) {
	if ((Pworld->gIndex == vangers::legacy::current_world()) && vangers::legacy::kron_active())
		return;

	const vangers::core::FlyFarmerStep step = vangers::core::AdvanceFlyFarmer(
		pos_x, pos_y, x_speed, y_speed, Pworld->x_size, Pworld->y_size, timer, corn != 0
	);
	pos_x = step.x;
	pos_y = step.y;
	timer = step.timer;

	const bool grow_roll_zero = step.corn_check ? (RND(144) == 0) : false;
	const bool remove_roll_zero = step.remove_check ? (RND(10) == 0) : false;
	const bool speed_roll_zero = RND(256) == 0;
	const vangers::core::FlyFarmerQuantDecision decision = vangers::core::DecideFlyFarmerQuant(
		step, grow_roll_zero, remove_roll_zero, speed_roll_zero
	);

	if (decision.grow_corn) {
		GrowCorn();
	}

	if (decision.remove_target) {
		Pworld->remove_target((uvsTarget *)this, UVS_TARGET::FLY_FARMER);
	}

	if (decision.change_speed) {
		setSpeed();
	}
}

void uvsWorld::remove_target(uvsTarget *Pt, int _type) {
	uvsCultGame *pg;
	uvsElement *pe = ETail;

	pg = escT[0]->Pbunch->cycleTable[escT[0]->Pbunch->currentStage].Pgame;

	if (!pg)
		ErrH.Abort("uvsWorld::remove_target : don't know where go ");

	while (pe) {
		if (pe->type == UVS_OBJECT::VANGER && ((uvsVanger *)pe)->Pworld == this &&
			((uvsVanger *)pe)->orderT->Ptarget == Pt) {
			if (pg->typeTownEnd == UVS_TOWN::SPOT) {
				((uvsVanger *)pe)
					->set_target((uvsTarget *)((uvsSpot *)pg->townEnd), UVS_TARGET::SPOT);
			} else {
				((uvsVanger *)pe)
					->set_target((uvsTarget *)((uvsEscave *)pg->townEnd), UVS_TARGET::ESCAVE);
			}
		}
		pe = pe->enext;
	}
}

void uvsVanger::break_harvest(void) {
	uvsCultGame *pg;

	pg = Pworld->escT[0]->Pbunch->cycleTable[Pworld->escT[0]->Pbunch->currentStage].Pgame;

	if (!pg) {
		ErrH.Abort("uvsVanger::break_harvest : don't now where go ");
		return;
	}

	if (pg->typeTownEnd == UVS_TOWN::SPOT) {
		if (Pspot && !strcmp(Pspot->name, ((uvsSpot *)(pg->townEnd))->name))
			return;
		set_target((uvsTarget *)((uvsSpot *)pg->townEnd), UVS_TARGET::SPOT);
	} else {
		if (Pescave && !strcmp(Pescave->name, ((uvsEscave *)(pg->townEnd))->name))
			return;
		set_target((uvsTarget *)((uvsEscave *)pg->townEnd), UVS_TARGET::ESCAVE);
	}
}

void uvsFlyFarmer::GrowCorn(void) {
	uvsItem *pi;
	uvsItem *_pi;
	uvsElement *pv = ETail;

	pi = new uvsItem(corn_type);
	pi->param2 = vangers::core::CornStackAmount(0, RND(5));
	pi->pos_x = pos_x;
	pi->pos_y = pos_y;
	corn--;

	while (pv) {
		if (pv->type != UVS_OBJECT::VANGER) {
			pv = pv->enext;
			continue;
		}
		uvsVanger *vanger = (uvsVanger *)pv;
		const bool nearby = abs(vanger->pos_y - pos_y) < vangers::core::kFlyCornDelta &&
							abs(vanger->pos_x - pos_x) < vangers::core::kFlyCornDelta;
		if (vangers::core::FlyFarmerCanReceiveCorn(
				true,
				vanger->Pworld == Pworld,
				vanger->shape == UVS_VANGER_SHAPE::GAMER,
				vanger->shape == UVS_VANGER_SHAPE::GAMER_SLAVE,
				vanger->status == UVS_VANGER_STATUS::MOVEMENT,
				vanger->shape == UVS_VANGER_SHAPE::BUNCH_SLAVE,
				vanger->Pmechos != NULL && vanger->Pmechos->color == 1,
				nearby
			)) {
			_pi = GetItem(vanger->Pitem, corn_type, 0);
			if (_pi) {
				_pi->param2 = vangers::core::CornStackAmount(_pi->param2, RND(5));
				delete pi;
			} else if (!vanger->addItem(pi, 1))
				ErrH.Abort("uvsFlyFarmer::GrowCorn : don't add CORN");
			vanger->set_target((uvsTarget *)this, UVS_TARGET::FLY_FARMER);
			return;
		}
		pv = pv->enext;
	}
	pi->param2 = 1;
	pi->link(Pworld->Pitem);
}

void uvsVanger::set_target(uvsTarget *pt, int _type) {
	uvsOrder *ord = orderT; // первый элемент
	switch (_type) {
	case UVS_TARGET::ESCAVE:
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_ESCAVE;
		ord->target = _type;
		ord->Ptarget = pt;
		status = UVS_VANGER_STATUS::MOVEMENT;
		break;
	case UVS_TARGET::SPOT:
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_SPOT;
		ord->target = _type;
		ord->Ptarget = pt;
		status = UVS_VANGER_STATUS::MOVEMENT;
		break;
	case UVS_TARGET::VANGER:
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_KILL;
		ord->target = _type;
		ord->Ptarget = pt;
		status = UVS_VANGER_STATUS::MOVEMENT;
		break;
	case UVS_TARGET::VANGERS:
	case UVS_TARGET::PASSAGE:
	case UVS_TARGET::DOLLY:
	case UVS_TARGET::ITEM:
	case UVS_TARGET::BEEB:
	case UVS_TARGET::GRIB:
	case UVS_TARGET::HIVE:
	case UVS_TARGET::CRYPT:
	case UVS_TARGET::WHIRLPOOL:
	case UVS_TARGET::SWAMP:
	case UVS_TARGET::SHEILD:
	case UVS_TARGET::NONE:
		ErrH.Abort("uvsVanger::set_target : go nothing");
		break;
	case UVS_TARGET::FLY_FARMER:
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_CORN;
		ord->target = _type;
		ord->Ptarget = pt;
		status = UVS_VANGER_STATUS::GATHERING;
		break;
	}
}

int uvsVanger::addItem(uvsItem *pi, int w) {
	int l_box[4];
	int k_box[4];
	int i;

	if (!w) {
		memset(l_box, 0, sizeof(int) * 4);
		listElem *pe = Pitem;

		//   проверка загруженности

		while (pe) {
			l_box[vangers::legacy::item_table()[((uvsItem *)pe)->type]->size]++;

			pe = pe->next;
		}

		l_box[vangers::legacy::item_table()[((uvsItem *)pi)->type]->size]++;

		memcpy(k_box, vangers::legacy::mechos_table()[Pmechos->type]->box, sizeof(int) * 4);

		for (i = 0; i < 4; i++) {
			if (l_box[i] > k_box[i])
				return 0;
			else if (i != 3)
				k_box[i + 1] += k_box[i] - l_box[i];
		}
	}
	pi->link(Pitem);
	return 1;
}

uvsVanger::uvsVanger(uvsEscave *pe) {
	type = UVS_OBJECT::VANGER; // common uvsElement type
	gIndex = currentVanger++;

	rating = 1;									 // minimal
	status = UVS_VANGER_STATUS::ESCAVE_SLEEPING; // состояние движения
	shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;		 // принадлежность "души"
	owner = pe->Pbunch;
	Pworld = pe->Pworld;
	Pescave = owner->Pescave;
	Pspot = NULL;
	Ppassage = NULL;
	Pmechos = NULL; // указатель на мехос
	Pitem = NULL;	// указатель на инвентори

	pos_x = pe->pos_x;
	pos_y = pe->pos_y;
	biosNindex = RND(BIOS_MAX); // bios случайный
	orderT = new uvsOrder[ORDER_V_MAX];
	speed = 10 + RND(V_SPEED_MAX);
	locTimer = 0;
	//	cirtStage = cirtQ = 0;
}

void uvsVanger::UpdateAllTarget(void) {
	for (int i = 0; i < ORDER_V_MAX; i++) {
		switch (orderT[i].target) {
		case UVS_TARGET::FLY_FARMER:
			break;
		case UVS_TARGET::NONE:
			break;
		case UVS_TARGET::PASSAGE:
			break;
		case UVS_TARGET::ESCAVE:
			break;
		case UVS_TARGET::SPOT:
			break;
		case UVS_TARGET::DOLLY:
			break;
		case UVS_TARGET::VANGER: {
			if (shape != UVS_VANGER_SHAPE::GAMER)
				ErrH.Abort("uvsVanger :: load - target vanger not in Gamer");

			uvsElement *p = ETail;
			uvsVanger *v;
			while (p) {
				if (p->type == UVS_OBJECT::VANGER) {
					v = (uvsVanger *)p;
					if (v->gIndex == gIndex) {
						orderT[i].Ptarget = (uvsTarget *)v;
						break;
					} //  end if
				} //  end if
				p = p->enext;
			} //  end while
			if (!p)
				ErrH.Abort("UpDateAllTarger - dont find target");
			gIndex = 0;
		} break;
		case UVS_TARGET::ITEM:
			break;
		} //  end switch
	} //  end for
}

// stalkerg Создаём вангера
uvsVanger::uvsVanger(XStream &pfile) {
	type = UVS_OBJECT::VANGER; // common uvsElement type

	int i;
	int count;
	char *s;
	char is;
	pfile > gIndex; // номер вангера
	pfile > rating; // minimal
	pfile > status; // состояние движения
	pfile > shape;	// принадлежность "души"
	pfile > i;
	Pworld = (i >= 0 && i < WORLD_MAX) ? vangers::legacy::world_table()[i] : nullptr;
	if (Pworld == nullptr) {
		Pworld = vangers::legacy::world_table()[0];
	}

	pfile > is;
	if (is)
		Pmechos = new uvsMechos(pfile);
	else
		Pmechos = NULL;

	pfile > count;
	uvsItem *pi;
	Pitem = NULL;

	for (i = 0; i < count; i++) {
		(pi = new uvsItem(pfile))->link(Pitem);
	}

	s = get_string(pfile);
	if (s) {
		Pescave = (uvsEscave *)EscaveTail->seekName(s);
		owner = Pescave->Pbunch;
		delete[] s;
	} else
		owner = NULL;

	s = get_string(pfile);
	if (s) {
		Pescave = (uvsEscave *)EscaveTail->seekName(s);
		delete[] s;
	} else {
		Pescave = NULL;
	}

	s = get_string(pfile);
	if (s) {
		Pspot = (uvsSpot *)SpotTail->seekName(s);
		delete[] s;
	} else
		Pspot = NULL;

	s = get_string(pfile);
	if (s) {
		Ppassage = (uvsPassage *)PassageTail->seekName(s);
		delete[] s;
	} else
		Ppassage = NULL;

	pfile > pos_x;
	pfile > pos_y;
	pfile > biosNindex; // bios случайный
	orderT = new uvsOrder[ORDER_V_MAX];

	for (i = 0; i < ORDER_V_MAX; i++) {
		pfile > orderT[i].type;
		pfile > orderT[i].event;
		pfile > orderT[i].target;

		switch (orderT[i].target) {
		case UVS_TARGET::FLY_FARMER:
			s = get_string(pfile);
			orderT[i].Ptarget = Pworld->get_anymal(pos_x, pos_y, UVS_OBJECT::FLY_FARMER);
			if (!orderT[i].Ptarget)
				ErrH.Abort("uvsVanger::load - bad FlyFarmer");
			break;
		case UVS_TARGET::NONE:
			s = get_string(pfile);
			orderT[i].Ptarget = NULL;
			break;
		case UVS_TARGET::PASSAGE:
			s = get_string(pfile);
			orderT[i].Ptarget = (uvsTarget *)((uvsPassage *)PassageTail->seekName(s));
			delete[] s;
			break;
		case UVS_TARGET::ESCAVE:
			s = get_string(pfile);
			orderT[i].Ptarget = (uvsTarget *)((uvsEscave *)EscaveTail->seekName(s));
			delete[] s;
			break;
		case UVS_TARGET::SPOT:
			s = get_string(pfile);
			orderT[i].Ptarget = (uvsTarget *)((uvsSpot *)SpotTail->seekName(s));
			delete[] s;
			break;
		case UVS_TARGET::DOLLY: {
			int cd;
			s = get_string(pfile);
			pfile > cd;

			uvsDolly *pd = (uvsDolly *)DollyTail;
			while (pd) {
				if (pd->gIndex == cd)
					break;
				pd = (uvsDolly *)pd->next;
			}
			if (!pd)
				ErrH.Abort(PrmWrongValue, XERR_USER, -1, "Dolly");
			orderT[i].Ptarget = (uvsTarget *)pd;
		} break;
		case UVS_TARGET::VANGER:
			s = get_string(pfile);

			//			if (shape != UVS_VANGER_SHAPE::GAMER && shape != UVS_VANGER_SHAPE::KILLER)
			//				ErrH.Abort("uvsVanger :: load - target vanger not in Gamer");

			if (shape == UVS_VANGER_SHAPE::GAMER)
				pfile > gIndex;
			break;
		case UVS_TARGET::ITEM:
			s = get_string(pfile);
			break;
		case UVS_TARGET::HIVE:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion < 1)
				s = get_string(pfile);
			break;
		case UVS_TARGET::CRYPT:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion == 1)
				s = get_string(pfile);
			break;
		case UVS_TARGET::WHIRLPOOL:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion < 4)
				s = get_string(pfile);
			break;
		case UVS_TARGET::SWAMP:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion < 5)
				s = get_string(pfile);
			break;
		case UVS_TARGET::SHEILD:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion < 5)
				s = get_string(pfile);
			break;
		case UVS_TARGET::VANGERS:
			orderT[i].target = UVS_TARGET::NONE;
			if (uvsLoadVersion == 1)
				s = get_string(pfile);
			break;
		default:
			orderT[i].target = UVS_TARGET::NONE;
			break;
		}
	}

	pfile > speed;
	locTimer = 1;

	if (shape == UVS_VANGER_SHAPE::THIEF) {
		uvsItem *pi = GetItem_as_type(Pitem, UVS_ITEM_STATUS::TREASURE);

		if (!pi)
			shape = UVS_VANGER_SHAPE::RANGER;
	};
}

void uvsVanger::save(XStream &pfile) {
	int i, count = 0;
	pfile < gIndex;
	pfile < rating; // minimal
	pfile < status; // состояние движения
	pfile < shape;	// принадлежность "души"

	pfile < Pworld->gIndex;

	if (Pmechos) {
		pfile < char(1);
		Pmechos->save(pfile);
	} else
		pfile < char(0);

	listElem *pi = Pitem;
	count = 0;
	while (pi) {
		count++;
		pi = pi->next;
	}

	pfile < count;
	pi = Pitem;
	for (i = 0; i < count; i++) {
		((uvsItem *)pi)->save(pfile);
		pi = pi->next;
	}

	if (owner)
		put_string(pfile, owner->Pescave->name);
	else
		pfile < ((char)0);
	if (Pescave)
		put_string(pfile, Pescave->name);
	else
		pfile < ((char)0);
	if (Pspot)
		put_string(pfile, Pspot->name);
	else
		pfile < ((char)0);
	if (Ppassage)
		put_string(pfile, Ppassage->name);
	else
		pfile < ((char)0);

	pfile < pos_x;
	pfile < pos_y;
	pfile < biosNindex; // bios случайный

	for (i = 0; i < ORDER_V_MAX; i++) {
		pfile < orderT[i].type;
		pfile < orderT[i].event;
		pfile < orderT[i].target;

		switch (orderT[i].target) {
		case UVS_TARGET::NONE:
			pfile < ((char)0);
			break;
		case UVS_TARGET::PASSAGE:
			put_string(pfile, ((uvsPassage *)(orderT[i].Ptarget))->name);
			break;
		case UVS_TARGET::ESCAVE:
			put_string(pfile, ((uvsEscave *)(orderT[i].Ptarget))->name);
			break;
		case UVS_TARGET::SPOT:
			put_string(pfile, ((uvsSpot *)(orderT[i].Ptarget))->name);
			break;
		case UVS_TARGET::DOLLY:
			pfile < ((char)0);
			pfile < (((uvsDolly *)(orderT[i].Ptarget))->gIndex);
			break;
		case UVS_TARGET::VANGER:
			pfile < ((char)0);
			if (shape == UVS_VANGER_SHAPE::GAMER)
				pfile < (((uvsVanger *)(orderT[i].Ptarget))->gIndex);
			break;
		case UVS_TARGET::ITEM:
			pfile < ((char)0);
			break;
		case UVS_TARGET::FLY_FARMER:
			pfile < ((char)0);
			break;
		} //  end switch
	} //  end for i

	pfile < speed;
	//	pfile < cirtStage < cirtQ;
}

uvsTarget *uvsWorld::get_anymal(int pos_x, int pos_y, int _type) {
	uvsElement *pe = Panymal;
	uvsFlyFarmer *pf;

	while (pe) {
		if (pe->type == _type) {
			switch (_type) {
			case UVS_OBJECT::FLY_FARMER:
				pf = (uvsFlyFarmer *)pe;
				if (abs(pf->pos_x - pos_x) < FLY_CORN_DELTA &&
					abs(pf->pos_y - pos_y) < FLY_CORN_DELTA)
					return (uvsTarget *)pf;
				break;
			default:
				ErrH.Abort("uvsWorld::get_anymal : seek nothing");
				break;
			}
		}
		pe = pe->enext;
	}
	return (uvsTarget *)((uvsFlyFarmer *)Panymal);
}

void uvsWorld::getItemFromCrypt(int type) {
	/*	listElem *pc = Pcrypt;
		uvsItem *pi;

		while( pc ){
			if ( ((uvsCrypt*)pc) -> type == type ){
				int itype;
				int icount;
				int _type_ = 0;

				switch (type){
				case UVS_CRYPT::DEVICE:
					itype = UVS_ITEM_TYPE::COPTE_RIG;
					icount = UVS_ITEM_TYPE::RADAR_DEVICE + 1 - UVS_ITEM_TYPE::COPTE_RIG;
					(pi = new uvsItem(itype  + RND(icount))) -> link( Pitem );
	#ifdef _ROAD_
					//pi -> param1 = UVS_DEVICE_POWER;
	#endif
					break;
				case UVS_CRYPT::ARMO_LIGHT:
					itype = UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT;
					icount = UVS_ITEM_TYPE::TERMINATOR2 + 1 - itype;

					_type_ = RND(icount);
					while( !uvsItemTable[itype + _type_]->size )
						_type_ = RND(icount);

					(pi = new uvsItem(itype  + _type_)) -> link( Pitem );
					//pi -> param2 = 8;
					break;
				case UVS_CRYPT::ARMO_HEAVY:
					itype = UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT;
					icount = UVS_ITEM_TYPE::TERMINATOR2 +1 - itype;

					_type_ = RND(icount);
					while( uvsItemTable[itype + _type_]->size )
						_type_ = RND(icount);

					(pi = new uvsItem(itype  + _type_)) -> link( Pitem );
					//pi -> param2 = 8;
					break;
				case UVS_CRYPT::AMMO:
					itype = UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO0;
					icount = UVS_ITEM_TYPE::CRUSTEST_CANNON_AMMO +1 -
	UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO0;

					_type_ = RND(icount);

					(pi = new uvsItem(itype  + _type_)) -> link( Pitem );
					//pi -> param2 = uvsItemTable[_type_]->count;
					break;
				}

				pi -> pos_x = ((uvsCrypt*)pc) -> pos_x;
				pi -> pos_y = ((uvsCrypt*)pc) -> pos_y;
				pi -> pos_z = ((uvsCrypt*)pc) -> pos_z;
			}
			pc = pc -> next;
		}//  end while*/
}

int uvsSpot::game_soon(void) {
	return Pworld->escT[0]->Pbunch->game_soon(name);
}

int uvsSpot::bring_game_GOODS(listElem *&pi) {
	return Pworld->escT[0]->Pbunch->bring_game_GOODS(name, pi);
}

int uvsSpot::game_now(uvsCultGame *&pg) {
	return Pworld->escT[0]->Pbunch->game_now(name, pg);
}

int uvsEscave::game_soon(void) {
	return Pbunch->game_soon(name);
}

int uvsEscave::real_hunter_now(uvsVanger *pv) {
	if (!vangers::core::CanOfferRealHunter(locked != 0, Pworld->locked != 0))
		return 0;

	return Pbunch->real_hunter_now(pv);
}

int uvsSpot::real_hunter_now(uvsVanger *pv) {
	if (!vangers::core::CanOfferRealHunter(locked != 0, Pworld->locked != 0))
		return 0;

	return Pworld->escT[0]->Pbunch->real_hunter_now(pv);
}

int uvsEscave::game_now(uvsCultGame *&pg) {
	return Pbunch->game_now(name, pg);
}

int uvsEscave::bring_game_GOODS(listElem *&pi) {
	return Pbunch->bring_game_GOODS(name, pi);
}

int uvsBunch::game_soon(char *Pname) {
	if (cycleTable[currentStage].Pdolly->status ||
		cycleTable[currentStage].Pdolly->Pworld->gIndex > 3)
		return 0;

	const int next = vangers::core::NextGameStage(currentStage, cycleN, [this](int stage) {
		return cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE;
	});
	if (next < 0)
		return 0;

	uvsCultGame *pg = cycleTable[next].Pgame;

	if (!pg)
		return 0;

	const bool is_race = pg->GameType == UVS_GAME_TYPE::RACE;
	const bool town_is_escave = pg->typeTownBeg == UVS_TOWN::ESCAVE;
	bool escave_matches = false;
	bool spot_matches = false;
	// HARVEST games have no starting town (townBeg is NULL/typeTownBeg -1);
	// only a race compares its starting point with the escave/spot name.
	if (is_race && pg->townBeg != nullptr) {
		if (town_is_escave)
			escave_matches = !strcmp(((uvsEscave *)(pg->townBeg))->name, Pname);
		else if (pg->typeTownBeg == UVS_TOWN::SPOT)
			spot_matches = !strcmp(((uvsSpot *)(pg->townBeg))->name, Pname);
	}

	return vangers::core::GameSoonMatches(
			   true, is_race, town_is_escave, escave_matches, spot_matches
		   )
			   ? 1
			   : 0;
}

int uvsBunch::real_hunter_now(uvsVanger *pv) {
	uvsCultStage &pc = cycleTable[currentStage];
	uvsCultGame *pg = pc.Pgame;

	const bool has_game = pg != NULL;
	const bool is_race = has_game && pg->GameType == UVS_GAME_TYPE::RACE;
	const bool started = is_race && pg->start;
	const bool has_start_goods = is_race && pg->GoodsBegCount > 0;
	const vangers::core::RealHunterDecision decision = vangers::core::DecideRealHunter(
		pc.Pdolly->status == UVS_DOLLY_STATUS::UNABLE, has_game, is_race, started, has_start_goods
	);
	if (!decision.active) {
		return 0;
	}
	if (decision.give_start_goods) {
		pv->addItem(new uvsItem(pg->GoodsTypeBeg), 1);
		pg->GoodsBegCount--;
	}
	return 1;
}

int uvsVanger::game_result(const char *name) {
	if (!Pworld->escTmax)
		return 0;

	uvsBunch *pb = Pworld->escT[0]->Pbunch;
	uvsCultGame *pg = pb->cycleTable[pb->currentStage].Pgame;

	if (!pg)
		return 0;

	switch (pg->GameType) {
	case UVS_GAME_TYPE::RACE:
		return race_result(pg, name);
		break;
	case UVS_GAME_TYPE::HARVEST:
		return harvest_result(pg, name);
		break;
	}
	return 0;
}

int uvsVanger::harvest_result(uvsCultGame *pg, const char *name) {
	uvsItem *pi;
	char *nn;
	int count = 0, GoodsType = -1;

	if ((pg->typeTownEnd == UVS_TOWN::ESCAVE &&
			!strcmp(nn = ((uvsEscave *)(pg->townEnd))->name, name)) ||
		(pg->typeTownEnd == UVS_TOWN::SPOT &&
			!strcmp(nn = ((uvsSpot *)(pg->townEnd))->name, name))) {
		GoodsType = pg->GoodsTypeBeg;
	}

	if (GoodsType != -1) {
		count = ItemCount(Pitem, GoodsType, 1);

		if (GoodsType == UVS_ITEM_TYPE::PIPETKA) {
			count = vangers::core::HarvestGoodsCount(count, ItemCount(Pitem, UVS_ITEM_TYPE::PIPKA));
			vangers::legacy::gamer_result().last_game_type = UVS_GAME_ID::PIPETKA;
		} else if (GoodsType == UVS_ITEM_TYPE::KERNOBOO) {
			count =
				vangers::core::HarvestGoodsCount(count, ItemCount(Pitem, UVS_ITEM_TYPE::NOBOOL));
			vangers::legacy::gamer_result().last_game_type = UVS_GAME_ID::KERNOBOO;
		}

		if (count) {
#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\t in " < nn < " with " <= count < " corn  <- GAMER FINISH  \n";
#endif
			pg->result = pg->total + 1;
		}

		pi = GetItem(Pitem, GoodsType, 0);
		if (pi) {
			uvsActInt *pa = vangers::legacy::g_gamer();
			uvsActInt *pp;
			while (pa) {
				pp = (uvsActInt *)pa->next;

				if (vangers::legacy::item_table()[pi->type]->SteelerTypeFull == pa->type) {
					pa->delink(vangers::legacy::g_gamer());
					delete pa;
				}
				pa = pp;
			}
			//			pi = GetItem( Pitem, GoodsType, 0 );
			//			if (!pi) ErrH.Abort("uvsVanger::harvest_result :: bad Pitem");
			uvs_aciKillItem(vangers::legacy::item_table()[pi->type]->SteelerTypeFull);

			while (pi) {
				((uvsItem *)pi)->delink(Pitem);
				delete pi;
				pi = GetItem(Pitem, GoodsType, 0);
			}
		} // if count

		return (count);
	} //  if GoodsType != -1
	return 0;
}

int uvsVanger::race_result(uvsCultGame *pg, const char *name) {
	uvsItem *pi;
	char *nn;

	if ((pg->typeTownEnd == UVS_TOWN::ESCAVE &&
			!strcmp(nn = ((uvsEscave *)(pg->townEnd))->name, name)) ||
		(pg->typeTownEnd == UVS_TOWN::SPOT &&
			!strcmp(nn = ((uvsSpot *)(pg->townEnd))->name, name))) {
		pi = GetItem(Pitem, pg->GoodsTypeEnd, 0);
		int count = ItemCount(Pitem, pg->GoodsTypeEnd);

		if (pi) {
#ifdef _ROAD_
			uvs_aciKillItem(vangers::legacy::item_table()[pi->type]->SteelerTypeFull);

			if (pg->typeTownEnd == UVS_TOWN::ESCAVE)
				aciUpdateCurCredits(
					aciGetCurCredits() +
					vangers::core::RaceCreditsRefund(
						count,
						((uvsEscave *)(pg->townEnd))->Pshop->Price[pg->GoodsTypeEnd + vangers::legacy::max_item_type()]
					)
				);
			else
				aciUpdateCurCredits(
					aciGetCurCredits() +
					vangers::core::RaceCreditsRefund(
						count,
						((uvsSpot *)(pg->townEnd))->Pshop->Price[pg->GoodsTypeEnd + vangers::legacy::max_item_type()]
					)
				);

			uvsActInt *pa = vangers::legacy::g_gamer();
			uvsActInt *pp;
			while (pa) {
				pp = (uvsActInt *)pa->next;

				if (vangers::legacy::item_table()[pi->type]->SteelerTypeFull == pa->type) {
					pa->delink(vangers::legacy::g_gamer());
					delete pa;
				}
				pa = pp;
			}

			while (pi) {
				((uvsItem *)pi)->delink(Pitem);
				delete pi;
				pi = GetItem(Pitem, pg->GoodsTypeEnd, 0);
			} //  end while

			/*if (pg -> typeEnd)
				aciCurCredits += (uvsItemTable[pg -> GoodsTypeEnd] -> sell_price*((uvsEscave*)(pg ->
			townEnd)) -> Pshop -> Price[pg -> GoodsTypeEnd])/100; else aciCurCredits +=
			(uvsItemTable[pg -> GoodsTypeEnd] -> sell_price*((uvsSpot*)(pg -> townEnd)) -> Pshop ->
			Price[pg -> GoodsTypeEnd])/100;*/
#endif
			const bool is_podish = !strcmp(nn, "Podish");
			const bool is_bzone = !strcmp(nn, "B-Zone");
			const vangers::core::RaceFinishUpdate finish = vangers::core::ApplyRaceFinish(
				true,
				false,
				is_podish,
				is_bzone,
				vangers::legacy::gamer_result().get_eleech != 0,
				pg->result,
				pg->total,
				pg->first,
				vangers::legacy::gamer_result().luck,
				pg->all
			);
			pg->result = finish.result;
			pg->total = finish.total;
			pg->first = finish.first;
			pg->all = finish.all;
			vangers::legacy::gamer_result().luck = finish.luck;
			if (finish.last_game_type != 0) {
				vangers::legacy::gamer_result().last_game_type = finish.last_game_type;
			}
			if (finish.clear_get_eleech) {
				vangers::legacy::gamer_result().get_eleech = 0;
			}
			if (finish.counted_total) {
				vangers::legacy::gamer_result().game_total = finish.total;
			}
			if (finish.luck_message != 0) {
				ShowLuckMessage(finish.luck_message);
			}
#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\t in " < nn < " with result " <= pg->result < " <- GAMER FINISH   from " <=
				(pg->total + 1) < "\t" <= count < "\n";
#endif
			uvsCheckKronIventTabuTask(
				UVS_KRON_EVENT::END_RACE, count, pg->result, pg->GoodsTypeEnd
			);

			return (pg->result);
		} else if (!strcmp(nn, "B-Zone") && pg->flag) {
			const vangers::core::RaceFinishUpdate finish = vangers::core::ApplyRaceFinish(
				false,
				true,
				false,
				true,
				false,
				pg->result,
				pg->total,
				pg->first,
				vangers::legacy::gamer_result().luck,
				pg->all
			);
			pg->total = finish.total;
			pg->first = finish.first;
			pg->all = finish.all;
			vangers::legacy::gamer_result().luck = finish.luck;
			vangers::legacy::gamer_result().last_game_type = finish.last_game_type;
			if (finish.counted_total) {
				vangers::legacy::gamer_result().game_total = finish.total;
			}
			return (pg->result);
		} //  end if (pi)
	} //  end if (pi)
	return 0;
}

int uvsBunch::bring_game_GOODS(char *Pname, listElem *&pe) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;

	if (!pg)
		return 0;

	switch (pg->GameType) {
	case UVS_GAME_TYPE::RACE:
		return bring_race_GOODS(Pname, pe);
		break;
	case UVS_GAME_TYPE::HARVEST:
		return bring_harvest_GOODS(Pname, pe);
		break;
	}
	return 0;
}

int uvsBunch::bring_harvest_GOODS(char *Pname, listElem *&pe) {
	char *nn;
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	uvsItem *pi = NULL;
	int GoodsType = -1, count;

	if ((pg->typeTownEnd == UVS_TOWN::ESCAVE &&
			!strcmp(nn = ((uvsEscave *)(pg->townEnd))->name, Pname)) ||
		(pg->typeTownEnd == UVS_TOWN::SPOT &&
			!strcmp(nn = ((uvsSpot *)(pg->townEnd))->name, Pname))) {
		GoodsType = pg->GoodsTypeBeg;
	}

	if (GoodsType != -1) {
		pi = GetItem(pe, GoodsType, 0);
		if (pi)
			count = ItemCount(pe, GoodsType);
		else
			count = 0;

		while (pi) {
			pi->delink(pe);
			delete pi;
			pi = GetItem(pe, pg->GoodsTypeEnd, 0);
		}

		//  поставить обработчик присвоения места
		const vangers::core::HarvestDeliveryPlan delivery =
			vangers::core::PlanHarvestDelivery(GoodsType != -1, count);
		if (delivery.accept) {
			pg->score[pg->total++] = count;

#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\t in " < nn < " finished with " <= count < " corns  <- any vanger \n";
#endif
			return delivery.reward;
		}
	}
	return 0;
}

int uvsBunch::bring_race_GOODS(char *Pname, listElem *&pe) {
	char *nn;
	uvsCultGame *pg = cycleTable[currentStage].Pgame;
	uvsItem *pi;

	const bool town_matches = (pg->typeTownEnd == UVS_TOWN::ESCAVE &&
								  !strcmp(nn = ((uvsEscave *)(pg->townEnd))->name, Pname)) ||
							  (pg->typeTownEnd == UVS_TOWN::SPOT &&
								  !strcmp(nn = ((uvsSpot *)(pg->townEnd))->name, Pname));
	if (town_matches) {
		pi = GetItem(pe, pg->GoodsTypeEnd, 0);
		const bool has_goods = pi != NULL;

		if (has_goods) {
			const vangers::core::RaceDeliveryPlan plan =
				vangers::core::PlanRaceDelivery(town_matches, has_goods, pg->GoodsEndCount, false);
			if (plan.counted)
				pg->result++;

#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\t in " < nn < " with result " <= pg->result < "  <- ";
#endif
		}

		while (pi) {
			pi->delink(pe);
			delete pi;
			pi = GetItem(pe, pg->GoodsTypeEnd, 0);
		}

		const vangers::core::RaceDeliveryPlan plan =
			vangers::core::PlanRaceDelivery(town_matches, has_goods, pg->GoodsEndCount, pi != NULL);
		if (plan.refund) {
			pg->GoodsEndCount--;
			return plan.reward;
		}
#ifdef STAND_REPORT
		else if (pi)
			stand < " finished any\n";
#endif
	}
	return 0;
}

void uvsEscave::add_goods_to_shop(void) { // znfo - добавка товаров в магазин
	int i, n;
	uvsItem *pi;
	uvsTradeItem *pt = (uvsTradeItem *)Ptrade;

	// #ifdef ZMOD_BETA
	//	//znfo - безусловное удаление кукиша в сингле
	//	if (!NetworkON) {
	// #endif
	pi = GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CONLARVER, 0);
	if (pi) {
		pi->delink(Pshop->Pitem);
		delete pi;
	}
	// #ifdef ZMOD_BETA
	//	}
	// #endif

	if (Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
		return;

	if (vangers::legacy::network_on() && uvsGoodsON) {
		vangers::legacy::gamer_result().phlegma_buy *= (int)(vangers::legacy::gamer_result().phlegma_buy < 0);
		vangers::legacy::gamer_result().toxick_buy *= (int)(vangers::legacy::gamer_result().toxick_buy < 0);
	}

	std::vector<vangers::core::ShopStockRequest> stock_requests;

	while (pt) {
		if (vangers::legacy::network_on()) {
			n = vangers::legacy::quantity();

			if (n > 32)
				n = 32;

			switch (pt->type) {
			case UVS_ITEM_TYPE::NYMBOS:
				n -= vangers::legacy::gamer_result().nymbos_buy;
				break;
			case UVS_ITEM_TYPE::HEROIN:
				n -= vangers::legacy::gamer_result().heroin_buy;
				break;
			case UVS_ITEM_TYPE::SHRUB:
				n -= vangers::legacy::gamer_result().shrub_buy;
				break;
			case UVS_ITEM_TYPE::POPONKA:
				n -= vangers::legacy::gamer_result().poponka_buy;
				break;
			}
		} else {
			n = vangers::core::StockQuantity(RND(5));

			if (pt->type == UVS_ITEM_TYPE::POPONKA)
				n = vangers::core::PoponkaQuantity(DG_POPONKA_MAX);
		}

		stock_requests.push_back(
			vangers::core::ShopStockRequest{pt->type, n, pt->type == UVS_ITEM_TYPE::POPONKA}
		);
		pt = (uvsTradeItem *)(pt->next);
	}

	const std::vector<vangers::core::ShopStockEntry> stock_plan = vangers::core::BuildShopStockPlan(
		stock_requests, Pworld->gIndex, DG_POPONKA_MAX, uvsPoponkaID
	);
	for (const vangers::core::ShopStockEntry &entry : stock_plan) {
		(pi = new uvsItem(entry.type))->link(Pshop->Pitem);
		pi->param1 = entry.param1;
		if (entry.param2 >= 0)
			pi->param2 = entry.param2;
	}
#ifdef ALL_ITEM_IN_SHOP
	if (1) {
#else
	if (!vangers::legacy::network_on() && vangers::legacy::gamer()->CirtDelivery() >= CIRT_FOR_CONLARVER) {
#endif
		pi = GetItem(Pshop->Pitem, UVS_ITEM_TYPE::CONLARVER, 0);

		if (!pi) {
			(pi = new uvsItem(UVS_ITEM_TYPE::CONLARVER))->link(Pshop->Pitem);
		}
	}

#ifdef ALL_ITEM_IN_SHOP
	const bool all_items = true;
#else
	const bool all_items = false;
#endif

	if (vangers::core::MayOfferTabuTask(
			vangers::legacy::gamer()->Pworld->gIndex,
			vangers::legacy::gamer_result().nymbos_total,
			vangers::legacy::gamer_result().phlegma_total,
			vangers::legacy::gamer_result().heroin_total,
			vangers::legacy::gamer_result().shrub_total,
			vangers::legacy::gamer_result().poponka_total,
			vangers::legacy::gamer_result().toxick_total,
			all_items,
			vangers::legacy::network_on() != 0
		)) {
		const int task = vangers::core::FindTabuTask(
			TabuTaskID, TabuTaskCount, RND(TabuTaskCount), [](int index) {
				return !TabuTable[index]->status && TabuTable[index]->is_able();
			}
		);
		if (task >= 0) {
			(pi = new uvsItem(UVS_ITEM_TYPE::TABUTASK))->link(Pshop->Pitem);
			pi->param1 = Pworld->gIndex << 16;
			pi->param2 = task;
		}

		if (vangers::core::MayOfferPassenger(all_items, TabuTaskGood, PassagerWait != 0)) {
			PassagerWait = 1;
			const int passenger_item = vangers::core::PassengerItemForWorld(Pworld->gIndex);
			if (passenger_item != vangers::core::PassengerItemNone) {
				const int passenger_type = passenger_item == vangers::core::PassengerItemEleepod
											   ? UVS_ITEM_TYPE::ELEEPOD
										   : passenger_item == vangers::core::PassengerItemBeeboorat
											   ? UVS_ITEM_TYPE::BEEBOORAT
											   : UVS_ITEM_TYPE::ZEEX;
				(pi = new uvsItem(passenger_type))->link(Pshop->Pitem);
				pi->param1 = Pworld->gIndex << 16;

				switch (vangers::core::PassengerTargetKindForWorld(Pworld->gIndex)) {
				case vangers::core::PassengerTargetKind::FirstSpot:
					pi->param2 = TabuTaskID | (Pworld->sptT[0]->TabuTaskID << 16);
					break;
				case vangers::core::PassengerTargetKind::RandomSpot:
					pi->param2 =
						TabuTaskID | (Pworld->sptT[RND(Pworld->sptTmax)]->TabuTaskID << 16);
					break;
				case vangers::core::PassengerTargetKind::EscaveOrSpot: {
					int WorldID = RND(3);
					const bool second_roll = RND(2) != 0;

					if (vangers::core::PassengerTargetPrefersEscave(WorldID, second_roll))
						pi->param2 = TabuTaskID | (vangers::legacy::world_table()[WorldID]->escT[0]->TabuTaskID << 16);
					else
						pi->param2 = TabuTaskID | (vangers::legacy::world_table()[WorldID]
														  ->sptT[RND(vangers::legacy::world_table()[WorldID]->sptTmax)]
														  ->TabuTaskID
													  << 16);
					break;
				}
				case vangers::core::PassengerTargetKind::None:
					break;
				} //  end switch
			}
		} //  end if
	} //  end if
}

void uvsSpot::add_goods_to_shop(void) {
	int i, n;
	uvsItem *pi;
	uvsTradeItem *pt = (uvsTradeItem *)Ptrade;

	if (Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
		return;

	if (vangers::legacy::network_on() && uvsGoodsON) {
		vangers::legacy::gamer_result().nymbos_buy *= (int)(vangers::legacy::gamer_result().nymbos_buy < 0);
		vangers::legacy::gamer_result().heroin_buy *= (int)(vangers::legacy::gamer_result().heroin_buy < 0);
		vangers::legacy::gamer_result().shrub_buy *= (int)(vangers::legacy::gamer_result().shrub_buy < 0);
		vangers::legacy::gamer_result().poponka_buy *= (int)(vangers::legacy::gamer_result().poponka_buy < 0);
	}

	std::vector<vangers::core::ShopStockRequest> stock_requests;

	while (pt) {
		if (vangers::legacy::network_on()) {
			n = vangers::legacy::quantity();
			if (n > 32)
				n = 32;

			switch (pt->type) {
			case UVS_ITEM_TYPE::PHLEGMA:
				n -= vangers::legacy::gamer_result().phlegma_buy;
				break;
			case UVS_ITEM_TYPE::TOXICK:
				n -= vangers::legacy::gamer_result().toxick_buy;
				break;
			}
		} else {
			n = vangers::core::StockQuantity(RND(5));

			if (pt->type == UVS_ITEM_TYPE::POPONKA)
				n = vangers::core::PoponkaQuantity(DG_POPONKA_MAX);
		}

		stock_requests.push_back(
			vangers::core::ShopStockRequest{pt->type, n, pt->type == UVS_ITEM_TYPE::POPONKA}
		);
		pt = (uvsTradeItem *)(pt->next);
	} //  end while

	const std::vector<vangers::core::ShopStockEntry> stock_plan = vangers::core::BuildShopStockPlan(
		stock_requests, Pworld->gIndex, DG_POPONKA_MAX, uvsPoponkaID
	);
	for (const vangers::core::ShopStockEntry &entry : stock_plan) {
		(pi = new uvsItem(entry.type))->link(Pshop->Pitem);
		pi->param1 = entry.param1;
		if (entry.param2 >= 0)
			pi->param2 = entry.param2;
	}

#ifdef ALL_ITEM_IN_SHOP
	const bool all_items = true;
#else
	const bool all_items = false;
#endif

	if (vangers::core::MayOfferTabuTask(
			vangers::legacy::gamer()->Pworld->gIndex,
			vangers::legacy::gamer_result().nymbos_total,
			vangers::legacy::gamer_result().phlegma_total,
			vangers::legacy::gamer_result().heroin_total,
			vangers::legacy::gamer_result().shrub_total,
			vangers::legacy::gamer_result().poponka_total,
			vangers::legacy::gamer_result().toxick_total,
			all_items,
			vangers::legacy::network_on() != 0
		)) {
		const int task = vangers::core::FindTabuTask(
			TabuTaskID, TabuTaskCount, RND(TabuTaskCount), [](int index) {
				return !TabuTable[index]->status && TabuTable[index]->is_able();
			}
		);
		if (task >= 0) {
			(pi = new uvsItem(UVS_ITEM_TYPE::TABUTASK))->link(Pshop->Pitem);
			pi->param1 = Pworld->gIndex << 16;
			pi->param2 = task;
		}

		if (vangers::core::MayOfferPassenger(all_items, TabuTaskGood, PassagerWait != 0)) {
			PassagerWait = 1;
			switch (Pworld->gIndex) {
			case 0:
				(pi = new uvsItem(UVS_ITEM_TYPE::ELEEPOD))->link(Pshop->Pitem);
				pi->param1 = Pworld->gIndex << 16;
				pi->param2 = TabuTaskID | (Pworld->escT[0]->TabuTaskID << 16);
				break;
			case 1:
				(pi = new uvsItem(UVS_ITEM_TYPE::BEEBOORAT))->link(Pshop->Pitem);
				pi->param1 = Pworld->gIndex << 16;

				if (RND(2))
					pi->param2 = TabuTaskID | (Pworld->escT[0]->TabuTaskID << 16);
				else {
					int where;

					if (Pworld->sptT[0] == this)
						where = 1;
					else
						where = 0;

					pi->param2 = TabuTaskID | (Pworld->sptT[where]->TabuTaskID << 16);
				}
				break;
			case 2: {
				(pi = new uvsItem(UVS_ITEM_TYPE::ZEEX))->link(Pshop->Pitem);
				pi->param1 = Pworld->gIndex << 16;

				int WorldID = RND(3);

				if (RND(2) && WorldID != 2)
					pi->param2 =
						TabuTaskID |
						(vangers::legacy::world_table()[WorldID]->sptT[RND(vangers::legacy::world_table()[WorldID]->sptTmax)]->TabuTaskID
							<< 16);
				else
					pi->param2 = TabuTaskID | (vangers::legacy::world_table()[WorldID]->escT[0]->TabuTaskID << 16);
			} break;
			} //  end switch
		} //  end if
	} //  end if
}

int uvsBunch::game_now(char *Pname, uvsCultGame *&Pg) {
	uvsCultGame *pg = cycleTable[currentStage].Pgame;

	Pg = NULL;

	if (!pg)
		return 0;

	const bool is_race = pg->GameType == UVS_GAME_TYPE::RACE;
	bool town_match = false;
	if (is_race) {
		const bool town_is_escave = pg->typeTownBeg == UVS_TOWN::ESCAVE;
		bool escave_matches = false;
		bool spot_matches = false;
		if (town_is_escave)
			escave_matches = !strcmp(((uvsEscave *)(pg->townBeg))->name, Pname);
		else
			spot_matches = !strcmp(((uvsSpot *)(pg->townBeg))->name, Pname);
		town_match =
			vangers::core::CultTownMatches(true, town_is_escave, escave_matches, spot_matches);
	}

	if (!vangers::core::CanStartCultGame(
			true, pg->GoodsEndCount, pg->GoodsBegCount, pg->total, is_race, town_match
		))
		return 0;

	Pg = pg;
	return 1;
}

void uvsVanger::Quant(void) {
	uvsCultGame *pg;

	c_All_Number++;
	switch (shape) {
	case UVS_VANGER_SHAPE::BUNCH_SLAVE:
		c_S_Number++;
		switch (status) {
		case UVS_VANGER_STATUS::GAME_BEGIN_ESCAVE:
			if (Pescave->locked || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pescave);
#endif
			break;
		case UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_ESCAVE:
			if (!Pescave->real_hunter_now(this) || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE_HUNTER;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pescave);
#endif
			break;
		case UVS_VANGER_STATUS::GAME_BEGIN_SPOT:
			if (Pspot->locked || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pspot);
#endif
			break;
		case UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_SPOT:
			if (!Pspot->real_hunter_now(this) || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE_HUNTER;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pspot);
#endif
			break;
		case UVS_VANGER_STATUS::ESCAVE_SLEEPING:
			if (isBunchReady() && (Pescave->may_go_away(Pmechos, shape))) {
				const bool killer_ready = prepare_killer();
				const bool game_soon = killer_ready ? false : Pescave->game_soon();
				const bool game_soon_roll_nonzero = game_soon ? (RND(2) != 0) : false;
				const bool wait = game_soon && game_soon_roll_nonzero;
				const bool game_now = (!killer_ready && !wait) ? Pescave->game_now(pg) : false;
				const bool go_out_roll_zero =
					(!killer_ready && !wait && !game_now) ? (RND(2) == 0) : false;
				const vangers::core::BunchSlaveEscaveAction action =
					vangers::core::DecideBunchSlaveEscave(
						killer_ready, game_soon, game_soon_roll_nonzero, game_now, go_out_roll_zero
					);
				if (action == vangers::core::BunchSlaveEscaveAction::Wait) {
					status = UVS_VANGER_STATUS::ESCAVE_WAITING;
					break;
				}
				switch (action) {
				case vangers::core::BunchSlaveEscaveAction::GoToGamer:
					go_to_GAMER();
					break;
				case vangers::core::BunchSlaveEscaveAction::AddToGame:
					add_to_game(pg);
					break;
				case vangers::core::BunchSlaveEscaveAction::GoFromEscave:
					Event(UVS_EVENT::GO_FROM_ESCAVE);
					break;
				case vangers::core::BunchSlaveEscaveAction::GoCirt:
					Event(UVS_EVENT::GO_CIRT);
					break;
				case vangers::core::BunchSlaveEscaveAction::Wait:
				case vangers::core::BunchSlaveEscaveAction::None:
					break;
				}

				if (status != UVS_VANGER_STATUS::ESCAVE_SLEEPING)
					owner->randVRes();
#ifdef _ROAD_
				if (isActive())
					addVanger(this, Pescave);
#endif
			}
			break;
		case UVS_VANGER_STATUS::SPOT_SLEEPING:
			if (isBunchReady() && (!Pspot->locked)) {
				const bool game_soon = Pspot->game_soon();
				const bool wait_roll_zero = game_soon ? (RND(3) == 0) : false;
				const bool wait = game_soon && wait_roll_zero;
				const bool game_now = (!wait) ? Pspot->game_now(pg) : false;
				const vangers::core::BunchSlaveSpotAction action =
					vangers::core::DecideBunchSlaveSpot(game_soon, wait_roll_zero, game_now);
				if (action == vangers::core::BunchSlaveSpotAction::Wait) {
					status = UVS_VANGER_STATUS::SPOT_WAITING;
					break;
				}
				if (action == vangers::core::BunchSlaveSpotAction::AddToGame) {
					add_to_game(pg);
				} else if (action == vangers::core::BunchSlaveSpotAction::GoFromSpot) {
					Event(UVS_EVENT::GO_FROM_SPOT);
				}
				if (status != UVS_VANGER_STATUS::SPOT_SLEEPING)
					owner->randVRes();
#ifdef _ROAD_
				if (isActive())
					addVanger(this, Pspot);
#endif
			}
			break;
		case UVS_VANGER_STATUS::MOVEMENT:
		case UVS_VANGER_STATUS::FREE_MOVEMENT:
		case UVS_VANGER_STATUS::RACE:
		case UVS_VANGER_STATUS::RACE_HUNTER:
		case UVS_VANGER_STATUS::GATHERING:
		case UVS_VANGER_STATUS::WAIT_GAMER:
			break;
		case UVS_VANGER_STATUS::PASSAGE_GAP:
			if (!--locTimer) {
				if (makeJump()) {
#ifdef _ROAD_
					if (isActive())
						addVanger(this, Ppassage);
#endif
				} else
					locTimer = 1;
			}
			break;
		case UVS_VANGER_STATUS::AIM_HANDLE:
			if (!--locTimer)
				aimHandle();
			break;
		}
		break;
	case UVS_VANGER_SHAPE::CARAVAN:
	case UVS_VANGER_SHAPE::RANGER:
	case UVS_VANGER_SHAPE::THIEF:
		if (shape == UVS_VANGER_SHAPE::THIEF)
			c_A_Number++;
		else
			c_R_Number++;
		switch (status) {
		case UVS_VANGER_STATUS::GAME_BEGIN_ESCAVE:
			if (Pescave->locked || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pescave);
#endif
			break;
		case UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_ESCAVE:
			if (!Pescave->real_hunter_now(this) || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE_HUNTER;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pescave);
#endif
			break;

		case UVS_VANGER_STATUS::GAME_BEGIN_SPOT:
			if (Pspot->locked || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pspot);
#endif
			break;
		case UVS_VANGER_STATUS::GAME_HUNTER_BEGIN_SPOT:
			if (!Pspot->real_hunter_now(this) || (--locTimer > 0))
				break;
			status = UVS_VANGER_STATUS::RACE_HUNTER;
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pspot);
#endif
			break;

		case UVS_VANGER_STATUS::ESCAVE_SLEEPING:
			if (isBunchReady() && (Pescave->may_go_away(Pmechos, shape))) {
				const bool thief_shape = shape == UVS_VANGER_SHAPE::THIEF;
				const bool game_soon = Pescave->game_soon();
				const bool game_now = game_soon ? false : Pescave->game_now(pg);
				const bool can_thief = !game_soon && !game_now && !thief_shape;
				const bool thief_roll_zero = can_thief ? (RND(48) == 0) : false;
				const bool shop_roll_zero = (can_thief && !thief_roll_zero) ? (RND(5) == 0) : false;
				const bool go_out_roll_zero =
					(!game_soon && !game_now && !thief_roll_zero && !shop_roll_zero) ? (RND(2) == 0)
																					 : false;
				const vangers::core::CaravanEscaveAction action =
					vangers::core::DecideCaravanEscave(
						thief_shape,
						game_soon,
						game_now,
						thief_roll_zero,
						shop_roll_zero,
						go_out_roll_zero
					);
				if (action == vangers::core::CaravanEscaveAction::Wait) {
					status = UVS_VANGER_STATUS::ESCAVE_WAITING;
					break;
				}
				switch (action) {
				case vangers::core::CaravanEscaveAction::AddToGame:
					add_to_game(pg);
					break;
				case vangers::core::CaravanEscaveAction::Thief:
					Event(UVS_EVENT::THIEF);
					break;
				case vangers::core::CaravanEscaveAction::ThiefShop:
					Event(UVS_EVENT::THIEF_FROM_SHOP);
					break;
				case vangers::core::CaravanEscaveAction::GoFromEscave:
					Event(UVS_EVENT::GO_FROM_ESCAVE);
					break;
				case vangers::core::CaravanEscaveAction::GoNewEscave:
					Event(UVS_EVENT::GO_NEW_ESCAVE);
					break;
				case vangers::core::CaravanEscaveAction::Wait:
				case vangers::core::CaravanEscaveAction::None:
					break;
				}
				if (status != UVS_VANGER_STATUS::ESCAVE_SLEEPING)
					owner->randVRes();
#ifdef _ROAD_
				if (isActive())
					addVanger(this, Pescave);
#endif
			}
			break;
		case UVS_VANGER_STATUS::SPOT_SLEEPING:
			if (isBunchReady() && (!Pspot->locked)) {
				const bool thief_shape = shape == UVS_VANGER_SHAPE::THIEF;
				const bool game_soon = Pspot->game_soon();
				const bool game_now = game_soon ? false : Pspot->game_now(pg);
				const bool thief_roll_zero =
					(!game_soon && !game_now && !thief_shape) ? (RND(48) == 0) : false;
				const vangers::core::CaravanSpotAction action = vangers::core::DecideCaravanSpot(
					thief_shape, game_soon, game_now, thief_roll_zero
				);
				if (action == vangers::core::CaravanSpotAction::Wait) {
					status = UVS_VANGER_STATUS::SPOT_WAITING;
					break;
				}
				if (action == vangers::core::CaravanSpotAction::AddToGame) {
					add_to_game(pg);
				} else if (action == vangers::core::CaravanSpotAction::ThiefFromSpot) {
					thief_from_spot(Pspot);
				} else if (action == vangers::core::CaravanSpotAction::GoFromSpot) {
					Event(UVS_EVENT::GO_FROM_SPOT);
				}

				if (status != UVS_VANGER_STATUS::SPOT_SLEEPING)
					owner->randVRes();
#ifdef _ROAD_
				if (isActive())
					addVanger(this, Pspot);
#endif
			}
			break;
		case UVS_VANGER_STATUS::MOVEMENT:
		case UVS_VANGER_STATUS::FREE_MOVEMENT:
		case UVS_VANGER_STATUS::RACE:
		case UVS_VANGER_STATUS::RACE_HUNTER:
		case UVS_VANGER_STATUS::GATHERING:
		case UVS_VANGER_STATUS::WAIT_GAMER:

			break;
		case UVS_VANGER_STATUS::PASSAGE_GAP:
			if (!--locTimer) {
				if (makeJump()) {
#ifdef _ROAD_
					if (isActive())
						addVanger(this, Ppassage);
#endif
				} else
					locTimer = 1;
			}
			break;
		}
		break;
	case UVS_VANGER_SHAPE::TABUTASK:
		switch (status) {
		case UVS_VANGER_STATUS::SPOT_SLEEPING: {
			const vangers::core::TabutaskSleepAction action =
				vangers::core::DecideTabutaskSleep(true, false);
			if (action == vangers::core::TabutaskSleepAction::GoFromSpot)
				Event(UVS_EVENT::GO_FROM_SPOT);

			if (status != UVS_VANGER_STATUS::SPOT_SLEEPING)
				owner->randVRes();
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pspot);
#endif
			break;
		}
		case UVS_VANGER_STATUS::ESCAVE_SLEEPING: {
			const vangers::core::TabutaskSleepAction action =
				vangers::core::DecideTabutaskSleep(false, RND(2) == 0);
			if (action == vangers::core::TabutaskSleepAction::GoFromEscave)
				Event(UVS_EVENT::GO_FROM_ESCAVE);
			else
				Event(UVS_EVENT::GO_NEW_ESCAVE);

			if (status != UVS_VANGER_STATUS::ESCAVE_SLEEPING)
				owner->randVRes();
#ifdef _ROAD_
			if (isActive())
				addVanger(this, Pescave);
#endif
			break;
		}
		case UVS_VANGER_STATUS::MOVEMENT:
		case UVS_VANGER_STATUS::FREE_MOVEMENT:
			break;
		case UVS_VANGER_STATUS::PASSAGE_GAP:
			if (!--locTimer) {
				if (makeJump()) {
#ifdef _ROAD_
					if (isActive())
						addVanger(this, Ppassage);
#endif
				} else
					locTimer = 1;
			}
			break;
		}; //  end switch
		break;
	case UVS_VANGER_SHAPE::KILLER:
		switch (status) {
		case UVS_VANGER_STATUS::MOVEMENT:
		case UVS_VANGER_STATUS::FREE_MOVEMENT:
		case UVS_VANGER_STATUS::WAIT_GAMER:
			break;
		case UVS_VANGER_STATUS::PASSAGE_GAP:
			if (!--locTimer) {
				if (makeJump()) {
#ifdef _ROAD_
					if (isActive())
						addVanger(this, Ppassage);
#endif
				} else
					locTimer = 1;
			}
			break;
		} //  end switch
		break;
	case UVS_VANGER_SHAPE::GAMER:
		switch (status) {
#ifdef _ROAD_
		case UVS_VANGER_STATUS::GO_NEW_WORLD:
			/*{
				Pworld -> getItemFromCrypt(UVS_CRYPT::DEVICE);
				Pworld -> getItemFromCrypt(UVS_CRYPT::AMMO);
				Pworld -> getItemFromCrypt(UVS_CRYPT::ARMO_LIGHT);
				Pworld -> getItemFromCrypt(UVS_CRYPT::ARMO_HEAVY);
			} else {
				Pworld -> updateCrypt();
			}*/

			EffectsOff();

			Pworld->GamerVisit++;

			if (vangers::legacy::world_table()[Pworld->gIndex]->escTmax) {
				vangers::legacy::current_cycle() = vangers::legacy::world_table()[Pworld->gIndex]->escT[0]->Pbunch->currentStage;
				if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
					vangers::legacy::current_world_unable() = 1;
				else
					vangers::legacy::current_world_unable() = 0;
			} else {
				vangers::legacy::current_cycle() = 0;
				vangers::legacy::current_world_unable() = 0;
			}

			if (vangers::legacy::world_table()[Pworld->gIndex]->escTmax)
				vangers::legacy::cur_location_name() = vangers::legacy::world_table()[Pworld->gIndex]->escT[0]->name;
			else
				vangers::legacy::cur_location_name() = "";

			ChangeWorld(Pworld->gIndex);	  // смена мира
			addVanger(this, pos_x, pos_y, 1); // человек
			uvsWorldReload(Pworld->gIndex);
			if (!Pworld->GamerVisit) {
				ShowDominanceMessage(10);
				vangers::legacy::gamer_result().dominance += 10;
				if (vangers::legacy::gamer_result().dominance > 100)
					vangers::legacy::gamer_result().dominance = 100;
			}

#	ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\nTeleport on the World  " < Pworld->name < "  visit " <= Pworld->GamerVisit <
				"\n";
#	endif
			status = UVS_VANGER_STATUS::MOVEMENT;
			break;
#endif
		case UVS_VANGER_STATUS::GO_NEW_ESCAVE: {
			const vangers::core::WorldVisitPlan visit =
				vangers::core::PlanWorldVisit(Pworld->GamerVisit, vangers::legacy::gamer_result().dominance);
			Pworld->GamerVisit = visit.visit_after;

			const bool has_escaves = vangers::legacy::world_table()[Pworld->gIndex]->escTmax != 0;
			const vangers::core::JumpCyclePlan cycle = vangers::core::PlanJumpCycle(
				has_escaves,
				has_escaves ? vangers::legacy::world_table()[Pworld->gIndex]->escT[0]->Pbunch->currentStage : 0,
				has_escaves && vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE
			);
			vangers::legacy::current_cycle() = cycle.cycle;
			vangers::legacy::current_world_unable() = cycle.world_unable ? 1 : 0;

			ChangeWorld(Pworld->gIndex, 0); // смена мира
			if (visit.show_dominance)
				ShowDominanceMessage(10);
			vangers::legacy::gamer_result().dominance = visit.dominance_after;
#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "\nTeleport on the World  " < Pworld->name < "  visit " <= Pworld->GamerVisit <
				"\n";
#endif
			status = UVS_VANGER_STATUS::SHOPPING;
			locTimer = 1;
			break;
		}
		case UVS_VANGER_STATUS::MOVE_TO_MECHOS:
			ChangeVanger();
			addVanger(this, pos_x, pos_y, 1); // человек
			uvsWorldReload(Pworld->gIndex);
			status = UVS_VANGER_STATUS::MOVEMENT;
			break;
		case UVS_VANGER_STATUS::PASSAGE_GAP:
			if (!--locTimer)
				makeJump();
			break;
		case UVS_VANGER_STATUS::SHOPPING:
#ifdef _ROAD_
			if (--locTimer)
				break;
			status = UVS_VANGER_STATUS::IN_SHOP;
			vangers::legacy::game_quant_return_value() = RTO_ESCAVE_ID;
#endif
			break;
		}
		break;
	case UVS_VANGER_SHAPE::GAMER_SLAVE:
		break;
	}
}

// znfo event (for bots?)
void uvsVanger::Event(UvsEventType ev) {
	const vangers::core::VangerEventDecision decision = vangers::core::DecideVangerEvent(
		static_cast<vangers::core::VangerEvent>(ev), shape == UVS_VANGER_SHAPE::GAMER
	);

	switch (decision.action) {
	case vangers::core::VangerEventAction::ThiefEscave:
		thief_from_escave(Pescave);
		break;
	case vangers::core::VangerEventAction::ThiefShop:
		thief_from_shop(Pescave->Pshop);
		break;
	case vangers::core::VangerEventAction::GoFromEscave:
		go_from_escave();
		break;
	case vangers::core::VangerEventAction::GoFromSpot:
		go_from_spot();
		break;
	case vangers::core::VangerEventAction::GoCirt:
		goCirt();
		break;
	case vangers::core::VangerEventAction::GoNewEscave:
		goNewEscave();
		break;
	case vangers::core::VangerEventAction::SpotArrival:
		spotArrival();
		break;
	case vangers::core::VangerEventAction::EscaveArrival:
		homeArrival();
		break;
	case vangers::core::VangerEventAction::AimArrival:
		aimHandle();
		break;
	case vangers::core::VangerEventAction::Destroy:
		destroy();
		break;
	case vangers::core::VangerEventAction::None:
		break;
	}

	switch (decision.status) {
	case vangers::core::VangerEventStatus::GoNewEscave:
		status = UVS_VANGER_STATUS::GO_NEW_ESCAVE;
		break;
	case vangers::core::VangerEventStatus::SpotSleeping:
		status = UVS_VANGER_STATUS::SPOT_SLEEPING;
		break;
	case vangers::core::VangerEventStatus::Shopping:
		status = UVS_VANGER_STATUS::SHOPPING;
		break;
	case vangers::core::VangerEventStatus::EscaveSleeping:
		status = UVS_VANGER_STATUS::ESCAVE_SLEEPING;
		break;
	case vangers::core::VangerEventStatus::PassageGap:
		status = UVS_VANGER_STATUS::PASSAGE_GAP;
		break;
	case vangers::core::VangerEventStatus::GoNewWorld:
		status = UVS_VANGER_STATUS::GO_NEW_WORLD;
		break;
	case vangers::core::VangerEventStatus::Unchanged:
		break;
	}

	if (decision.shift_orders) {
		shiftOrders();
	}

	switch (decision.timer) {
	case vangers::core::VangerEventTimer::Loc:
		locTimer = LOC_TIME;
		break;
	case vangers::core::VangerEventTimer::One:
		locTimer = 1;
		break;
	case vangers::core::VangerEventTimer::PassageGap:
		locTimer = V_PGAP_TIME;
		break;
	case vangers::core::VangerEventTimer::Unchanged:
		break;
	}
}

void uvsVanger::go_from_escave(void) {
	uvsItem *pi;
	uvsSpot *ps = NULL;
	char *name = NULL;

	addInventory();

	int n = RND(Pescave->TradeCount);

	if (Pescave->TradeCount > 0) {
		listElem *pl = Pescave->Ptrade;
		for (int i = 0; i < n; i++)
			pl = pl->next;

		if (vangers::core::ExitBuysTradeItem(
				Pescave->TradeCount > 0, shape == UVS_VANGER_SHAPE::THIEF
			)) {
			pi = new uvsItem(((uvsTradeItem *)pl)->type);

			if (pi->type == UVS_ITEM_TYPE::POPONKA) {
				pi->param2 = vangers::core::SelectRandomPoponkaIndex(
					[](int n) { return static_cast<int>(RND(n)); }, uvsPoponkaID, DG_POPONKA_MAX
				);
			}
			addItem(pi, 1);
			pi->param1 = Pworld->gIndex << 16;
		}
		name = ((uvsTradeItem *)pl)->town_name;
	}
	ps = name != NULL ? (uvsSpot *)SpotTail->seekName(name) : NULL;
	uvsEscave *pe = name != NULL && ps == NULL ? (uvsEscave *)EscaveTail->seekName(name) : NULL;

	switch (vangers::core::PlanEscaveExit(name != NULL, ps != NULL, pe != NULL)) {
	case vangers::core::ExitDestination::RandomSpot: {
		ps = Pworld->getRandSpot();
		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_SPOT;
		ord->target = UVS_TARGET::SPOT;
		ord->Ptarget = (uvsTarget *)ps;
		Pspot = ps;
		break;
	}
	case vangers::core::ExitDestination::Spot: {
		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_SPOT;
		ord->target = UVS_TARGET::SPOT;
		ord->Ptarget = (uvsTarget *)ps;
		Pspot = ps;
		break;
	}
	case vangers::core::ExitDestination::Escave: {
		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_ESCAVE;
		ord->target = UVS_TARGET::ESCAVE;
		ord->Ptarget = (uvsTarget *)pe;
		break;
	}
	case vangers::core::ExitDestination::None:
		ErrH.Abort("uvsVanger::go_from_escave - go nothing");
	}

	status = UVS_VANGER_STATUS::MOVEMENT;
}

void uvsVanger::thief_from_escave(uvsEscave *pe) {
	uvsItem *pi = (uvsItem *)(pe->Pitem);

	const bool is_glorx = !strcmp(pe->Pworld->name, "Glorx");
	if (!vangers::core::ThiefSourceEligible(
			(Pmechos->status & UVS_MECHOS_USED::CARAVAN) != 0,
			pi != NULL,
			pi != NULL && pi->param1 != 0,
			is_glorx
		))
		return;

	pi->param1 = uvsTreasureThief;
	pi = new uvsItem(((uvsItem *)pi)->type);
	pi->param2 = Pworld->gIndex;
	if (!addItem(pi, 1))
		ErrH.Abort("uvsVanger::thief_from_escave");
#ifdef STAND_REPORT
	stand < "thief from " < pe->name < "\n";
#endif

	shape = UVS_VANGER_SHAPE::THIEF;
	// go_from_escave();
	goNewEscave();
	// Event(UVS_EVENT::GO_NEW_ESCAVE);
}

void uvsVanger::thief_from_spot(uvsSpot *ps) {
	uvsItem *pi = (uvsItem *)(ps->Pitem);

	if (!vangers::core::ThiefSourceEligible(
			(Pmechos->status & UVS_MECHOS_USED::CARAVAN) != 0,
			pi != NULL,
			pi != NULL && pi->param1 != 0,
			false
		))
		return;

	pi->param1 = uvsTreasureThief;
	pi = new uvsItem(((uvsItem *)pi)->type);
	pi->param2 = Pworld->gIndex;

	if (!addItem(pi, 1))
		ErrH.Abort("uvsVanger::thief_from_escave");
#ifdef STAND_REPORT
	stand < "thief from " < ps->name < "\n";
#endif

	shape = UVS_VANGER_SHAPE::THIEF;
	// go_from_escave();
	goNewEscave();
	// Event(UVS_EVENT::GO_NEW_ESCAVE);
}

void uvsVanger::thief_from_shop(uvsShop *ps) {
	uvsItem *pi;
	if (ps->locked)
		return;
	if (!(Pmechos->status & UVS_MECHOS_USED::CARAVAN))
		return;

	pi = GetItem_as_type(ps->Pitem, UVS_ITEM_STATUS::TREASURE);

	if (!pi)
		return;

	listElem *tmp = (listElem *)ps->Pitem;

	//((uvsItem*)pi) -> delink( tmp );
	pi->delink(tmp);
	if (!addItem(pi, 1))
		ErrH.Abort("uvsVanger::thief_from_shop");

	shape = UVS_VANGER_SHAPE::THIEF;
	goNewEscave();
	// Event(UVS_EVENT::GO_NEW_ESCAVE);
}

void uvsVanger::go_from_spot(void) {
	int i, n;
	uvsItem *pi;
	char *name = NULL;

	addInventory();

	n = RND(Pspot->TradeCount);
	if (Pspot->TradeCount > 0) {
		listElem *pl = Pspot->Ptrade;
		for (i = 0; i < n; i++)
			pl = pl->next;

		if (vangers::core::ExitBuysTradeItem(
				Pspot->TradeCount > 0, shape == UVS_VANGER_SHAPE::THIEF
			)) {
			pi = new uvsItem(((uvsTradeItem *)pl)->type);

			if (pi->type == UVS_ITEM_TYPE::POPONKA) {
				pi->param2 = vangers::core::SelectRandomPoponkaIndex(
					[](int n) { return static_cast<int>(RND(n)); }, uvsPoponkaID, DG_POPONKA_MAX
				);
			}

			pi->param1 = Pworld->gIndex << 16;
			addItem(pi, 1);
		}
		name = ((uvsTradeItem *)pl)->town_name;
	}
	uvsSpot *ps = name != NULL ? (uvsSpot *)SpotTail->seekName(name) : NULL;
	uvsEscave *pe = name != NULL && ps == NULL ? (uvsEscave *)EscaveTail->seekName(name) : NULL;

	switch (vangers::core::PlanSpotExit(name != NULL, ps != NULL, pe != NULL)) {
	case vangers::core::ExitDestination::Escave: {
		if (name == NULL)
			pe = Pworld->escT[0];
		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_ESCAVE;
		ord->target = UVS_TARGET::ESCAVE;
		ord->Ptarget = (uvsTarget *)pe;
		Pescave = pe;
		break;
	}
	case vangers::core::ExitDestination::Spot: {
		uvsOrder *ord = orderT; // первый элемент
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_SPOT;
		ord->target = UVS_TARGET::SPOT;
		ord->Ptarget = (uvsTarget *)ps;
		break;
	}
	case vangers::core::ExitDestination::None:
	case vangers::core::ExitDestination::RandomSpot:
		ErrH.Abort("uvsVanger::go_from_spot - go nothing");
	}
	status = UVS_VANGER_STATUS::MOVEMENT;
}

int uvsVanger::buildWay(uvsWorld *fromW, uvsWorld *toW) {
	uvsWorld *nextW, *tmpW = NULL;
	uvsWorld *lastfromW = NULL, *lasttoW = NULL;
	uvsOrder *ord;
	uvsPassage *pp;
	int i = 0;

	if (fromW->gIndex >= MAIN_WORLD_MAX) {
		lastfromW = fromW;
		fromW = fromW->pssT[0]->Poutput;

		ord = orderT;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_PASSAGE;
		ord->target = UVS_TARGET::PASSAGE;
		ord->Ptarget = (uvsTarget *)lastfromW->pssT[0];
		i = 1;
	}

	if (toW->gIndex >= MAIN_WORLD_MAX) {
		lasttoW = toW;
		toW = toW->pssT[0]->Poutput;
	}

	unsigned int linkage = ChainMap[toW->gIndex + fromW->gIndex * MAIN_WORLD_MAX];

	if (fromW == toW)
		return 0;

	int world_count = 0;
	for (listElem *pw = WorldTail; pw; pw = pw->next)
		++world_count;

	int hops[8] = {};
	const int hop_count =
		vangers::core::PlanWorldRoute(linkage, fromW->gIndex, toW->gIndex, world_count, i, hops, 8);
	for (int hop = 0; hop < hop_count; ++hop) {
		nextW = getWorld(hops[hop]);
		pp = fromW->getPassage(nextW);

		if (!pp)
			ErrH.Abort("buildWay:: not passage");

		ord = orderT + i;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_PASSAGE;
		ord->target = UVS_TARGET::PASSAGE;
		ord->Ptarget = (uvsTarget *)pp;
		fromW = nextW;
		++i;
	}

	i++;
	if (lasttoW) {
		pp = fromW->getPassage(lasttoW);
		ord = orderT + i;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_PASSAGE;
		ord->target = UVS_TARGET::PASSAGE;
		ord->Ptarget = (uvsTarget *)pp;
		i++;
	}

	return (i);
}

void uvsVanger::goCirt(void) {
	uvsItem *pi;
	uvsDolly *pdl = owner->cycleTable[owner->currentStage].Pdolly;

	const bool caught = pdl->status == UVS_DOLLY_STATUS::CATCH;
	const bool roll_zero = caught ? !RND(10) : false;
	const vangers::core::CirtChaseOutcome outcome = vangers::core::DecideCirtChase(
		(Pmechos->status & UVS_MECHOS_USED::HARVEST) != 0,
		pdl->Pworld->gIndex,
		caught,
		uvsKillerNow(),
		roll_zero
	);
	if (outcome == vangers::core::CirtChaseOutcome::Blocked) {
		return;
	}

	addInventory();

	if (outcome == vangers::core::CirtChaseOutcome::Capture) {
		go_to_GAMER();
		return;
	}
	if (outcome == vangers::core::CirtChaseOutcome::Retreat) {
		return;
	}

	{
		pi = new uvsItem(UVS_ITEM_TYPE::CIRTAINER);
		if (!addItem(pi, 0)) {
			delete pi;
			return;
		}

		uvsWorld *fromW = Pworld;
		uvsWorld *toW = pdl->Pworld;
		int offset;
		uvsOrder *ord;

		offset = buildWay(fromW, toW);

		ord = orderT + offset;
		ord->type = UVS_ORDER::CIRT_GATHERING;
		ord->event = UVS_EVENT::GO_CIRT;
		ord->target = UVS_TARGET::DOLLY;
		ord->Ptarget = (uvsTarget *)pdl;

		status = UVS_VANGER_STATUS::MOVEMENT;
	}
	// cirtStage = owner -> currentStage;
}

void uvsVanger::goHome(void) {
	uvsWorld *fromW = Pworld;
	uvsWorld *toW = owner->Pescave->Pworld;
	uvsOrder *ord;
	int offset;

	offset = buildWay(fromW, toW);

	ord = orderT + offset;
	ord->type = UVS_ORDER::MOVING;
	ord->event = UVS_EVENT::GO_ESCAVE;
	ord->target = UVS_TARGET::ESCAVE;
	ord->Ptarget = (uvsTarget *)(owner->Pescave);

	if (!owner->Pescave)
		ErrH.Abort("Error");

	status = UVS_VANGER_STATUS::MOVEMENT;
}

int uvsVanger::prepare_killer(void) {
	const bool bunch_kill_flag =
		(Pescave->Pbunch->status & ((int)(UVS_BUNCH_STATUS::KILL_GAMER))) != 0;
	const bool mech_killer_status = (Pmechos->status & ((int)UVS_MECHOS_USED::KILLER)) != 0;
	const vangers::core::KillerPreparationPlan preparation = vangers::core::PlanKillerPreparation(
		bunch_kill_flag,
		uvsKillerNow(),
		status == UVS_VANGER_STATUS::ESCAVE_SLEEPING,
		mech_killer_status
	);
	if (!preparation.eligible) {
		return 0;
	}

	Pescave->Pshop->sellMechos(Pmechos, (int)(UVS_MECHOS_USED::KILLER));
	Pmechos->color = Pescave->Pbunch->biosNindex;

	if (preparation.activate) {
		shape = UVS_VANGER_SHAPE::KILLER;
		Pescave->Pbunch->status ^= (int)(UVS_BUNCH_STATUS::KILL_GAMER);
		addInventory();
		go_to_GAMER();
		return 1;
	}
	return 0;
}

void uvsVanger::prepare_caravan(void) {
	uvsShop *ps;
	uvsItem *pi;

	if (status == UVS_VANGER_STATUS::ESCAVE_SLEEPING) {
		ps = Pescave->Pshop;
	} else {
		ps = Pspot->Pshop;
	}

	const bool caravan_mech = (Pmechos->status & UVS_MECHOS_USED::CARAVAN) != 0;
	const bool bunch_unable = Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE;

	uvsItem *artifact = NULL;
	uvsItem *part = NULL;
	if (caravan_mech && !bunch_unable) {
		artifact = GetItem_as_type(ps->Pitem, UVS_ITEM_STATUS::ARTIFACT);
		if (!artifact) {
			part = GetItem_as_type(ps->Pitem, UVS_ITEM_STATUS::MECHOS_PART);
		}
	}

	switch (vangers::core::ChooseCaravanCargo(
		caravan_mech, bunch_unable, artifact != NULL, part != NULL
	)) {
	case vangers::core::CaravanCargo::Artifact:
		pi = artifact;
		((uvsItem *)pi)->delink(ps->Pitem);
		addItem(pi, 1);
		shape = UVS_VANGER_SHAPE::CARAVAN;
		break;
	case vangers::core::CaravanCargo::MechosPart:
		pi = part;
		((uvsItem *)pi)->delink(ps->Pitem);
		addItem(pi, 1);
		shape = UVS_VANGER_SHAPE::CARAVAN;
		break;
	case vangers::core::CaravanCargo::None:
		break;
	}

	addInventory();
}

void uvsVanger::goNewEscave(void) {
	const vangers::core::NewEscavePlan plan = vangers::core::PlanNewEscave(shape);
	if (plan.add_inventory) {
		addInventory();
	}
	if (plan.try_killer) {
		const bool killer = prepare_killer() != 0;
		if (!killer && plan.try_caravan_on_killer_failure && !RND(10)) {
			prepare_caravan();
		}
	}

	if (shape == UVS_VANGER_SHAPE::KILLER)
		return;

	uvsWorld *fromW = Pworld;
	uvsWorld *toW;
	do {
		toW = getWorld(getRW(fromW->gIndex));
	} while (!toW->escTmax);

	int offset;
	uvsOrder *ord;

	offset = buildWay(fromW, toW);

	ord = orderT + offset;
	ord->type = UVS_ORDER::MOVING;
	ord->event = UVS_EVENT::GO_ESCAVE;
	ord->target = UVS_TARGET::ESCAVE;
	ord->Ptarget = (uvsTarget *)(toW->escT[0]);

	if (!toW->escT[0])
		ErrH.Abort("Error");

	status = UVS_VANGER_STATUS::MOVEMENT;
}

#ifdef _ROAD_
#endif

int uvsVanger::makeJump(void) {
	if (shape == UVS_VANGER_SHAPE::GAMER) {
#ifdef _ROAD_
		EffectsOff();

		uvsWorld *aim = Ppassage->Poutput;
		// Quit = 0;
		// Dead = 0;

		//		ErrH.Abort("Limited version. Only one world available...");

		Ppassage = aim->getPassage(Pworld);
		Pworld = aim;

		/*{
			Pworld -> getItemFromCrypt(UVS_CRYPT::DEVICE);
			Pworld -> getItemFromCrypt(UVS_CRYPT::AMMO);
			Pworld -> getItemFromCrypt(UVS_CRYPT::ARMO_LIGHT);
			Pworld -> getItemFromCrypt(UVS_CRYPT::ARMO_HEAVY);
		} else {
			Pworld -> updateCrypt();
		}*/

		Pworld->GamerVisit++;

		if (vangers::legacy::world_table()[aim->gIndex]->escTmax) {
			vangers::legacy::current_cycle() = vangers::legacy::world_table()[aim->gIndex]->escT[0]->Pbunch->currentStage;
			if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
				vangers::legacy::current_world_unable() = 1;
			else
				vangers::legacy::current_world_unable() = 0;
		} else {
			vangers::legacy::current_cycle() = 0;
			vangers::legacy::current_world_unable() = 0;
		}

		if (vangers::legacy::world_table()[aim->gIndex]->escTmax)
			vangers::legacy::cur_location_name() = vangers::legacy::world_table()[aim->gIndex]->escT[0]->name;
		else
			vangers::legacy::cur_location_name() = "";

		ChangeWorld(aim->gIndex);	  // смена мира
		addVanger(this, Ppassage, 1); // человек
		uvsWorldReload(aim->gIndex);

		if (!Pworld->GamerVisit) {
			ShowDominanceMessage(10);
			vangers::legacy::gamer_result().dominance += 10;
			if (vangers::legacy::gamer_result().dominance > 100)
				vangers::legacy::gamer_result().dominance = 100;
		}

#	ifdef STAND_REPORT
		stand < vangers::legacy::con_timer().GetTime();
		stand < "\nTeleport on the World  " < Pworld->name < "  visit " <= Pworld->GamerVisit <
			"\n";
#	endif

#endif
	} else {
		uvsOrder *ord = orderT;
		uvsWorld *aim = Ppassage->Poutput;

		if (aim->gIndex >= MAIN_WORLD_MAX)
			ErrH.Abort("uvsVanger::makeJump - it not real world");

		uvsPassage *pp = aim->getPassage(Pworld);

		if (!vangers::core::CanEnterJumpTarget(pp->locked != 0, aim->locked != 0))
			return 0;
		uvsCheckVangerTabuTask(this, uvsVANGER_ARRIVAL);

		const bool color_world_unable =
			Pmechos->color < 3 &&
			vangers::legacy::world_table()[Pmechos->color]->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE;
		const vangers::core::JumpColorDecision jump_color =
			vangers::core::DecideJumpColor(Pmechos->color, color_world_unable, shape);
		if (jump_color.reassign) {
			Pmechos->color = jump_color.color;
			shape = jump_color.shape;
		}

		Pworld = aim;
		Ppassage = pp;
		pos_x = pp->pos_x;
		pos_y = pp->pos_y;

		if (shape == UVS_VANGER_SHAPE::KILLER)
			go_to_GAMER();

		switch (ord->event) {
		case UVS_EVENT::GO_ESCAVE:
			status = UVS_VANGER_STATUS::MOVEMENT;
			Pescave = (uvsEscave *)(ord->Ptarget);
			break;
		case UVS_EVENT::GO_SPOT:
			status = UVS_VANGER_STATUS::MOVEMENT;
			Pspot = (uvsSpot *)(ord->Ptarget);
			break;
		case UVS_EVENT::GO_PASSAGE:
			status = UVS_VANGER_STATUS::MOVEMENT;
			break;
		case UVS_EVENT::GO_CIRT:
			status = UVS_VANGER_STATUS::MOVEMENT;
			ord->event = UVS_EVENT::GO_CIRT;
			break;
		}
		speed = 3;
		if (vangers::core::JumpRollsSpeed(shape == UVS_VANGER_SHAPE::THIEF))
			speed += RND(V_SPEED_MAX);
	}
	return 1;
}

void uvsVanger::aimHandle(void) {
	uvsOrder *ord = orderT;
	switch (ord->type) {
	case UVS_ORDER::CIRT_GATHERING:
		gatherCirt((uvsDolly *)(ord->Ptarget));
		shiftOrders();
		goHome();
		break;
	}
}

void uvsVanger::gatherCirt(uvsDolly *dolly) {
	uvsItem *pi = GetItem(Pitem, UVS_ITEM_TYPE::CIRTAINER, 1);

	if (!pi)
		return;

	pi->param1 = dolly->getCirt(pos_x, pos_y) | (1 << 31);
	pi->param2 = 1 << (dolly->gIndex);
}

void uvsVanger::gatherCirt(int x, int y, int &p1, int &p2) {
	listElem *pe = DollyTail;

#ifdef STAND_REPORT
	stand < "Gamer gather \n";
#endif
	p1 = p2 = 0;

	while (pe) {
		const vangers::core::CirtGatherResult gathered = vangers::core::ApplyCirtGather(
			p1,
			p2,
			((uvsDolly *)pe)->getCirt(x, y),
			((uvsDolly *)pe)->gIndex,
			vangers::legacy::current_world(),
			((uvsDolly *)pe)->Pworld->gIndex
		);
		p1 = gathered.flags;
		p2 = gathered.mask;
		pe = pe->next;
	} //  end while

	p1 |= 1 << 31;
#ifdef STAND_REPORT
	stand < "Gamer gather end\n";
#endif
}

int uvsVanger::sellCirt(void) {
	int i = 0;
	int have_full = 0;

	int tmp_total_good = 0;
	int tmp_total_bad = 0;

	uvsActInt *pa = vangers::legacy::g_gamer();

	uvsItem *pi;
	uvsBunch *pb = Pescave->Pbunch;

	pi = GetItem(Pitem, UVS_ITEM_TYPE::CIRTAINER, 0);
	vangers::legacy::gamer_result().cirt_bad = -1;
	vangers::legacy::gamer_result().cirt_good = -1;

	std::vector<int> stage_dolly_indices(static_cast<std::size_t>(pb->cycleN));
	for (int stage = 0; stage < pb->cycleN; ++stage) {
		stage_dolly_indices[static_cast<std::size_t>(stage)] = pb->cycleTable[stage].Pdolly->gIndex;
	}
	const int current_dolly_index = pb->cycleTable[pb->currentStage].Pdolly->gIndex;

	while (pi) {
		if (pi->param2) {
			have_full = 1;

			const vangers::core::CirtContainerScore score = vangers::core::ScoreCirtContainer(
				pi->param1,
				pi->param2,
				stage_dolly_indices.data(),
				pb->cycleN,
				current_dolly_index,
				DollyIndex,
				dgAbortStatus != 0
			);

			if (score.accepted) {
				for (i = 0; i < pb->cycleN; i++)
					if (score.cool_index == pb->cycleTable[i].Pdolly->gIndex)
						break;

				if (i < pb->cycleN) {
					const vangers::core::CirtDelivery delivery = vangers::core::ApplyCirtDelivery(
						pb->cycleTable[i].cirtQ,
						pb->cycleTable[i].cirtMAX,
						pb->cycleTable[i].GamerCirt,
						score.strength
					);
					pb->cycleTable[i].cirtQ = delivery.cirt_q;

					if (delivery.end_cycle) {
						uvsCheckKronIventTabuTask(UVS_KRON_EVENT::END_CYCLE, i + 1);
					}

					pb->cycleTable[i].GamerCirt = delivery.gamer_cirt;
				}
				tmp_total_good += score.good;

				uvs_aciChangeOneItem(
					vangers::legacy::item_table()[UVS_ITEM_TYPE::CIRTAINER]->SteelerTypeFull,
					vangers::legacy::item_table()[UVS_ITEM_TYPE::CIRTAINER]->SteelerTypeEmpty,
					pi->pos_x,
					pi->pos_y
				);

				pa = vangers::legacy::g_gamer();
				while (pa && ((pi->pos_x != pa->pos_x) || (pi->pos_y != pa->pos_y))) {
					pa = (uvsActInt *)pa->next;
				}
				if (pa) {
					pa->type = ACI_EMPTY_CIRTAINER;
					pa->param1 = 0;
					pa->param2 = 0;
				}

				pi->param1 = 0;
				pi->param2 = 0;
			} else {
				tmp_total_bad += score.bad;

				if (score.bad > 0)
					uvsCheckKronIventTabuTask(UVS_KRON_EVENT::BAD_CIRT, score.bad);
			}
		}

		pi = GetItem(pi->next, UVS_ITEM_TYPE::CIRTAINER, 0);
	}
#ifdef _ROAD_
	if (have_full) {
		vangers::legacy::gamer_result().cirt_good = tmp_total_good;
		vangers::legacy::gamer_result().cirt_bad = tmp_total_bad;
	}

#	ifdef STAND_REPORT
	stand < "cirt good " <= vangers::legacy::gamer_result().cirt_good < "  cirt bad " <= vangers::legacy::gamer_result().cirt_bad < "\n";
#	endif

#endif
	if (vangers::legacy::gamer_result().cirt_good > 0)
		return vangers::legacy::gamer_result().cirt_good;
	else
		return 0;
}

void uvsVanger::_sellCirt_(void) {
	int have_full = 0;

	int tmp_total_good = 0;
	int tmp_total_bad = 0;

	uvsActInt *pa = vangers::legacy::g_gamer();

	uvsItem *pi;

	if (!Pworld->escTmax)
		return;

	uvsBunch *pb = Pworld->escT[0]->Pbunch;

	pi = GetItem(Pitem, UVS_ITEM_TYPE::CIRTAINER, 0);
	vangers::legacy::gamer_result().cirt_bad = -1;
	vangers::legacy::gamer_result().cirt_good = -1;

	std::vector<int> stage_dolly_indices(static_cast<std::size_t>(pb->cycleN));
	for (int stage = 0; stage < pb->cycleN; ++stage) {
		stage_dolly_indices[static_cast<std::size_t>(stage)] = pb->cycleTable[stage].Pdolly->gIndex;
	}
	const int current_dolly_index = pb->cycleTable[pb->currentStage].Pdolly->gIndex;

	while (pi) {
		if (pi->param2) {
			have_full = 1;

			const vangers::core::CirtContainerScore score = vangers::core::ScoreCirtContainer(
				pi->param1,
				pi->param2,
				stage_dolly_indices.data(),
				pb->cycleN,
				current_dolly_index,
				DollyIndex,
				false
			);

			if (score.accepted) {
				tmp_total_good += score.good;
			} else {
				tmp_total_bad += score.bad;

				//				if (score.bad > 0)
				//					uvsCheckKronIventTabuTask(UVS_KRON_EVENT::BAD_CIRT, score.bad);
			}
		}

		pi = GetItem(pi->next, UVS_ITEM_TYPE::CIRTAINER, 0);
	}
#ifdef _ROAD_
	if (have_full) {
		vangers::legacy::gamer_result().cirt_good = tmp_total_good;
		vangers::legacy::gamer_result().cirt_bad = tmp_total_bad;
	}

#	ifdef STAND_REPORT
	stand < "cirt good " <= vangers::legacy::gamer_result().cirt_good < "  cirt bad " <= vangers::legacy::gamer_result().cirt_bad < "\n";
#	endif

#endif
}

int uvsVanger::checkCycle(int stage) {
	if (!Pworld->escTmax)
		return 0;

	uvsBunch *pb = Pworld->escT[0]->Pbunch;

	return vangers::core::DialogCycleExists(
			   true, pb->cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE
		   )
			   ? 1
			   : 0;
}

// ec - первый символ имени мира; если ec = 0 то проверять текущий мир как
// сейчас
int isCycleExist(int cycle, char ew) {
	if (!ew)
		return vangers::legacy::gamer()->checkCycle(cycle);
	else {
		uvsWorld *pw = (uvsWorld *)WorldTail;

		while (pw && pw->name[0] != ew) {
			pw = (uvsWorld *)pw->next;
		}

		if (!pw)
			ErrH.Abort("isCycleExist :: Incorrect world name");

		if (!pw->escTmax)
			return 0;

		uvsBunch *pb = pw->escT[0]->Pbunch;

		return vangers::core::DialogCycleExists(
				   true, pb->cycleTable[cycle].Pdolly->status == UVS_DOLLY_STATUS::UNABLE
			   )
				   ? 1
				   : 0;
	}
}

int getPreviousCycle(int cycle) {
	uvsBunch *pb = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;

	return vangers::core::PreviousAvailableStage(cycle, pb->cycleN, [pb](int stage) {
		return pb->cycleTable[stage].Pdolly->status == UVS_DOLLY_STATUS::UNABLE;
	});
}

// znfo larva aka dolly
void uvsVanger::checkDolly(void) {
	int i;
	uvsItem *pi;
	pi = GetItem(Pitem, UVS_ITEM_TYPE::CONLARVER, 0);

	vangers::legacy::gamer_result().dolly = 0;
	vangers::legacy::gamer_result().dolly_cycle = -1;
	if (!pi || !pi->param1)
		return;

	vangers::legacy::gamer_result().dolly = UVS_DOLLY_TYPE::ALIEN;
	if (Pworld->escTmax) {
		uvsBunch *pb = Pworld->escT[0]->Pbunch;

		for (i = 0; i < pb->cycleN; i++) {
			if (pb->cycleTable[i].Pdolly->gIndex == pi->param1) {
				vangers::legacy::gamer_result().dolly = UVS_DOLLY_TYPE::OWN;
				vangers::legacy::gamer_result().dolly_cycle = i;
#ifdef STAND_REPORT
				stand < "dolly from cycle  " <= i < "\n";
#endif
				if (Pescave) {
					aciUpdateCurCredits(aciGetCurCredits() + CASH_FOR_DOLLY);
					pi->param1 = 0;
					pi->param2 = 0;

					vangers::legacy::gamer_result().luck += 10;
					ShowLuckMessage(10);
					if (vangers::legacy::gamer_result().luck > 100)
						vangers::legacy::gamer_result().luck = 100;

					SOUND_END_LARVA()
					//					uvs_aciChangeItem(uvsItemTable[UVS_ITEM_TYPE::CONLARVER] ->
					// SteelerTypeFull, uvsItemTable[UVS_ITEM_TYPE::CONLARVER] -> SteelerTypeEmpty);
					uvs_aciKillOneItem(
						vangers::legacy::item_table()[UVS_ITEM_TYPE::CONLARVER]->SteelerTypeFull,
						pi->pos_x,
						pi->pos_y
					);
					pb->cycleTable[i].Pdolly->status = UVS_DOLLY_STATUS::UNABLE;

					pi->delink(Pitem);
					delete pi;

					pb->Quant();
				} //  end if
				break;
			} //  end if
		} //  end for

	} //  end if

#ifdef STAND_REPORT
	stand < "dolly  " <= vangers::legacy::gamer_result().dolly < "\n";
#endif
}

void uvsVanger::_checkDolly_(void) {
	int i;
	uvsItem *pi;
	pi = GetItem(Pitem, UVS_ITEM_TYPE::CONLARVER, 0);

	vangers::legacy::gamer_result().dolly = 0;
	vangers::legacy::gamer_result().dolly_cycle = -1;
	if (!pi || !pi->param1)
		return;

	vangers::legacy::gamer_result().dolly = UVS_DOLLY_TYPE::ALIEN;
	if (Pworld->escTmax) {
		uvsBunch *pb = Pworld->escT[0]->Pbunch;

		for (i = 0; i < pb->cycleN; i++) {
			if (pb->cycleTable[i].Pdolly->gIndex == pi->param1) {
				vangers::legacy::gamer_result().dolly = UVS_DOLLY_TYPE::OWN;
				vangers::legacy::gamer_result().dolly_cycle = i;
#ifdef STAND_REPORT
				stand < "dolly from cycle  " <= i < "\n";
#endif
				break;
			} //  end if
		} //  end for
	} //  end if

#ifdef STAND_REPORT
	stand < "dolly  " <= vangers::legacy::gamer_result().dolly < "\n";
#endif
}

int uvsDolly::getCirt(int x, int y) {
	if (status)
		return 0;

	return vangers::core::DollyCirtStrength(tail_x, tail_y, DOLLY_TAIL_LEN, x, y, gIndex);
}

int uvsVanger::emptyContainer(uvsEscave *pe) {
	uvsItem *pi = (uvsItem *)Pitem;
	int tmp = 0;
	int tmp_p = 0;
	int out = 0;

	if (!pe)
		ErrH.Abort("uvsVanger:: empty container dont have Escave");

	while (!out) {
		out = 1;
		pi = GetItem(Pitem, UVS_ITEM_TYPE::CIRTAINER, 0);
		if (pi) {
			tmp += pe->Pbunch->addCirt(pi);
			((uvsItem *)pi)->delink(Pitem);
			delete (uvsItem *)pi;
			out = 0;
		}
	}
	return tmp;
}

int uvsBunch::addCirt(uvsItem *pi) {
	std::vector<int> cirt_q(static_cast<std::size_t>(cycleN));
	std::vector<int> stage_dolly_indices(static_cast<std::size_t>(cycleN));
	for (int i = 0; i < cycleN; ++i) {
		cirt_q[static_cast<std::size_t>(i)] = cycleTable[i].cirtQ;
		stage_dolly_indices[static_cast<std::size_t>(i)] = cycleTable[i].Pdolly->gIndex;
	}
	const int total = vangers::core::AddCirtToStages(
		pi->param1, pi->param2, stage_dolly_indices.data(), cycleN, cirt_q.data()
	);
	for (int i = 0; i < cycleN; ++i) {
		cycleTable[i].cirtQ = cirt_q[static_cast<std::size_t>(i)];
	}
	return total;
}

void uvsActInt::delink(uvsActInt *&pe) {
	if (pe == ((uvsActInt *)this)) {
		pe = (uvsActInt *)this->next;
	}
	if (prev->next) {
		prev->next = next;
	}
	if (next) {
		next->prev = prev;
	} else if (pe) {
		pe->prev = prev;
	}
	if (pe) {
		pe->prev->next = NULL;
	}
}

void uvsActInt::save(XStream &fout) {
	fout < pos_x;
	fout < pos_y;
	fout < type;
	fout < price;
	fout < sell_price;
	fout < param1;
	fout < param2;
}

void uvsActInt::load(XStream &fout, int what) {
	fout > pos_x;
	fout > pos_y;
	fout > type;
	fout > price;
	fout > sell_price;

	if ((uvsLoadVersion < 3) && what &&
		(vangers::legacy::item_table()[ActInt_to_Item(type)]->type == UVS_ITEM_STATUS::DEVICE)) {
		fout > param2;
		fout > param1;
	} else {
		fout > param1;
		fout > param2;
	}
}

void uvsItem::delink(listElem *&pe) {
	if (pe == ((listElem *)this))
		pe = ((listElem *)this)->next;
	if (prev->next)
		prev->next = next;
	if (next)
		next->prev = prev;
	else if (pe)
		pe->prev = prev;
	if (pe)
		pe->prev->next = NULL;
}

void uvsMechos::delink(listElem *&pe) {
	if (pe == ((listElem *)this))
		pe = ((listElem *)this)->next;
	if (prev->next)
		prev->next = next;
	if (next)
		next->prev = prev;
	else if (pe)
		pe->prev = prev;
	if (pe)
		pe->prev->next = NULL;
}

void FreeList(listElem *&pe) {
	uvsItem *pi = (uvsItem *)pe;

	while (pe) {
		pe = pe->next;
		delete (uvsItem *)pi;
		pi = (uvsItem *)pe;
	}
	pe = NULL;
}

/*void FreeMechosList(uvsMechosList*& pe){
	uvsMechosList* pi = (uvsMechosList*)pe;

	while(pe){
		pe = (uvsMechosList*)pe -> next;
		delete (uvsMechosList*)pi;
		pi = (uvsMechosList*)pe;
	}
	pe = NULL;
} */

void FreeFarmer(uvsElement *&pe) {
	uvsFlyFarmer *pi = (uvsFlyFarmer *)pe;

	if (vangers::legacy::current_world() != 1)
		return;

	while (pe) {
		pi = (uvsFlyFarmer *)pe;
		pe = pe->enext;
		if (pi->type == UVS_OBJECT::FLY_FARMER) {
			vangers::legacy::world_table()[vangers::legacy::current_world()]->remove_target(
				(uvsTarget *)((uvsFlyFarmer *)pi), UVS_TARGET::FLY_FARMER
			);
			//			pi -> delink(pe);
			delete (uvsFlyFarmer *)pi;
		} //  end if
	} // end while

	pe = NULL;
}

void uvsVanger::homeArrival() {
	int tmp;

	uvsCheckVangerTabuTask(this, uvsVANGER_ARRIVAL);

	Pspot = NULL;

	const vangers::core::HomeArrivalPlan home = vangers::core::PlanHomeArrival(shape);

	switch (shape) {
	case UVS_VANGER_SHAPE::TABUTASK:
		tmp = Pescave->bring_game_GOODS(Pitem);
#ifdef STAND_REPORT
		if (tmp) {
			stand < " race finish tabutask\n";
		}
#endif
		if (home.list_update == vangers::core::HomeListUpdate::Always)
			Pescave->Pshop->updateList(Pitem);
		if (home.free_items)
			FreeList(Pitem);
		break;
	case UVS_VANGER_SHAPE::BUNCH_SLAVE:
		tmp = Pescave->bring_game_GOODS(Pitem);
#ifdef STAND_REPORT
		if (tmp) {
			stand < " race finish slave\n";
		}
#endif
		// changeRating( Pescave -> bring_GOODS(Pitem) );
		changeRating(tmp);
		if (home.rating_bonus) {
			changeRating(vangers::core::HomeArrivalBonus(shape, !emptyContainer(Pescave)));
		}
		if (vangers::core::HomeArrivalUpdatesList(shape, RND(2) != 0))
			Pescave->Pshop->updateList(Pitem);
		if (home.free_items)
			FreeList(Pitem);
		break;
	case UVS_VANGER_SHAPE::CARAVAN:
		tmp = Pescave->bring_game_GOODS(Pitem);
#ifdef STAND_REPORT
		if (tmp) {
			stand < " race finish caravan\n";
		}
#endif
		// changeRating( Pescave -> bring_GOODS(Pitem) );
		changeRating(tmp);
		changeRating(vangers::core::HomeArrivalBonus(shape, !emptyContainer(Pescave)));

		if (home.sell_move_roll && vangers::core::HomeArrivalSellsItem(shape, RND(3) == 0)) {
			sell_move_Item(Pescave->Pshop, 0);
		}
		break;
	case UVS_VANGER_SHAPE::RANGER:
		tmp = Pescave->bring_game_GOODS(Pitem);
#ifdef STAND_REPORT
		if (tmp) {
			stand < " race finish ranger\n";
		}
#endif
		// changeRating( Pescave -> bring_GOODS(Pitem) );
		changeRating(tmp);
		changeRating(vangers::core::HomeArrivalBonus(shape, !emptyContainer(Pescave)));
		if (home.list_update == vangers::core::HomeListUpdate::Always)
			Pescave->Pshop->updateList(Pitem);
		if (home.free_items)
			FreeList(Pitem);

		if (home.ranger_outcome) {
			const bool first_zero = RND(2) == 0;
			const bool second_zero = first_zero ? false : RND(2) == 0;
			switch (vangers::core::RangerHomeOutcomeForRolls(first_zero, second_zero)) {
			case vangers::core::RangerHomeOutcome::BunchSlave:
				// становиться рабом
				shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;
				owner = Pworld->escT[0]->Pbunch;
				if (Pmechos)
					Pmechos->color = Pworld->escT[0]->Pbunch->biosNindex;
				break;
			case vangers::core::RangerHomeOutcome::Fatality:
				Event(UVS_EVENT::FATALITY);
				break;
			case vangers::core::RangerHomeOutcome::None:
				break;
			}
		}
		break;
	case UVS_VANGER_SHAPE::THIEF:
		if (!Pescave->arrest(this)) {
			tmp = Pescave->bring_game_GOODS(Pitem);
#ifdef STAND_REPORT
			if (tmp) {
				stand < " race finish thief\n";
			}
#endif
			// changeRating( Pescave -> bring_GOODS(Pitem) );
			changeRating(tmp);
			changeRating(vangers::core::HomeArrivalBonus(shape, !emptyContainer(Pescave)));

			if (home.sell_treasure_roll &&
				vangers::core::HomeArrivalSellsItem(shape, RND(3) == 0)) {
				sell_treasure_Item(Pescave->Pshop);
			}
		}
		break;
	case UVS_VANGER_SHAPE::GAMER:
#ifdef _ROAD_
		status = UVS_VANGER_STATUS::SHOPPING;
		locTimer = LOC_TIME;

		if (!Pescave->GamerVisit) {
			vangers::legacy::gamer_result().dominance = vangers::core::VisitDominance(vangers::legacy::gamer_result().dominance);
			ShowDominanceMessage(2);
		}
		Pescave->GamerVisit++;
#endif
		break;
	}
}

void uvsVanger::sell_treasure_Item(uvsShop *ps) {
	if (ps->locked)
		return;

	uvsItem *pi = GetItem_as_type(Pitem, UVS_ITEM_STATUS::TREASURE);
	if (vangers::core::PlanSellTreasure(false, pi != NULL) ==
		vangers::core::SellTreasureOutcome::Promote) {
		shape = UVS_VANGER_SHAPE::RANGER;
		return;
	}

	((uvsItem *)pi)->delink(Pitem);
	ps->addItem(pi);

	if (!GetItem_as_type(Pitem, UVS_ITEM_STATUS::TREASURE))
		shape = UVS_VANGER_SHAPE::RANGER;
}

void uvsVanger::sell_move_Item(uvsShop *ps, int where) {
	if (ps->locked)
		return;

	const bool has_mech_part = GetItem_as_type(Pitem, UVS_ITEM_STATUS::MECHOS_PART) != NULL;
	const bool has_artifact = GetItem_as_type(Pitem, UVS_ITEM_STATUS::ARTIFACT) != NULL;
	const vangers::core::SellMoveSource source =
		vangers::core::ChooseSellMoveSource(where != 0, has_mech_part, has_artifact);
	if (source == vangers::core::SellMoveSource::None) {
		shape = UVS_VANGER_SHAPE::RANGER;
		return;
	}

	uvsItem *pi = source == vangers::core::SellMoveSource::MechPart
					  ? GetItem_as_type(Pitem, UVS_ITEM_STATUS::MECHOS_PART)
					  : GetItem_as_type(Pitem, UVS_ITEM_STATUS::ARTIFACT);
	if (!pi) {
		shape = UVS_VANGER_SHAPE::RANGER;
		return;
	}

	((uvsItem *)pi)->delink(Pitem);
	ps->addItem(pi);

	pi = GetItem_as_type(Pitem, UVS_ITEM_STATUS::MECHOS_PART);

	if (!pi)
		pi = GetItem_as_type(Pitem, UVS_ITEM_STATUS::ARTIFACT);
	if (!pi)
		shape = UVS_VANGER_SHAPE::RANGER;
}

int uvsEscave::arrest(uvsVanger *pv) {
	uvsItem *escave_item = (uvsItem *)Pitem;
	uvsItem *matching = escave_item ? GetItem(pv->Pitem, escave_item->type, 0) : NULL;
	if (!vangers::core::ArrestSucceeds(escave_item != NULL, matching != NULL)) {
		return 0;
	}

	pv->shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;
	pv->owner = this->Pbunch;

	escave_item->param1 = 0;

	uvsItem *pi = GetItem_as_type(pv->Pitem, UVS_ITEM_STATUS::TREASURE);
	while (pi) {
		listElem *tmp = (listElem *)pv->Pitem;
		pi->delink(tmp);

		if (vangers::core::ArrestTreasureToShop(pi->type, escave_item->type))
			((listElem *)pi)->link(Pshop->Pitem);

		pi = GetItem_as_type(pi->next, UVS_ITEM_STATUS::TREASURE);
	}

	FreeList(pv->Pitem);
	return 1;
}

void uvsVanger::spotArrival() {
	uvsCheckVangerTabuTask(this, uvsVANGER_ARRIVAL);

	Pescave = NULL;

	const vangers::core::SpotArrivalPlan plan =
		vangers::core::PlanSpotArrival(shape, Pspot->GamerVisit == 0);

	switch (plan.action) {
	case vangers::core::SpotArrivalAction::FreeItems:
		FreeList(Pitem);
		break;
	case vangers::core::SpotArrivalAction::BringGoods:
		changeRating(Pspot->bring_game_GOODS(Pitem));

		if (plan.update_list_always || (plan.roll_update_list && RND(2))) {
			Pspot->Pshop->updateList(Pitem);
		}
		if (plan.roll_sell_move && !RND(10)) {
			sell_move_Item(Pspot->Pshop, 1);
		}
		if (plan.roll_sell_treasure && !RND(10)) {
			sell_treasure_Item(Pspot->Pshop);
		}
		if (plan.free_items) {
			FreeList(Pitem);
		}
		break;
	case vangers::core::SpotArrivalAction::Gamer:
#ifdef _ROAD_
		status = UVS_VANGER_STATUS::SHOPPING;
		locTimer = LOC_TIME;

		if (plan.gamer_first_visit) {
			vangers::legacy::gamer_result().dominance += 2;
			ShowDominanceMessage(2);
			if (vangers::legacy::gamer_result().dominance > 100)
				vangers::legacy::gamer_result().dominance = 100;
		}
		Pspot->GamerVisit++;
#endif
		break;
	case vangers::core::SpotArrivalAction::None:
		break;
	}
}

void uvsVanger::changeRating(int val) {
	const bool is_raffa = vangers::legacy::mechos_table()[Pmechos->type]->type == UVS_CAR_TYPE::RAFFA;
	const vangers::core::RatingResult result =
		vangers::core::AdvanceRating(rating, val, is_raffa, shape);
	rating = result.rating;
	shape = result.shape;
}

void uvsVanger::update(int x, int y) {
	pos_x = x;
	pos_y = y;
}

void uvsVanger::shiftOrders(void) {
	if (!vangers::core::CanShiftVangerOrders(shape == UVS_VANGER_SHAPE::GAMER, vangers::legacy::network_on() != 0))
		return;

	uvsOrder *ord = orderT;

	switch (orderT->target) {
	case UVS_TARGET::NONE:
		ErrH.Abort("uvsVanger::shift order none");
		break;
	case UVS_TARGET::ESCAVE:
		Pescave = (uvsEscave *)(orderT->Ptarget);
		break;
	case UVS_TARGET::SPOT:
		Pspot = (uvsSpot *)(orderT->Ptarget);
		break;
	case UVS_TARGET::PASSAGE:
		Ppassage = (uvsPassage *)(orderT->Ptarget);
		break;
	case UVS_TARGET::VANGER:
		break;
	case UVS_TARGET::ITEM:
		break;
	} //  end swith

	for (int i = 1; i < ORDER_V_MAX; i++) {
		;
		orderT[i - 1].type = orderT[i].type;
		orderT[i - 1].event = orderT[i].event;
		orderT[i - 1].target = orderT[i].target;
		orderT[i - 1].Ptarget = orderT[i].Ptarget;
	}

	ord = orderT + ORDER_V_MAX - 1;
	ord->type = UVS_ORDER::NONE;
	ord->target = UVS_TARGET::NONE;
	ord->Ptarget = NULL;
}

void uvsVanger::emuQuant(void) {
#ifdef _ROAD_
	if ((vangers::legacy::current_world() == Pworld->gIndex) && vangers::legacy::kron_active())
		return;
#endif

	const bool emu_shape = shape == UVS_VANGER_SHAPE::TABUTASK ||
						   shape == UVS_VANGER_SHAPE::BUNCH_SLAVE ||
						   shape == UVS_VANGER_SHAPE::RANGER || shape == UVS_VANGER_SHAPE::THIEF ||
						   shape == UVS_VANGER_SHAPE::CARAVAN || shape == UVS_VANGER_SHAPE::KILLER;
	const bool active_status =
		status == UVS_VANGER_STATUS::MOVEMENT || status == UVS_VANGER_STATUS::FREE_MOVEMENT ||
		status == UVS_VANGER_STATUS::RACE || status == UVS_VANGER_STATUS::RACE_HUNTER ||
		status == UVS_VANGER_STATUS::GATHERING || status == UVS_VANGER_STATUS::WAIT_GAMER;
	const bool free_movement = status == UVS_VANGER_STATUS::FREE_MOVEMENT;
	const bool roll_nonzero = free_movement ? (RND(3) != 0) : false;

	if (vangers::core::PlanEmuQuant(emu_shape, active_status, free_movement, roll_nonzero) ==
		vangers::core::EmuQuantAction::Step) {
		emuStep();
		emuCheck();
	}
}

void uvsVanger::KillStatic(void) {
	if (shape == UVS_VANGER_SHAPE::GAMER_SLAVE)
		return;

	const vangers::core::KillStaticResult result = vangers::core::ApplyKillStatic(
		vangers::legacy::gamer_result().dominance, vangers::legacy::mechos_table()[Pmechos->type]->gamer_kill
	);
	vangers::legacy::gamer_result().dominance = result.dominance;
	ShowDominanceMessage(result.delta);
	vangers::legacy::mechos_table()[Pmechos->type]->gamer_kill = result.gamer_kill;
}

void uvsVanger::destroy(int how) {
	int i;
	if (shape == UVS_VANGER_SHAPE::GAMER) {
#ifdef _ROAD_
		vangers::legacy::game_quant_return_value() = RTO_LOADING3_ID;
		vangers::legacy::dead() = 1;
		return;
#endif
	}

	type = UVS_OBJECT::VANGER; // common uvsElement type

	if (vangers::core::DestroyCountsAsKill(how))
		uvsCheckVangerTabuTask(this, uvsVANGER_KILLED);
	else
		uvsCheckVangerTabuTask(this, uvsVANGER_FAILED);

	const vangers::core::VangerRespawnPlan respawn =
		vangers::core::PlanVangerRespawn(BIOS_MAX, V_SPEED_MAX);
	rating = respawn.rating;
	status = UVS_VANGER_STATUS::ESCAVE_SLEEPING; // состояние движения
	shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;		 // принадлежность "души"

	const int respawn_roll = RND(3);
	Pworld = vangers::legacy::world_table()[vangers::core::ChooseRespawnWorld(
		respawn_roll,
		vangers::legacy::world_table()[0]->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE,
		vangers::legacy::world_table()[1]->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE,
		vangers::legacy::world_table()[2]->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE
	)];

	Pescave = Pworld->escT[0];
	Pmechos->color = Pescave->Pbunch->biosNindex;
	Pescave->Pshop->addMechos(Pmechos);
	Pmechos = NULL;
	owner = Pescave->Pbunch;
	Pspot = NULL;
	Ppassage = NULL;
	FreeList(Pitem);
	Pitem = NULL;

	pos_x = Pescave->pos_x;
	pos_y = Pescave->pos_y;

	biosNindex = RND(respawn.bios_max); // bios случайный
	// orderT = new uvsOrder[ORDER_V_MAX];
	for (i = 0; i < ORDER_V_MAX; i++) {
		orderT[i].type = UVS_ORDER::NONE;
		orderT[i].target = UVS_TARGET::NONE;
		orderT[i].Ptarget = NULL;
	}
	speed = respawn.speed_base + RND(respawn.speed_range);
	locTimer = 0;

	// eunlink(ETail);
	// delink(deleteETail);
}

void uvsVanger::emuStep(void) {
	uvsOrder *ord = orderT;

	if (!speed)
		ErrH.Abort("emuStep dont have speed");

	const vangers::core::EmuPosition position = vangers::core::AdvanceEmuStep(
		pos_x, pos_y, ord->Ptarget->pos_x, ord->Ptarget->pos_y, speed, [](int n) { return RND(n); }
	);
	pos_x = position.x;
	pos_y = position.y;
}

void uvsVanger::go_to_GAMER(void) {
	shape = UVS_VANGER_SHAPE::KILLER;

	uvsWorld *toW = vangers::legacy::gamer()->Pworld;
	const vangers::core::KillerApproach approach =
		vangers::core::DecideKillerApproach(Pworld == toW, toW->gIndex < MAIN_WORLD_MAX);

	if (approach == vangers::core::KillerApproach::SameWorld) {
		uvsOrder *ord;
		ord = orderT;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_KILL;
		ord->target = UVS_TARGET::VANGER;
		ord->Ptarget = (uvsTarget *)(vangers::legacy::gamer());
		status = UVS_VANGER_STATUS::MOVEMENT;
	} else if (approach == vangers::core::KillerApproach::Route) {
		uvsWorld *fromW = Pworld;
		int offset;
		uvsOrder *ord;

		offset = buildWay(fromW, toW);

		ord = orderT + offset;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_KILL;
		ord->target = UVS_TARGET::VANGER;
		ord->Ptarget = (uvsTarget *)(vangers::legacy::gamer());
		status = UVS_VANGER_STATUS::MOVEMENT;
	} else {
		uvsOrder *ord = orderT;
		ord->type = UVS_ORDER::MOVING;
		ord->event = UVS_EVENT::GO_KILL;
		ord->target = UVS_TARGET::VANGER;
		ord->Ptarget = (uvsTarget *)(vangers::legacy::gamer());
		status = UVS_VANGER_STATUS::WAIT_GAMER;
	}
}

static vangers::core::EmuOrderEvent MapEmuEvent(int event) {
	using vangers::core::EmuOrderEvent;
	switch (event) {
	case UVS_EVENT::GO_SPOT:
		return EmuOrderEvent::GoSpot;
	case UVS_EVENT::GO_ESCAVE:
		return EmuOrderEvent::GoEscave;
	case UVS_EVENT::GO_PASSAGE:
		return EmuOrderEvent::GoPassage;
	case UVS_EVENT::GO_CORN:
		return EmuOrderEvent::GoCorn;
	case UVS_EVENT::GO_KILL:
		return EmuOrderEvent::GoKill;
	case UVS_EVENT::GO_CIRT:
		return EmuOrderEvent::GoCirt;
	}
	return EmuOrderEvent::Other;
}

void uvsVanger::emuCheck(void) {
	uvsOrder *ord = orderT;

	if (shape == UVS_VANGER_SHAPE::KILLER) {
		go_to_GAMER();
	}

	const vangers::core::EmuArrival arrival = vangers::core::CheckEmuArrival(
		pos_x,
		pos_y,
		ord->Ptarget->pos_x,
		ord->Ptarget->pos_y,
		MapEmuEvent(ord->event),
		V_SPEED_MAX,
		V_CIRT_R
	);
	pos_x = arrival.x;
	pos_y = arrival.y;

	switch (arrival.kind) {
	case vangers::core::EmuArrivalKind::None:
		break;
	case vangers::core::EmuArrivalKind::CirtAim:
		Event(UVS_EVENT::AIM_ARRIVAL);
		break;
	case vangers::core::EmuArrivalKind::Spot:
		Pspot = (uvsSpot *)(orderT->Ptarget);
		Event(UVS_EVENT::SPOT_ARRIVAL);
		break;
	case vangers::core::EmuArrivalKind::Escave:
		Pescave = (uvsEscave *)(orderT->Ptarget);
		Event(UVS_EVENT::ESCAVE_ARRIVAL);
		break;
	case vangers::core::EmuArrivalKind::Passage:
		Event(UVS_EVENT::PASSAGE_ARRIVAL);
		break;
	case vangers::core::EmuArrivalKind::Corn:
	case vangers::core::EmuArrivalKind::Kill:
		break;
	case vangers::core::EmuArrivalKind::Invalid:
		ErrH.Abort("emuCheck arrival to never.");
		break;
	}
}

int lastMechos;
#ifndef _ROAD_
#endif

void uvsVanger::start_race(void) {
	if (!Pworld->escTmax)
		return;

	uvsBunch *pb = Pworld->escT[0]->Pbunch;
	uvsCultGame *pg = pb->cycleTable[pb->currentStage].Pgame;
	if (!pg)
		return;

	const vangers::core::StartRacePlan plan = vangers::core::PlanStartRace(
		pg->GameType == UVS_GAME_TYPE::RACE,
		pg->start != 0,
		vangers::legacy::gamer_result().get_weezyk != 0,
		pg->GoodsTypeBeg == UVS_ITEM_TYPE::WEEZYK
	);
	if (plan.set_goods_one)
		pg->GoodsBegCount = 1;
	if (plan.set_start)
		pg->start = 1;
}

void uvsVanger::prepare_diagen_statistic(void) {
	int nymbos;
	int phlegma;
	int heroin;
	int shrub;
	int poponka;
	int toxick;

	uvsPassagerFromStatistic();

	// GamerResult.get_weezyk = 0;
	vangers::legacy::gamer_result().mechos_type = vangers::legacy::mechos_table()[Pmechos->type]->type;

	vangers::legacy::gamer_result().eleech = ItemCount(Pitem, UVS_ITEM_TYPE::ELEECH);

	nymbos = vangers::legacy::gamer_result().nymbos;
	phlegma = vangers::legacy::gamer_result().phlegma;
	heroin = vangers::legacy::gamer_result().heroin;
	shrub = vangers::legacy::gamer_result().shrub;
	poponka = vangers::legacy::gamer_result().poponka;
	toxick = vangers::legacy::gamer_result().toxick;

	vangers::legacy::gamer_result().eleepod = ItemCount(Pitem, UVS_ITEM_TYPE::ELEEPOD);
	vangers::legacy::gamer_result().beeboorat = ItemCount(Pitem, UVS_ITEM_TYPE::BEEBOORAT);
	vangers::legacy::gamer_result().zeex = ItemCount(Pitem, UVS_ITEM_TYPE::ZEEX);

	vangers::legacy::gamer_result().nymbos = ItemCount(Pitem, UVS_ITEM_TYPE::NYMBOS);
	vangers::legacy::gamer_result().phlegma = ItemCount(Pitem, UVS_ITEM_TYPE::PHLEGMA);
	vangers::legacy::gamer_result().heroin = ItemCount(Pitem, UVS_ITEM_TYPE::HEROIN);
	vangers::legacy::gamer_result().shrub = ItemCount(Pitem, UVS_ITEM_TYPE::SHRUB);
	vangers::legacy::gamer_result().poponka = ItemCount(Pitem, UVS_ITEM_TYPE::POPONKA);
	vangers::legacy::gamer_result().toxick = ItemCount(Pitem, UVS_ITEM_TYPE::TOXICK);

	vangers::legacy::gamer_result().unik_poponka = uvsPoponkaIDON(Pitem);

	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA) {
		const auto apply_sneak = [](int current, int previous) {
			const vangers::core::SneakLoss result = vangers::core::ApplySneakLoss(
				vangers::legacy::my_player_body().MechosomaStat.SneakCount,
				vangers::legacy::my_player_body().MechosomaStat.LostCount,
				current,
				previous
			);
			vangers::legacy::my_player_body().MechosomaStat.SneakCount = result.sneak;
			vangers::legacy::my_player_body().MechosomaStat.LostCount = result.lost;
		};
		apply_sneak(vangers::legacy::gamer_result().nymbos, nymbos);
		apply_sneak(vangers::legacy::gamer_result().phlegma, phlegma);
		apply_sneak(vangers::legacy::gamer_result().heroin, heroin);
		apply_sneak(vangers::legacy::gamer_result().shrub, shrub);
		apply_sneak(vangers::legacy::gamer_result().poponka, poponka);
		apply_sneak(vangers::legacy::gamer_result().toxick, toxick);

		NetStatisticUpdate(NET_STATISTICS_CHECKPOINT);
		send_player_body(vangers::legacy::my_player_body());
	}

	vangers::legacy::gamer_result().pipetka = ItemCount(Pitem, UVS_ITEM_TYPE::PIPETKA, 1);
	vangers::legacy::gamer_result().kernoboo = ItemCount(Pitem, UVS_ITEM_TYPE::KERNOBOO, 1);
	vangers::legacy::gamer_result().weezyk = ItemCount(Pitem, UVS_ITEM_TYPE::WEEZYK);
	vangers::legacy::gamer_result().rubbox = ItemCount(Pitem, UVS_ITEM_TYPE::RUBBOX);

	vangers::legacy::gamer_result().dead_eleech_now = ItemCount(Pitem, UVS_ITEM_TYPE::DEAD_ELEECH);

	vangers::legacy::gamer_result().boot_sector = ItemCount(Pitem, UVS_ITEM_TYPE::SECTOR);
	vangers::legacy::gamer_result().peelot = ItemCount(Pitem, UVS_ITEM_TYPE::PEELOT);
	vangers::legacy::gamer_result().spummy = ItemCount(Pitem, UVS_ITEM_TYPE::SPUMMY);
	vangers::legacy::gamer_result().fun83 = ItemCount(Pitem, UVS_ITEM_TYPE::FUNCTION83);

	vangers::legacy::gamer_result().mechanic_messiah = ItemCount(Pitem, UVS_ITEM_TYPE::MECHANIC_MESSIAH);
	vangers::legacy::gamer_result().protractor = ItemCount(Pitem, UVS_ITEM_TYPE::PROTRACTOR);
	vangers::legacy::gamer_result().leepuringa = ItemCount(Pitem, UVS_ITEM_TYPE::LEEPURINGA);
	vangers::legacy::gamer_result().palochka = ItemCount(Pitem, UVS_ITEM_TYPE::PALOCHKA);
	vangers::legacy::gamer_result().pipka = ItemCount(Pitem, UVS_ITEM_TYPE::PIPKA);
	vangers::legacy::gamer_result().nobool = ItemCount(Pitem, UVS_ITEM_TYPE::NOBOOL);
	vangers::legacy::gamer_result().boorawchick = ItemCount(Pitem, UVS_ITEM_TYPE::BOORAWCHICK);
	vangers::legacy::gamer_result().pereponka = ItemCount(Pitem, UVS_ITEM_TYPE::PEREPONKA);
	vangers::legacy::gamer_result().zeefick = ItemCount(Pitem, UVS_ITEM_TYPE::ZEEFICK);

	vangers::legacy::gamer_result().thief_leepuringa = uvsReturnTreasureStatus(UVS_ITEM_TYPE::LEEPURINGA);
	vangers::legacy::gamer_result().thief_palochka = uvsReturnTreasureStatus(UVS_ITEM_TYPE::PALOCHKA);
	vangers::legacy::gamer_result().thief_pipka = uvsReturnTreasureStatus(UVS_ITEM_TYPE::PIPKA);
	vangers::legacy::gamer_result().thief_nobool = uvsReturnTreasureStatus(UVS_ITEM_TYPE::NOBOOL);
	vangers::legacy::gamer_result().thief_boorawchick = uvsReturnTreasureStatus(UVS_ITEM_TYPE::BOORAWCHICK);
	vangers::legacy::gamer_result().thief_pereponka = uvsReturnTreasureStatus(UVS_ITEM_TYPE::PEREPONKA);
	vangers::legacy::gamer_result().thief_zeefick = uvsReturnTreasureStatus(UVS_ITEM_TYPE::ZEEFICK);

#ifdef STAND_REPORT
	stand < "statistic:lucl " <= (vangers::legacy::gamer_result().luck + vangers::legacy::gamer_result().add_luck) < " dominionce " <=
		(vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance) < "\n";
	stand < "statistic: nimbos " <= vangers::legacy::gamer_result().nymbos_total < " phlegma " <=
		vangers::legacy::gamer_result().phlegma_total < "\n";
	stand < "statistic: heroin " <= vangers::legacy::gamer_result().heroin_total < " shrub " <=
		vangers::legacy::gamer_result().shrub_total < "\n";
	stand < "statistic: poponka " <= vangers::legacy::gamer_result().poponka_total < " toxick " <=
		vangers::legacy::gamer_result().toxick_total < " dead eleech " <= vangers::legacy::gamer_result().dead_eleech_now < " mechos " <=
		vangers::legacy::gamer_result().mechos_variant < "  \n";
#endif

	_checkDolly_();
	_sellCirt_();
}

void uvsVanger::prepare_shop(int how) {
	vangers::legacy::gamer_wait_game() = 0;
	uvsCurrentWorldUnableBefore = vangers::legacy::current_world_unable();
	uvsTownName = NULL;

	EffectsOff();

	if (Pescave) {
		vangers::legacy::cur_location_name() = Pescave->name;
		vangers::legacy::bunch_number() = Pescave->Pbunch->biosNindex;
	} else
		vangers::legacy::cur_location_name() = Pspot->name;

	uvsGoodsON =
		vangers::core::ShouldRefreshShopGoods(!strcmp(uvsLastEscaveName, vangers::legacy::cur_location_name())) ? 1
																							   : 0;

	uvsLastEscaveName = vangers::legacy::cur_location_name();

	if (!how)
		return;

	vangers::legacy::g_gamer_mechos() = vangers::legacy::g_gamer() = vangers::legacy::g_mechos() = vangers::legacy::g_item() = NULL;
	lastMechos = Pmechos->type;

	prepare_diagen_statistic();

	dgD->checkSession(vangers::legacy::cur_location_name()); // rname - имя эскейва

	if (!dgAbortStatus)
		checkDolly();

	if (Pescave) {
#ifdef _ROAD_
		Pescave->Pshop->locked = 1;
		Pescave->add_goods_to_shop();
		Pescave->Pshop->prepare_list_for_ActInt(vangers::legacy::g_mechos(), vangers::legacy::g_item(), 1);

		uvsItem *pi = GetItem(Pitem, ((uvsItem *)Pescave->Pitem)->type, 0);

		if (pi && (Pescave->Pbunch->status != UVS_BUNCH_STATUS::UNABLE)) {
			if (vangers::core::TreasureDeliveryRewarded(((uvsItem *)Pescave->Pitem)->param1)) {
				aciUpdateCurCredits(
					aciGetCurCredits() +
					Pescave->Pshop->Price[((uvsItem *)Pescave->Pitem)->type + vangers::legacy::max_item_type()]
				);

				ShowDominanceMessage(5);
				vangers::legacy::gamer_result().dominance =
					vangers::core::DeliveryDominanceBonus(vangers::legacy::gamer_result().dominance);
			}

			uvs_aciKillItem(uvsSetItemType(pi->type, 0, -1));
			pi->delink(Pitem);
			delete pi;

			((uvsItem *)Pescave->Pitem)->param1 = vangers::core::TreasureNone;
		}
//			GamerResult.beeb = aciCurCredits;
#endif
		prepare_list_for_ActInt(vangers::legacy::g_gamer(), vangers::legacy::g_gamer_mechos(), Pescave->Pshop, 1);
#ifdef STAND_REPORT
		stand < vangers::legacy::con_timer().GetTime() < " GAMER arrival to " < vangers::legacy::cur_location_name() < " -> " <=
			Pescave->GamerVisit < " \n";
#endif
	} else {
#ifdef _ROAD_
//			GamerResult.beeb = aciCurCredits;
#endif
		if (Pspot->Pshop) {
			Pspot->Pshop->locked = 1;
			Pspot->add_goods_to_shop();
			Pspot->Pshop->prepare_list_for_ActInt(vangers::legacy::g_mechos(), vangers::legacy::g_item(), 0);

			uvsItem *pi = GetItem(Pitem, ((uvsItem *)Pspot->Pitem)->type, 0);

			if ((Pworld->escT[0]->Pbunch->status != UVS_BUNCH_STATUS::UNABLE) &&
				vangers::core::SpotTreasureDeliverable(
					pi != nullptr,
					pi != nullptr && pi->type == UVS_ITEM_TYPE::NOBOOL,
					pi != nullptr && pi->type == UVS_ITEM_TYPE::PIPKA
				)) {
				if (vangers::core::TreasureDeliveryRewarded(((uvsItem *)Pspot->Pitem)->param1)) {
					aciUpdateCurCredits(
						aciGetCurCredits() +
						Pspot->Pshop->Price[((uvsItem *)Pspot->Pitem)->type + vangers::legacy::max_item_type()]
					);

					ShowDominanceMessage(5);
					vangers::legacy::gamer_result().dominance =
						vangers::core::DeliveryDominanceBonus(vangers::legacy::gamer_result().dominance);
				}

				uvs_aciKillItem(uvsSetItemType(pi->type, 0, -1));
				pi->delink(Pitem);
				delete pi;

				((uvsItem *)Pspot->Pitem)->param1 = vangers::core::TreasureNone;
			}
		}
		prepare_list_for_ActInt(vangers::legacy::g_gamer(), vangers::legacy::g_gamer_mechos(), Pspot->Pshop, 0);
#ifdef STAND_REPORT
		stand < vangers::legacy::con_timer().GetTime() < " GAMER arrival to " < vangers::legacy::cur_location_name() < " -> " <=
			Pspot->GamerVisit < " \n";
#endif
	}

	if (thief_on_world()) {
		if (vangers::legacy::gamer_result().theif_on_world)
			vangers::legacy::gamer_result().theif = 0;
		else {
			vangers::legacy::gamer_result().theif = 1;
			vangers::legacy::gamer_result().theif_on_world = 1;
		}
	} else {
		vangers::legacy::gamer_result().theif_on_world = 0;
	}

#ifdef STAND_REPORT
	if (vangers::legacy::gamer_result().theif_on_world)
		stand < "thief on the world\n";
#endif
}

int uvsVanger::CirtDelivery(void) {
	int Total = 0;
	uvsBunch *pb = Pworld->escT[0]->Pbunch;

	for (int i = 0; i < pb->cycleN; i++)
		Total += pb->cycleTable[i].GamerCirt;

	return Total;
}

void uvsChangeCycle(void) {
	uvsBunch *pb = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;
	int i = pb->currentStage;

	pb->cycleTable[i].cirtQ += pb->cycleTable[i].cirtMAX;
}

int uvsVanger::GoodTabuTask(void) {
	if (Pescave)
		return Pescave->TabuTaskGood;
	else
		return Pspot->TabuTaskGood;
}

int uvsVanger::newGoodTabuTask(void) {
	if (Pescave)
		return (Pescave->TabuTaskGood - Pescave->lastTabuTaskGood);
	else
		return (Pspot->TabuTaskGood - Pspot->lastTabuTaskGood);
}

int uvsVanger::GoodWorldTabuTask(void) {
	int good = 0;
	int i;

	for (i = 0; i < Pworld->escTmax; i++) {
		good += Pworld->escT[i]->TabuTaskGood;
	}

	for (i = 0; i < Pworld->sptTmax; i++) {
		good += Pworld->sptT[i]->TabuTaskGood;
	}

	return good;
}

void uvsVanger::get_shop(int how) {
	int count;
	int UnicumON = 0;
	listElem *pt;
	uvsItem *pi = NULL;

	if (Pescave) {
		Pescave->Pshop->get_list_from_ActInt(vangers::legacy::g_mechos(), vangers::legacy::g_item());
		Pescave->Pshop->locked = 0;
		pt = Pescave->Pgood;

		Pescave->lastTabuTaskGood = Pescave->TabuTaskGood;

		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MUSTODONT) {
			UnicumON = Pescave->Pshop->FindMechos(vangers::legacy::unikume_mechos());
		}

		pi = GetItem(Pescave->Pshop->Pitem, ((uvsItem *)Pescave->Pitem)->type, 0);
		if (pi) {
			pi->delink(Pescave->Pshop->Pitem);
			delete pi;

			((uvsItem *)Pescave->Pitem)->param1 = 0;
		}

		pi = GetItem(Pescave->Pshop->Pitem, UVS_ITEM_TYPE::BOORAWCHICK, 0);
		if (pi) {
			pi->delink(Pescave->Pshop->Pitem);
#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime() < "BOORAWCHICK go home\n";
#endif
			delete pi;

			((uvsItem *)vangers::legacy::world_table()[1]->escT[0]->Pitem)->param1 = uvsTreasureInWait;
		}

	} else if (Pspot->Pshop) {
		Pspot->Pshop->get_list_from_ActInt(vangers::legacy::g_mechos(), vangers::legacy::g_item());
		Pspot->Pshop->locked = 0;
		pt = Pspot->Pgood;

		Pspot->lastTabuTaskGood = Pspot->TabuTaskGood;

		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MUSTODONT) {
			UnicumON = Pspot->Pshop->FindMechos(vangers::legacy::unikume_mechos());
		}

		pi = GetItem(Pspot->Pshop->Pitem, ((uvsItem *)Pspot->Pitem)->type, 0);
		if (pi) {
			pi->delink(Pspot->Pshop->Pitem);
			delete pi;

			((uvsItem *)Pspot->Pitem)->param1 = 0;
		}

		pi = GetItem(Pspot->Pshop->Pitem, UVS_ITEM_TYPE::BOORAWCHICK, 0);
		if (pi) {
			pi->delink(Pspot->Pshop->Pitem);
			delete pi;
#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime() < "BOORAWCHICK go home\n";
#endif
			((uvsItem *)vangers::legacy::world_table()[1]->escT[0]->Pitem)->param1 = uvsTreasureInWait;
		}
	}

	get_list_from_ActInt(vangers::legacy::g_gamer(), vangers::legacy::g_gamer_mechos());

	count = vangers::legacy::gamer_result().nymbos - ItemCount(Pitem, UVS_ITEM_TYPE::NYMBOS);
	vangers::legacy::gamer_result().nymbos = ItemCount(Pitem, UVS_ITEM_TYPE::NYMBOS);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
		strcmp(Pescave->name, "Podish") == 0) {
		vangers::legacy::gamer_result().nymbos_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().nymbos_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::NYMBOS) {
				vangers::legacy::gamer_result().nymbos_total += count;
				vangers::legacy::gamer_result().nymbos_bonus = vangers::core::NextGoodsBonus(
					vangers::legacy::gamer_result().nymbos_total, vangers::legacy::gamer_result().nymbos_bonus
				);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while

		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
			strcmp(Pspot->name, "Incubator") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount1 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	count = vangers::legacy::gamer_result().phlegma - ItemCount(Pitem, UVS_ITEM_TYPE::PHLEGMA);
	vangers::legacy::gamer_result().phlegma = ItemCount(Pitem, UVS_ITEM_TYPE::PHLEGMA);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
		strcmp(Pspot->name, "Incubator") == 0) {
		vangers::legacy::gamer_result().phlegma_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().phlegma_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::PHLEGMA) {
				vangers::legacy::gamer_result().phlegma_total += count;
				vangers::legacy::gamer_result().phlegma_bonus = vangers::core::NextGoodsBonus(
					vangers::legacy::gamer_result().phlegma_total, vangers::legacy::gamer_result().phlegma_bonus
				);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while
		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
			strcmp(Pescave->name, "Podish") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount2 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	count = vangers::legacy::gamer_result().heroin - ItemCount(Pitem, UVS_ITEM_TYPE::HEROIN);
	vangers::legacy::gamer_result().heroin = ItemCount(Pitem, UVS_ITEM_TYPE::HEROIN);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
		strcmp(Pescave->name, "VigBoo") == 0) {
		vangers::legacy::gamer_result().heroin_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().heroin_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::HEROIN) {
				vangers::legacy::gamer_result().heroin_total += count;
				vangers::legacy::gamer_result().heroin_bonus = vangers::core::NextGoodsBonus(
					vangers::legacy::gamer_result().heroin_total, vangers::legacy::gamer_result().heroin_bonus
				);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while
		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
			strcmp(Pspot->name, "Lampasso") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount1 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	count = vangers::legacy::gamer_result().shrub - ItemCount(Pitem, UVS_ITEM_TYPE::SHRUB);
	vangers::legacy::gamer_result().shrub = ItemCount(Pitem, UVS_ITEM_TYPE::SHRUB);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
		strcmp(Pescave->name, "VigBoo") == 0) {
		vangers::legacy::gamer_result().shrub_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().shrub_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::SHRUB) {
				vangers::legacy::gamer_result().shrub_total += count;
				vangers::legacy::gamer_result().shrub_bonus =
					vangers::core::NextGoodsBonus(vangers::legacy::gamer_result().shrub_total, vangers::legacy::gamer_result().shrub_bonus);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while
		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
			strcmp(Pspot->name, "Ogorod") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount2 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	count = vangers::legacy::gamer_result().poponka - ItemCount(Pitem, UVS_ITEM_TYPE::POPONKA);
	vangers::legacy::gamer_result().poponka = ItemCount(Pitem, UVS_ITEM_TYPE::POPONKA);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
		strcmp(Pescave->name, "ZeePa") == 0) {
		vangers::legacy::gamer_result().poponka_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().poponka_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::POPONKA) {
				vangers::legacy::gamer_result().poponka_total += count;
				vangers::legacy::gamer_result().poponka_bonus = vangers::core::NextGoodsBonus(
					vangers::legacy::gamer_result().poponka_total, vangers::legacy::gamer_result().poponka_bonus
				);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while
		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
			strcmp(Pspot->name, "B-Zone") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount1 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	count = vangers::legacy::gamer_result().toxick - ItemCount(Pitem, UVS_ITEM_TYPE::TOXICK);
	vangers::legacy::gamer_result().toxick = ItemCount(Pitem, UVS_ITEM_TYPE::TOXICK);
	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pspot &&
		strcmp(Pspot->name, "B-Zone") == 0) {
		vangers::legacy::gamer_result().toxick_buy =
			vangers::core::ClampBuyCounter(vangers::legacy::gamer_result().toxick_buy, count, vangers::legacy::quantity());
	}
	if (count > 0) {
		uvsTradeItem *pl = (uvsTradeItem *)pt;
		while (pl) {
			if (pl->type == UVS_ITEM_TYPE::TOXICK) {
				vangers::legacy::gamer_result().toxick_total += count;
				vangers::legacy::gamer_result().toxick_bonus = vangers::core::NextGoodsBonus(
					vangers::legacy::gamer_result().toxick_total, vangers::legacy::gamer_result().toxick_bonus
				);
				break;
			}
			pl = (uvsTradeItem *)pl->next;
		} //  end while
		if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA && Pescave &&
			strcmp(Pescave->name, "ZeePa") == 0) {
			vangers::legacy::my_player_body().MechosomaStat.ItemCount2 += count;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MECHOSOMA) {
		if (vangers::legacy::my_player_body().MechosomaStat.ItemCount2 >= vangers::legacy::my_server_data().Mechosoma.ProductQuantity2 &&
			vangers::legacy::my_player_body().MechosomaStat.ItemCount1 >= vangers::legacy::my_server_data().Mechosoma.ProductQuantity1) {
			time_t _t_;
			time(&_t_);

			vangers::legacy::my_player_body().MechosomaStat.MaxTransitTime = _t_ - uvsFirstTime;
			vangers::legacy::game_over_id() = GAME_OVER_NETWORK;
			vangers::legacy::game_quant_return_value() = RTO_LOADING3_ID;
			send_player_body(vangers::legacy::my_player_body());
		}
	}

	if (vangers::legacy::network_on() && vangers::legacy::my_server_data().GameType == MUSTODONT) {
		if (UnicumON && !vangers::legacy::my_player_body().MustodontStat.BodyTime) {
			time_t _t_;
			time(&_t_);
			vangers::legacy::my_player_body().MustodontStat.BodyTime = _t_ - uvsFirstTime;
		}

		if (vangers::legacy::mechos_table()[vangers::legacy::unikume_mechos()]->constractor &&
			!vangers::legacy::my_player_body().MustodontStat.PartTime1) {
			time_t _t_;
			time(&_t_);
			vangers::legacy::my_player_body().MustodontStat.PartTime1 = _t_ - uvsFirstTime;
		}

		if ((vangers::legacy::mechos_table()[vangers::legacy::unikume_mechos()]->constractor == 3) &&
			!vangers::legacy::my_player_body().MustodontStat.PartTime2) {
			time_t _t_;
			time(&_t_);
			vangers::legacy::my_player_body().MustodontStat.PartTime2 = _t_ - uvsFirstTime;
			vangers::legacy::my_player_body().MustodontStat.MakeTime = _t_ - uvsFirstTime;
		}
	}

	if (!vangers::legacy::gamer_result().leepuringa) {
		vangers::legacy::gamer_result().leepuringa = ItemCount(Pitem, UVS_ITEM_TYPE::LEEPURINGA);

		if (vangers::legacy::gamer_result().leepuringa) {
			vangers::legacy::gamer_result().add_luck += 50;
			ShowLuckMessage(50);
		}
	} else {
		vangers::legacy::gamer_result().leepuringa = ItemCount(Pitem, UVS_ITEM_TYPE::LEEPURINGA);

		if (!vangers::legacy::gamer_result().leepuringa) {
			vangers::legacy::gamer_result().add_luck -= 50;
			ShowLuckMessage(-50);
		}
	}

	if (!vangers::legacy::gamer_result().mechanic_messiah) {
		vangers::legacy::gamer_result().mechanic_messiah = ItemCount(Pitem, UVS_ITEM_TYPE::MECHANIC_MESSIAH);

		if (vangers::legacy::gamer_result().mechanic_messiah) {
			vangers::legacy::gamer_result().add_dominance += 20;
			ShowDominanceMessage(20);
		}
	} else {
		vangers::legacy::gamer_result().mechanic_messiah = ItemCount(Pitem, UVS_ITEM_TYPE::MECHANIC_MESSIAH);

		if (!vangers::legacy::gamer_result().mechanic_messiah) {
			vangers::legacy::gamer_result().add_dominance -= 20;
			ShowDominanceMessage(-20);
		}
	}

	if (!vangers::legacy::gamer_result().protractor) {
		vangers::legacy::gamer_result().protractor = ItemCount(Pitem, UVS_ITEM_TYPE::PROTRACTOR);

		if (vangers::legacy::gamer_result().protractor) {
			vangers::legacy::gamer_result().add_luck += 20;
			ShowLuckMessage(20);
		}
	} else {
		vangers::legacy::gamer_result().protractor = ItemCount(Pitem, UVS_ITEM_TYPE::PROTRACTOR);

		if (!vangers::legacy::gamer_result().protractor) {
			vangers::legacy::gamer_result().add_luck -= 20;
			ShowLuckMessage(-20);
		}
	}

	if (!vangers::legacy::gamer_result().boorawchick) {
		vangers::legacy::gamer_result().boorawchick = ItemCount(Pitem, UVS_ITEM_TYPE::BOORAWCHICK);

		if (vangers::legacy::gamer_result().boorawchick) {
			vangers::legacy::gamer_result().add_dominance += 50;
			ShowDominanceMessage(50);
		}
	} else {
		vangers::legacy::gamer_result().boorawchick = ItemCount(Pitem, UVS_ITEM_TYPE::BOORAWCHICK);

		if (!vangers::legacy::gamer_result().boorawchick) {
			vangers::legacy::gamer_result().add_dominance -= 50;
			ShowDominanceMessage(-50);
		}
	}

	/*		if (GamerResult.luck > 100) GamerResult.luck = 100;
			if (GamerResult.luck < 0) GamerResult.luck = 0;
			if (GamerResult.dominance < -100) GamerResult.dominance = -100;
			if (GamerResult.dominance > 100) GamerResult.dominance = 100;
	*/
	vangers::legacy::gamer_result().LocalInit();
	vangers::legacy::gamer_result().get_eleech = ItemCount(Pitem, UVS_ITEM_TYPE::ELEECH);
	vangers::legacy::gamer_result().get_weezyk = ItemCount(Pitem, UVS_ITEM_TYPE::WEEZYK);

	start_race();

	if (lastMechos != Pmechos->type) {
		if (!vangers::legacy::mechos_table()[Pmechos->type]->gamer_use) {
			vangers::legacy::gamer_result().mechos_variant++;
			if (vangers::legacy::mechos_table()[Pmechos->type]->constractor) {
				ShowDominanceMessage(9);
				vangers::legacy::gamer_result().dominance += 9;
			} else {
				vangers::legacy::gamer_result().dominance += 5;
				ShowDominanceMessage(5);
			}
			if (vangers::legacy::gamer_result().dominance > 100)
				vangers::legacy::gamer_result().dominance = 100;
		}

		ChangeArmor = -1;
		//			ChangeArmor = uvsMechosTable[Pmechos -> type] -> MaxArmor;
		vangers::legacy::mechos_table()[Pmechos->type]->gamer_use++;
#ifndef _DEMO_
		Pmechos->color = Pworld->escT[0]->Pbunch->biosNindex;
#else
		Pmechos->color = CAR_COLOR[Pmechos->type];
#endif
	}

#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime() < " GAMER leave " < vangers::legacy::cur_location_name() < "\n";
#endif
	if (uvsTownName) {
		status = UVS_VANGER_STATUS::SHOPPING;
		locTimer = 1;

		uvsEscave *pe = (uvsEscave *)EscaveTail->seekName(uvsTownName);
		if (!pe) {
			uvsSpot *ps = (uvsSpot *)SpotTail->seekName(uvsTownName);
			if (!ps)
				ErrH.Abort("uvsTownName wrong ", XERR_USER, -1, uvsTownName);
			Pspot = ps;
			Pescave = NULL;
		} else {
			Pescave = pe;
			Pspot = NULL;
		}
	} else
		status = UVS_VANGER_STATUS::MOVEMENT;

	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax)
		vangers::legacy::cur_location_name() = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->name;
	else
		vangers::legacy::cur_location_name() = "";
}

#ifdef _ROAD_
UvsTargetType uvsVanger::getOrder(uvsTarget *&pt) {
	pt = orderT->Ptarget;
	if (orderT->target < 0 || orderT->target > 7) {
		/*		char st[2];
				memset(st, 0, 2);
				st[0] = '0' + orderT -> target;
				ErrH.Abort(" uvsVanger::getOrder - unindefic target", XERR_USER, -1, st);*/

		if (Pworld->gIndex > 2)
			owner = vangers::legacy::world_table()[RND(3)]->escT[0]->Pbunch;
		else
			owner = Pworld->escT[0]->Pbunch;
		goHome();

		return orderT->target;
	}

	return orderT->target;
}
#endif

int uvsVanger::CurrentDolly(void) {
	if (Pworld->escTmax) {
		uvsBunch *pb = Pworld->escT[0]->Pbunch;
		return pb->cycleTable[pb->currentStage].Pdolly->gIndex;
	} else
		return -1;
}

void uvsQuant(void) {
	//	DBGCHECK;
	//_MEM_STATISTIC_("BEFOR uvsQuant -> ");
	//	uvsBunchCheck("Before Quant");
	//	uvsCheckAllItem();

	NetworkQuant();

	if (vangers::legacy::network_on() && vangers::legacy::con_timer().day == 1 && vangers::legacy::con_timer().hour == 0 && vangers::legacy::con_timer().min == 0 &&
		vangers::legacy::con_timer().sec == 0) {
		uvsBunch *pb = (uvsBunch *)BunchTail;

		while (pb) {
			sBunchCreate(pb->id, pb->Pescave->Pworld->gIndex, 0, pb->currentStage);
			pb = (uvsBunch *)pb->next;
		}
		//		sBunchCreate(int& id,int world,int data);
		vangers::legacy::con_timer().sec = 1;
	}

	if (!RND(1024) && vangers::legacy::network_on() && vangers::legacy::network_change_world()) {
		if (vangers::legacy::gamer()->Pworld->gIndex < 3) {
			uvsBunch *pb = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;
			pb->cycleTable[pb->currentStage].cirtQ++;
			sBunchSend(pb->id, pb->cycleTable[pb->currentStage].cirtQ, pb->currentStage);
		} //  end fi
	} //  end if

	if (!RND(1024) && !vangers::legacy::network_on() && (vangers::legacy::gamer()->status == UVS_VANGER_STATUS::IN_SHOP)) {
		if (vangers::legacy::gamer()->Pworld->gIndex < 3) {
			uvsBunch *pb = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;
			pb->cycleTable[pb->currentStage].cirtQ++;
		} //  end fi
	} //  end if

	uvsQuantFlag ^= 1;

	if (uvsQuantFlag && vangers::legacy::gamer()->status == UVS_VANGER_STATUS::IN_SHOP)
		return;

	vangers::legacy::con_timer().Quant();

	uvsElement *p;

	if (vangers::legacy::network_on()) {
		vangers::legacy::gamer()->Quant();

		listElem *l = BunchTail;
		while (l) {
			((uvsBunch *)l)->Quant();
			l = l->next;
		}

		// znfo HERE CALLED DOLLY QUANT in network game
		p = ETail;
		while (p) {
			switch (p->type) {
			case UVS_OBJECT::DOLLY:
				// case UVS_OBJECT::VANGER:
				// case UVS_OBJECT::FLY_FARMER:
				p->Quant();
			}
			p = p->enext;
		}

		return;
	}

	c_All_Number = c_S_Number = c_R_Number = c_A_Number = 0;

	for (int i = 0; i < EMU_MAX; i++) {
		p = ETail;
		while (p) {
			p->emuQuant();
			p = p->enext;
		}
	}

	p = ETail;
	while (p) {
		p->Quant();
		p = p->enext;
	}

	listElem *l = BunchTail;
	while (l) {
		((uvsBunch *)l)->Quant();
		l = l->next;
	}

	l = WorldTail;
	while (l) {
		((uvsWorld *)l)->Quant();
		l = l->next;
	}

	uvsElement *&ip = deleteETail;
	while (ip) {
		p = ip;
		ip = ip->eprev;
		delete ((uvsVanger *)p);
	}

	//	uvsBunchCheck("After Quant");
	//	DBGCHECK;
	//_MEM_STATISTIC_("AFTER uvsQuant -> ");
}

void uniVangSave(XStream &pfile) {
	int count, i;
	// worlds initing
	//	pfile.open("save", XS_OUT);
	count = 0;
	listElem *p = WorldTail;
	while (p) {
		count++;
		p = p->next;
	}
	// Keep the legacy byte shape when no pack worlds/bunches were added. Extra
	// worlds or pack-town bunches switch the town/crypt arrays and bunch names
	// to the wider serialized form.
	int bunch_count = 0;
	for (listElem *bunch = BunchTail; bunch != nullptr; bunch = bunch->next) {
		++bunch_count;
	}
	uvsVersion = (count > vangers::legacy::base_world_count() || bunch_count > BaseBunchCount) ? 15 : 14;
	pfile < uvsVersion;
	pfile < vangers::legacy::gamer_wait_game();

	pfile < count;

	p = WorldTail;
	for (i = 0; i < count; i++) {
		((uvsWorld *)p)->save(pfile);
		p = p->next;
	}

	// dolly initing
	count = 0;
	p = DollyTail;
	while (p) {
		count++;
		p = p->next;
	}
	pfile < count;
	p = DollyTail;
	for (i = 0; i < count; i++) {
		((uvsDolly *)p)->save(pfile);
		p = p->next;
	}

	// escaves initing
	count = 0;
	p = EscaveTail;
	while (p) {
		count++;
		p = p->next;
	}
	pfile < count;
	p = EscaveTail;
	for (i = 0; i < count; i++) {
		((uvsEscave *)p)->save(pfile);
		p = p->next;
	}

	// spots initing
	count = 0;
	p = SpotTail;
	while (p) {
		count++;
		p = p->next;
	}
	pfile < count;
	p = SpotTail;
	for (i = 0; i < count; i++) {
		((uvsSpot *)p)->save(pfile);
		p = p->next;
	}

	// passages initing
	count = 0;
	p = PassageTail;
	while (p) {
		count++;
		p = p->next;
	}
	pfile < count;
	p = PassageTail;
	for (i = 0; i < count; i++) {
		((uvsPassage *)p)->save(pfile);
		p = p->next;
	}

	// bunches initing
	count = 0;
	p = BunchTail;
	while (p) {
		count++;
		p = p->next;
	}
	pfile < count;
	p = BunchTail;
	for (i = 0; i < count; i++) {
		uvsBunch *bunch = (uvsBunch *)p;
		if (uvsVersion >= 15) {
			put_string(pfile, bunch->Pescave->name);
			put_string(
				pfile,
				bunch->template_name.empty() ? bunch->Pescave->name
											 : const_cast<char *>(bunch->template_name.c_str())
			);
		}
		bunch->save(pfile);
		p = p->next;
	}

	// vangers initing
	pfile < cVngNumber;

	uvsElement *e = ETail;
	while (e) {
		if (e->type == UVS_OBJECT::VANGER)
			((uvsVanger *)e)->save(pfile);
		e = e->enext;
	}

	uvsTabuTaskType *pt = (uvsTabuTaskType *)TabuTaskTypeTail;
	int j;

	for (i = 0; i < MAX_TABUTASK; i++) {
		pfile < pt->status;

		for (j = 0; j < pt->item_number; j++)
			pfile < pt->real_count[j];

		if (pt->target == UVS_TARGET::VANGER && pt->status)
			pfile < ((uvsVanger *)pt->Ptarget)->gIndex;
		pt = (uvsTabuTaskType *)pt->next;
	}

	for (i = MAX_TABUTASK; i < MAX_TABUTASK_RESERVED; i++) {
		pfile < int(0);
		pfile < int(0);
	}

	pfile < vangers::legacy::current_world();
	pfile < lastMechos;
	vangers::legacy::con_timer().save(pfile);
	vangers::legacy::gamer_result().Save(pfile);
	uvsMechosSave(pfile);
	pfile < uvsPoponkaID;
	//	pfile.close();
}

void CloseCyclicPal(void);
void OpenCyclicPal(void);
void GeneralTableOpen(void);

void uniVangLoad(XStream &pfile) {
	//	XStream pfile;
	PrmFile pf;
	int count, i;

	uniVangDelete();

	uvsTownName = NULL;
	uvsQuantFlag = 0;

	ETail = NULL;

	pfile > uvsLoadVersion;
	if (uvsLoadVersion > 12)
		pfile > vangers::legacy::gamer_wait_game();
	else
		vangers::legacy::gamer_wait_game() = 0;

	// item initing
	pf.init(PrmFileName[6]);
	if (strcmp(PrmSignature, pf.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[6]);

	vangers::legacy::max_item_type() = atoi(pf.getAtom());
	vangers::legacy::item_table() = new uvsItemType *[vangers::legacy::max_item_type()];
	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		vangers::legacy::item_table()[i] = new uvsItemType(&pf);
	pf.finit();

#ifdef VANGERS_SCRIPTING
	// Re-apply data-only pack items before saved inventories are read so pack
	// item indices match the table used when the save was written.
	uvsLiveApplyItemDefinitions();
#endif

	// mechos initing
	pf.init(PrmFileName[7]);
	if (strcmp(PrmSignature, pf.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[7]);

	MAX_MECHOS_MAIN = atoi(pf.getAtom());
	MAX_MECHOS_RAFFA = atoi(pf.getAtom());
	MAX_MECHOS_CONSTRACTOR = atoi(pf.getAtom());
	vangers::legacy::max_mechos_type() = MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA + MAX_MECHOS_CONSTRACTOR;
	vangers::legacy::mechos_table() = new uvsMechosType *[vangers::legacy::max_mechos_type()];

	for (i = 0; i < vangers::legacy::max_mechos_type(); i++) {
		vangers::legacy::mechos_table()[i] = new uvsMechosType(&pf);
	} //  end for i

	pf.finit();

#ifdef VANGERS_SCRIPTING
	// Rebuild the same pack mech order before uvsMechosLoad reads the saved
	// constructor/use counters.
	uvsLiveApplyMechDefinitions();
#endif

	// worlds initing
	//	pfile.open("save", XS_IN);
	{
		PrmFile base_worlds;
		base_worlds.init(PrmFileName[0]);
		base_worlds.getAtom();
		vangers::legacy::base_world_count() = 0;
		while (base_worlds.getAtom() != NULL) {
			++vangers::legacy::base_world_count();
		}
		base_worlds.finit();
	}
	pfile > count;

	WorldTail = NULL;
	uvsWorld *pw;
	for (i = 0; i < count; i++)
		(pw = new uvsWorld(pfile))->link(WorldTail);

	// Pack additions need the next free slot; saved worlds already carry their
	// original gIndex, so derive the counter from the table instead of count.
	vangers::legacy::current_world() = 0;
	for (i = 0; i < WORLD_MAX; ++i) {
		if (vangers::legacy::world_table()[i] != nullptr) {
			vangers::legacy::current_world() = i + 1;
		}
	}

#ifdef VANGERS_SCRIPTING
	// Saved worlds already carry pack sizes; reapply before saved towns load so
	// the bounds checks see the same world table as the writer. Additions are
	// skipped when the saved world already exists.
	uvsLiveApplyWorldDefinitions();
	uvsLiveApplyWorldAdditions();
#endif

	DollyTail = NULL;
	// dolly initing
	pfile > count;
	uvsDolly *pd;
	for (i = 0; i < count; i++)
		(pd = new uvsDolly(pfile))->link(DollyTail);

	// escaves initing
	pfile > count;
	uvsEscave *pe;
	for (i = 0; i < count; i++)
		(pe = new uvsEscave(pfile))->link(EscaveTail);

	// spots initing
	pfile > count;
	uvsSpot *ps;
	for (i = 0; i < count; i++)
		(ps = new uvsSpot(pfile))->link(SpotTail);

#ifdef VANGERS_SCRIPTING
	// Add pack towns before the per-world stationary arrays are linked.
	uvsLiveApplyTownAdditions();
#endif

	// passages initing
	pfile > count;
	uvsPassage *pp;
	for (i = 0; i < count; i++)
		(pp = new uvsPassage(pfile))->link(PassageTail);

#ifdef VANGERS_SCRIPTING
	// Saved passages already include pack routes; existing routes are skipped
	// and missing ones are inserted before the per-world arrays are linked.
	uvsLiveApplyPassageDefinitions();
#endif

	// bunches initing
	pfile > count;
	uvsBunch *pb;
	pf.init(PrmFileName[4]);
	if (strcmp(PrmSignature, pf.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[4]);
	{
		PrmFile base_bunches;
		base_bunches.init(PrmFileName[4]);
		base_bunches.getAtom();
		BaseBunchCount = 0;
		while (base_bunches.getAtom() != NULL) {
			++BaseBunchCount;
		}
		base_bunches.finit();
	}
	if (uvsLoadVersion >= 15) {
		for (i = 0; i < count; i++) {
			char *saved_town = get_string(pfile);
			char *saved_template = get_string(pfile);
			if (saved_town == nullptr || saved_template == nullptr) {
				ErrH.Abort("Bad bunch save", XERR_USER, -1, "bunch names");
			}
			if (strcmp(saved_town, saved_template) == 0) {
				char *pf_town = pf.getAtom();
				if (pf_town == nullptr || strcmp(pf_town, saved_town) != 0) {
					ErrH.Abort("Bad bunch save", XERR_USER, -1, "bunch order");
				}
				(pb = new uvsBunch(pfile, &pf, saved_town))->link(BunchTail);
			} else {
				uvsBunch *template_bunch = FindBunchByTown(saved_template);
				uvsEscave *town = EscaveTail != nullptr
									  ? static_cast<uvsEscave *>(EscaveTail->seekName(saved_town))
									  : nullptr;
				if (template_bunch == nullptr || town == nullptr ||
					!uvsCloneBunchForTown(town, template_bunch->Pescave)) {
					ErrH.Abort("Bad pack bunch", XERR_USER, -1, saved_town);
				}
				town->Pbunch->loadState(pfile);
			}
			delete[] saved_town;
			delete[] saved_template;
		}
	} else {
		for (i = 0; i < count; i++)
			(pb = new uvsBunch(pfile, &pf, pf.getAtom()))->link(BunchTail);
	}
	pf.finit();

#ifdef VANGERS_SCRIPTING
	// Old saves may not carry pack bunches; clone any still-missing town bunch
	// after the base bunches are linked.
	uvsLiveApplyTownBunches();
#endif

	// TabuTask Initing
	MAX_TABUTASK = 0;
	char *atom;
	pf.init(PrmFileName[10]);
	if (strcmp(PrmSignature, pf.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[10]);
	uvsTabuTaskType *pt;
	while ((atom = pf.getAtom()) != NULL)
		(pt = new uvsTabuTaskType(&pf, atom))->link(TabuTaskTypeTail);
	pf.finit();

	if (_pe_)
		_pe_->TabuTaskCount = MAX_TABUTASK - _pe_->TabuTaskID;
	if (_ps_)
		_ps_->TabuTaskCount = MAX_TABUTASK - _ps_->TabuTaskID;

#ifdef VANGERS_SCRIPTING
	// Rebuild the same appended pack offers before saved task state is read.
	uvsLiveApplyTabutaskDefinitions();
#endif

	_ps_ = NULL;
	_pe_ = NULL;

	TabuTable = new uvsTabuTaskType *[MAX_TABUTASK];
	pt = (uvsTabuTaskType *)TabuTaskTypeTail;
	for (i = 0; i < MAX_TABUTASK; i++) {
		TabuTable[i] = pt;
		pt = (uvsTabuTaskType *)pt->next;
	}

	// stationary objects linking
	pw = (uvsWorld *)WorldTail;
	while (pw) {
		i = 0;

		if (pw->escTmax) {
			pw->escT = new uvsEscave *[pw->escTmax];
			pe = (uvsEscave *)EscaveTail;
			while (pe) {
				if (pe->Pworld == pw)
					pw->escT[i++] = pe;
				pe = (uvsEscave *)pe->next;
			}
		}

		i = 0;
		if (pw->sptTmax) {
			pw->sptT = new uvsSpot *[pw->sptTmax];
			ps = (uvsSpot *)SpotTail;
			while (ps) {
				if (ps->Pworld == pw)
					pw->sptT[i++] = ps;
				ps = (uvsSpot *)ps->next;
			}
		}

		i = 0;
		pw->pssT = new uvsPassage *[pw->pssTmax];
		pp = (uvsPassage *)PassageTail;
		while (pp) {
			if (pp->Pworld == pw)
				pw->pssT[i++] = pp;
			pp = (uvsPassage *)pp->next;
		}
		pw = (uvsWorld *)pw->next;
	}

#ifdef VANGERS_SCRIPTING
	// Reapply pack town positions now that the per-world town arrays exist.
	uvsLiveApplyTownDefinitions();
#endif

	// vangers initing
	pfile > cVngNumber;

	pe = (uvsEscave *)EscaveTail;
	uvsVanger *v;
	int j = 0;

	vangers::legacy::gamer() = NULL;
	for (i = 0; i < cVngNumber; i++) {
		(v = new uvsVanger(pfile));
		if (v->shape == UVS_VANGER_SHAPE::GAMER) {
			vangers::legacy::gamer() = v;
		}
		v->elink(ETail);
	}

	if (!vangers::legacy::gamer())
		ErrH.Abort("uniVangLoad : Gamer not FOUND");

	uvsElement *e = ETail;
	while (e) {
		if (e->type == UVS_OBJECT::VANGER) {
			v = (uvsVanger *)e;
			if (v->shape == UVS_VANGER_SHAPE::KILLER)
				v->go_to_GAMER();
		}
		e = e->enext;
	}
	vangers::legacy::gamer()->UpdateAllTarget();

	pt = (uvsTabuTaskType *)TabuTaskTypeTail;

	for (i = 0; i < MAX_TABUTASK; i++) {
		int _i_;
		pfile > pt->status;

		for (j = 0; j < pt->item_number; j++)
			pt->real_count[j] = 0;

		if (uvsLoadVersion < 3 || (i >= vangers::legacy::world_table()[2]->escT[0]->TabuTaskID && uvsLoadVersion < 6))
			//		if (uvsLoadVersion < 3 )
			pfile > *pt->real_count;
		else {
			for (j = 0; j < pt->item_number; j++)
				pfile > pt->real_count[j];
		}

		if (pt->target == UVS_TARGET::VANGER && pt->status) {
			pfile > _i_;
			uvsElement *p = ETail;
			uvsVanger *v;
			while (p) {
				if (p->type == UVS_OBJECT::VANGER) {
					v = (uvsVanger *)p;
					if (v->gIndex == _i_) {
						pt->Ptarget = (uvsTarget *)v;
						break;
					} //  end if
				} //  end if
				p = p->enext;
			} //  end while
		} //  end if
		pt = (uvsTabuTaskType *)pt->next;
	}
	int local;
	for (i = MAX_TABUTASK; i < MAX_TABUTASK_RESERVED; i++) {
		pfile > local;
		pfile > local;
	}

#ifdef _ROAD_
	pfile > vangers::legacy::current_world();
	pfile > lastMechos;

	// Gamer = v;

	int ObjNum = 0;
	pp = (uvsPassage *)PassageTail;
	while (pp) {
		ObjNum++;
		pp = (uvsPassage *)pp->next;
	}
	pe = (uvsEscave *)EscaveTail;
	while (pe) {
		ObjNum++;
		pe->link_good();
		pe = (uvsEscave *)pe->next;
	}
	ps = (uvsSpot *)SpotTail;
	while (ps) {
		ObjNum++;
		ps->link_good();
		ps = (uvsSpot *)ps->next;
	}

	// AllocateGamePort(ObjNum);
#else
	vangers::legacy::current_world() = -1;
#endif
#ifdef _ROAD_
	if (vangers::legacy::gamer()->Pworld->escTmax) {
		vangers::legacy::current_cycle() = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->currentStage;
		if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE) {
			vangers::legacy::current_world_unable() = 1;
			uvsCurrentWorldUnableBefore = 1;
		} else {
			vangers::legacy::current_world_unable() = 0;
			uvsCurrentWorldUnableBefore = 0;
		}
	} else {
		vangers::legacy::current_cycle() = 0;
		vangers::legacy::current_world_unable() = 0;
		uvsCurrentWorldUnableBefore = 0;
	}
#endif

	vangers::legacy::con_timer().load(pfile);
	vangers::legacy::gamer_result().Load(pfile);
	uvsMechosLoad(pfile);

	/*for( i = 0; i < MAX_ITEM_TYPE; i++) {
		if (uvsItemTable[i] -> gamer_use) {
			std::cout<<"gamer use item:"<<uvsItemTable[i]->type<<std::endl;
		}
	}*/

	if (uvsLoadVersion > 10)
		pfile > uvsPoponkaID;

	if (uvsPoponkaID >= DG_POPONKA_MAX || uvsPoponkaID < 0)
		uvsPoponkaID = RND(DG_POPONKA_MAX);
	// pfile.close();

#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime() < "  LOAD STAND\n";
#endif

	ReadPriceList();

	// XCon < "Worlds Loaded...\n\n";

	CloseCyclicPal();
	OpenCyclicPal();
};

void uniVangDelete(void) {
	int i;

	uvsElement *ET;
	listElem *le;

	while (ETail) {
		ET = ETail;
		ETail = ETail->enext;
		if (ET->type == UVS_OBJECT::VANGER)
			delete ((uvsVanger *)ET);
		else
			delete ((uvsDolly *)ET);
	}
	ETail = NULL;

	if (vangers::legacy::max_item_type()) {
		for (i = 0; i < vangers::legacy::max_item_type(); i++)
			delete vangers::legacy::item_table()[i];
		delete[] vangers::legacy::item_table();
	}

	if (vangers::legacy::max_mechos_type()) {
		for (i = 0; i < vangers::legacy::max_mechos_type(); i++)
			delete vangers::legacy::mechos_table()[i];
		delete[] vangers::legacy::mechos_table();
	}

	while (WorldTail) {
		le = WorldTail;
		WorldTail = WorldTail->next;
		delete ((uvsWorld *)le);
	}

	WorldTail = NULL;
	for (i = 0; i < WORLD_MAX; ++i) {
		vangers::legacy::world_table()[i] = nullptr;
	}

	DollyTail = NULL;

	while (EscaveTail) {
		le = EscaveTail;
		EscaveTail = EscaveTail->next;
		delete ((uvsEscave *)le);
	}
	EscaveTail = NULL;

	while (SpotTail) {
		le = SpotTail;
		SpotTail = SpotTail->next;
		delete (uvsSpot *)le;
	}
	SpotTail = NULL;

	while (PassageTail) {
		le = PassageTail;
		PassageTail = PassageTail->next;
		delete (uvsPassage *)le;
	}
	PassageTail = NULL;

	while (BunchTail) {
		le = BunchTail;
		BunchTail = BunchTail->next;
		delete ((uvsBunch *)le);
	}
	BunchTail = NULL;

	while (TabuTaskTypeTail) {
		le = TabuTaskTypeTail;
		TabuTaskTypeTail = TabuTaskTypeTail->next;
		delete ((uvsTabuTaskType *)le);
	}
	TabuTaskTypeTail = NULL;

	delete[] TabuTable;

	//	CloseCyclicPal();
};

uvsShop::uvsShop(XStream &pfile) {
	int i;
	Pmechos = NULL;
	Pitem = NULL;
	int count = 0;
	locked = 0;

	pfile > count;

	uvsMechos *pm;
	for (i = 0; i < count; i++) {
		(pm = new uvsMechos(pfile))->link(Pmechos);
	}

	pfile > count;

	uvsItem *pi;
	for (i = 0; i < count; i++) {
		(pi = new uvsItem(pfile))->link(Pitem);
	}

	Price = new int[vangers::legacy::max_item_type() * 3];
	ItemHere = new char[vangers::legacy::max_item_type()];

	memset(Price, 0, vangers::legacy::max_item_type() * 3 * sizeof(int));
	if (uvsLoadVersion > 0) {
		for (int i = 0; i < vangers::legacy::max_item_type(); i++)
			pfile > Price[vangers::legacy::max_item_type() * 2 + i];
	} else {
		int i;
		for (i = 0; i < vangers::legacy::max_item_type(); i++)
			Price[vangers::legacy::max_item_type() * 2 + i] = vangers::core::RollPriceWord(vangers::legacy::rndval());

		for (i = 0; i < 64; i++)
			pfile > Price[vangers::legacy::max_item_type() * 2 + i];
	}

	if (uvsLoadVersion > 9) {
		for (int i = 0; i < vangers::legacy::max_item_type(); i++)
			pfile > ItemHere[i];
	} else {
		memset(ItemHere, (char)1, vangers::legacy::max_item_type());
	}
}

uvsShop::~uvsShop(void) {
	listElem *le;

	while (Pmechos) {
		le = Pmechos;
		Pmechos = Pmechos->next;
		delete ((uvsMechos *)le);
	}
	while (Pitem) {
		le = Pitem;
		Pitem = Pitem->next;
		delete ((uvsItem *)le);
	}

	delete[] Price;
	delete[] ItemHere;
}

void uvsShop::save(XStream &pfile) {
	int i;
	int count = 0;

	listElem *pm = Pmechos;
	while (pm) {
		count++;
		pm = pm->next;
	}
	pfile < count;
	pm = Pmechos;

	for (i = 0; i < count; i++) {
		((uvsMechos *)pm)->save(pfile);
		pm = pm->next;
	}

	count = 0;

	pm = Pitem;
	while (pm) {
		count++;
		pm = pm->next;
	}
	pfile < count;
	pm = Pitem;

	for (i = 0; i < count; i++) {
		((uvsItem *)pm)->save(pfile);
		pm = pm->next;
	}

	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		pfile < Price[vangers::legacy::max_item_type() * 2 + i];

	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		pfile < ItemHere[i];
}

uvsMechos::uvsMechos(XStream &pfile) {
	pfile > type;
	pfile > color;
	pfile > status;
	pfile > teleport;
}

void uvsMechos::save(XStream &pfile) {
	pfile < type;
	pfile < color;
	pfile < status;
	pfile < teleport;
}

uvsItem::uvsItem(XStream &pfile) {
	pfile > pos_x;
	pfile > pos_y;
	pfile > pos_z;
	pfile > type;

#ifdef _LEGACY_VS_DEBUG
	if (vangers::legacy::item_table()[type]->type == UVS_ITEM_STATUS::MECHOS_PART)
		XCon <= type < "\n";
#endif

	if ((uvsLoadVersion < 3) && (vangers::legacy::item_table()[type]->type == UVS_ITEM_STATUS::DEVICE)) {
		pfile > param2;
		pfile > param1;
	} else {
		pfile > param1;
		pfile > param2;
	}
}

int uvsItem::ActIntType(void) {
	int i;

	i = vangers::legacy::item_table()[type]->SteelerTypeEmpty;

	if (type == UVS_ITEM_TYPE::TABUTASK) {
		if (param2 & ((int)(UVS_TABUTASK_STATUS::GOOD) << 16))
			return TABUTASK_GOOD;

		if (param2 & ((int)(UVS_TABUTASK_STATUS::BAD) << 16))
			return TABUTASK_BAD;
	}

	if ((param1 || param2) && (vangers::legacy::item_table()[type]->type != UVS_ITEM_STATUS::GOODS))
		i = vangers::legacy::item_table()[type]->SteelerTypeFull;
	return i;
}

uvsVanger::~uvsVanger(void) {
	// if(orderT)delete orderT;
	//(Pmechos)delete (uvsMechos*)Pmechos;
	FreeList(Pitem);
}

void uvsItem::save(XStream &pfile) {
	pfile < pos_x;
	pfile < pos_y;
	pfile < pos_z;
	pfile < type;
	pfile < param1;
	pfile < param2;
}

int uvsItem::GetCoef(void) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;
	uvsSpot *ps = (uvsSpot *)SpotTail;

	while (pe) {
		int coef = pe->ItemCoef(type);
		if (coef)
			return coef;
		pe = (uvsEscave *)pe->next;
	}

	while (ps) {
		int coef = ps->ItemCoef(type);
		if (coef)
			return coef;
		ps = (uvsSpot *)ps->next;
	}

	//	return -1;
	return vangers::core::kDefaultTradeCoef;
};

void uvsWorld::generate_item(int n) {
	int i;
	uvsItem *pi;

	if (!escTmax)
		return;

	const int count = vangers::core::ResolveWorldItemCount(
		vangers::legacy::item_table()[n]->type == UVS_ITEM_STATUS::TREASURE,
		vangers::legacy::item_table()[n]->type == UVS_ITEM_STATUS::AMMO,
		vangers::legacy::item_table()[n]->type == UVS_ITEM_STATUS::WEAPON,
		vangers::legacy::item_table()[n]->count
	);
	if (count <= 0)
		return;

	for (i = 0; i < count; i++) {
		if (vangers::core::WorldItemAtEscave(i, count)) {
			int _i_ = RND(escTmax);
			escT[_i_]->Pshop->ItemHere[n] = 1;
			(pi = new uvsItem(n))->link(escT[_i_]->Pshop->Pitem);
		} else {
			int _i_ = RND(sptTmax);
			sptT[_i_]->Pshop->ItemHere[n] = 1;
			(pi = new uvsItem(n))->link(sptT[_i_]->Pshop->Pitem);
		}
#ifdef _ROAD_
		/*if( uvsItemTable[pi -> type] -> type == UVS_ITEM_STATUS::DEVICE ) pi -> param1 =
		UVS_DEVICE_POWER; if( uvsItemTable[pi -> type] -> type == UVS_ITEM_STATUS::AMMO ) pi ->
		param2 = uvsItemTable[pi -> type] -> count; if ( pi -> type == UVS_ITEM_TYPE::TERMINATOR
		) pi -> param2 = UVS_TERMINATOR_POWER; if ( pi -> type == UVS_ITEM_TYPE::TERMINATOR2 )
		pi -> param2 = UVS_TERMINATOR_POWER;*/
#endif
	}
}

/*
uvsCrypt::uvsCrypt(PrmFile* pfile){
	name = strdup( pfile -> getAtom());
	type = atoi(pfile -> getAtom());
	pos_x = atoi(pfile -> getAtom());
	pos_y = atoi(pfile -> getAtom());
}
*/
uvsCrypt::~uvsCrypt(void) {
	//	if(name) free(name);
}

uvsCrypt::uvsCrypt(XStream &pfile) {
	//	name = get_string(pfile);
	pfile > type;
	pfile > pos_x;
	pfile > pos_y;
	pfile > pos_z;
}

void uvsCrypt::save(XStream &pfile) {
	// put_string(pfile, name);
	pfile < type;
	pfile < pos_x;
	pfile < pos_y;
	pfile < pos_z;
}

char *get_string(XStream &pfile) {
	char n;
	char *s;

	pfile > n;
	if (n == 0)
		return NULL;
	s = new char[n + 1];
	pfile.read(s, n);
	s[n] = 0;
	return s;
}

void put_string(XStream &pfile, char *s) {
	char n = strlen(s);

	pfile < n;
	pfile.write(s, n);
}

int get_power(int t) {
	int i, n;
	i = 0;
	n = 1;

	while (t != n) {
		i++;
		n <<= 1;
	}
	return i;
}

uvsItem *GetItem_as_type(listElem *pe, int status, int work, int index) {
	if (!pe)
		return NULL;

	while (1) {
		while (vangers::legacy::item_table()[((uvsItem *)pe)->type]->type != status && pe->next) {
			pe = pe->next;
		}
		if (vangers::legacy::item_table()[((uvsItem *)pe)->type]->type == status) {
			if (!work)
				return (uvsItem *)pe;
			else if (((uvsItem *)pe)->param2 == index)
				return (uvsItem *)pe;
		}
		if (!(pe->next))
			return NULL;
		pe = pe->next;
	}
}

uvsItem *GetItem(listElem *pe, int inType, int work) {
	if (!pe)
		return NULL;
	while (1) {
		while (((uvsItem *)pe)->type != inType && pe->next) {
			pe = pe->next;
		}
		if (((uvsItem *)pe)->type == inType) {
			if (!work)
				return (uvsItem *)pe;
			else if (!(((uvsItem *)pe)->param1))
				return (uvsItem *)pe;
		}
		if (!(pe->next))
			return NULL;
		pe = pe->next;
	}
}

#ifdef _ROAD_
/*void goNextWorld(void)
{
	uvsWorld* aim = Gamer -> Pworld -> pssT[RND(Gamer -> Pworld -> pssTmax)] -> Poutput;

	ChangeWorld(aim -> gIndex);

	addVanger(Gamer,aim -> getPassage(Gamer -> Pworld),1);
	uvsWorldReload(aim -> gIndex);
	Gamer -> Ppassage = aim -> getPassage(Gamer -> Pworld);
	Gamer -> Pworld = aim;
} */
#endif

int ActInt_param2(int InType) {
	return vangers::legacy::item_table()[ActInt_to_Item(InType)]->param2;
}

int ActInt_to_Item(int InType) {
	int i;

	if (InType == TABUTASK_GOOD)
		return UVS_ITEM_TYPE::TABUTASK;

	if (InType == TABUTASK_BAD)
		return UVS_ITEM_TYPE::TABUTASK;

	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		if (vangers::legacy::item_table()[i]->SteelerTypeFull == InType)
			return i;

	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		if ((vangers::legacy::item_table()[i]->SteelerTypeEmpty) == InType)
			return i;

	return -1;
}

int uvsChangeGoodsParam(int type, int &param1, int &param2, int world) {
	if (vangers::legacy::item_table()[type]->type == UVS_ITEM_STATUS::GOODS) {
		if ((param1 >> 16) == world) {
			param1++;
			if (type == UVS_ITEM_TYPE::TABUTASK && ((param2 & 0xFFFF0000) == 0))
				return TabuTable[param2]->checkCycleEvent(param1 & 0x0000FFFF, param2);
		} // end if
	} //  end if
	return 0;
}

int uvsChangeTabuTask(int &param1, int &param2, int type, int status) {
	if (param2 == type) {
		const bool good = status != UVS_TABUTASK_STATUS::BAD;
		vangers::legacy::gamer_result().luck = vangers::core::AdjustTabuTaskLuck(
			vangers::legacy::gamer_result().luck, TabuTable[param2 & 0x0000FFFF]->luck, good
		);
		return vangers::core::MarkTabuTask(param2, status);
	}
	return 0;
}

int uvsMechosType_to_AciInt(int type) {
	int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	int _type;
	int _type_;

	if (type >= first_constr) {
		_type = type - first_constr;
		_type_ = first_constr + (_type << 2) + vangers::legacy::mechos_table()[type]->constractor;
	} else
		_type_ = type;

	return _type_;
}

int GetItem_as_name(char *s) {
	int i;
	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		if (!strcmp(s, vangers::legacy::item_table()[i]->name))
			return i;
	return -1;
}

int GetMechos_as_name(char *s) {
	int i;
	for (i = 0; i < vangers::legacy::max_mechos_type(); i++)
		if (!strcmp(s, vangers::legacy::mechos_table()[i]->name))
			return i;
	return -1;
}

int ItemCount(listElem *Pitem, int ItemType, int what) {
	int tmp = 0;
	uvsItem *pi;

	if (UVS_ITEM_TYPE::PIPETKA == ItemType || ItemType == UVS_ITEM_TYPE::KERNOBOO)
		what = 1;

	pi = GetItem(Pitem, ItemType, 0);

	while (pi) {
		if (what)
			tmp += pi->param2;
		else
			tmp++;
		pi = GetItem(pi->next, ItemType, 0);
	}
	return tmp;
}

int uvsPoponkaIDON(listElem *Pitem) {
	uvsItem *pi;

	pi = GetItem(Pitem, UVS_ITEM_TYPE::POPONKA, 0);

	while (pi) {
		if (pi->param2 == uvsPoponkaID)
			return 1;
		pi = GetItem(pi->next, UVS_ITEM_TYPE::POPONKA, 0);
	}
	return 0;
}

void WaitGameInTown(int cWorld) {
	int ww;
	if ((ww = vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->game_exit()) != -1) {
		vangers::legacy::gamer_wait_game() = 1;
		if (ww != vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->currentStage) {
			while (vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->currentStage != ww)
				uvsQuant();
		} else {
			uvsEndHarvest = 0;
			while (!uvsEndHarvest)
				uvsQuant();
		}
	}
}

void WaitEndGameInTown(int cWorld) {
	int ww;
	if ((ww = vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->game_wait_end()) != -1) {
		if (ww != vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->currentStage) {
			while (vangers::legacy::world_table()[cWorld]->escT[0]->Pbunch->currentStage != ww)
				uvsQuant();
		} else {
			uvsEndHarvest = 0;
			while (!uvsEndHarvest)
				uvsQuant();
		}
	}
}

/*void WaitGame( int World, int k ){
	while( WorldTable[ World ] -> escT[0] -> Pbunch -> currentStage != k )
		uvsQuant();
}*/

void ReadPriceList(void) {
	char *atom;
	int i;
	uvsEscave *pe;
	uvsSpot *ps;

	PrmFile pfile;
	pfile.init(PrmFileName[8]);

	if (strcmp(PrmSignature, pfile.getAtom()))
		ErrH.Abort(PrmWrongMsg, XERR_USER, -1, PrmFileName[8]);

	while (1) {
		if ((atom = pfile.getAtom()) == NULL)
			break;

		for (i = 0; i < vangers::legacy::max_item_type(); i++)
			if (!strcmp(atom, vangers::legacy::item_table()[i]->name))
				break;

		if (i == vangers::legacy::max_item_type()) {
			pe = (uvsEscave *)EscaveTail->seekName(atom);
			ps = (uvsSpot *)SpotTail->seekName(atom);

			if (!ps && !pe)
				ErrH.Abort(PrmWrongMsg, XERR_USER, -1, "Bad ITEM or Town NAME");
		} else {
			if (pe) {
				pe->Pshop->Price[i] = atoi(pfile.getAtom());
				pe->Pshop->Price[i + vangers::legacy::max_item_type()] = atoi(pfile.getAtom());
			} else if (ps) {
				ps->Pshop->Price[i] = atoi(pfile.getAtom());
				ps->Pshop->Price[i + vangers::legacy::max_item_type()] = atoi(pfile.getAtom());
			} else
				ErrH.Abort(PrmWrongMsg, XERR_USER, -1, "None Town Name");
		}
	} //  end while

	pfile.finit();
}

int thief_on_world(void) {
	uvsElement *p = ETail;
	uvsVanger *v;
	uvsItem *pi;

	while (p) {
		if (p->type == UVS_OBJECT::VANGER) {
			v = (uvsVanger *)p;
			if (v->shape == UVS_VANGER_SHAPE::THIEF && v->Pworld->gIndex == vangers::legacy::current_world()) {
				if ((pi = GetItem_as_type(v->Pitem, UVS_ITEM_STATUS::TREASURE, 1, vangers::legacy::current_world())) !=
					NULL) {
					//					AddTarget2Compas(CMP_TARGET_ITEM,(void*)(pi) ,"Leepuringa");
					return 1;
				}
			}
		}
		p = p->enext;
	}
	return 0;
}

#ifdef _ROAD_
void _FirstShopPrepare(void) {
	vangers::legacy::gamer()->Pescave->Pshop->sellMechos(vangers::legacy::gamer()->Pmechos);
}

void FirstShopPrepare(int how) { // znfo

	time(&uvsFirstTime);
	if (!how) {
		uvsEscave *Pescave = vangers::legacy::gamer()->Pescave;
		vangers::legacy::bunch_number() = Pescave->Pbunch->biosNindex;

		vangers::legacy::g_gamer_mechos() = vangers::legacy::g_gamer() = vangers::legacy::g_mechos() = vangers::legacy::g_item() = NULL;
		uvsLastEscaveName = vangers::legacy::cur_location_name() = Pescave->name;
		uvsGoodsON = 1;

		Pescave->Pshop->locked = 1;
		Pescave->add_goods_to_shop();
		vangers::legacy::current_world() = vangers::legacy::gamer()->Pworld->gIndex;
		vangers::legacy::gamer()->prepare_list_for_ActInt(vangers::legacy::g_gamer(), vangers::legacy::g_gamer_mechos(), Pescave->Pshop, 1);
		Pescave->Pshop->prepare_list_for_ActInt(vangers::legacy::g_mechos(), vangers::legacy::g_item(), 1);
		// CurrentWorld = 0;
	} else {
		vangers::legacy::gamer()->prepare_shop(0);
	}
}

void FinishFirstShopPrepare(int how) { // znfo
	if (!how) {
		lastMechos = -1;
		vangers::legacy::gamer()->get_shop(1);

		/*		uvsEscave* Pescave = Gamer -> Pescave;

				Pescave -> Pshop ->  get_list_from_ActInt( GMechos, GItem);
				Pescave -> Pshop -> locked = 0;
				Pescave -> GamerVisit++;

				lastMechos = -1;

				Gamer -> get_list_from_ActInt(GGamer, GGamerMechos);

				GamerResult.leepuringa = ItemCount(Gamer -> Pitem, UVS_ITEM_TYPE::LEEPURINGA);

				GamerResult.nymbos = ItemCount(Gamer -> Pitem,UVS_ITEM_TYPE::NYMBOS );
				GamerResult.phlegma = ItemCount(Gamer -> Pitem, UVS_ITEM_TYPE::PHLEGMA);
				GamerResult.heroin = ItemCount(Gamer -> Pitem,UVS_ITEM_TYPE::HEROIN );
				GamerResult.shrub = ItemCount(Gamer -> Pitem, UVS_ITEM_TYPE::SHRUB);
				GamerResult.poponka = ItemCount(Gamer -> Pitem,UVS_ITEM_TYPE::POPONKA );
				GamerResult.toxick = ItemCount(Gamer -> Pitem, UVS_ITEM_TYPE::TOXICK);

				if (GamerResult.leepuringa){
					GamerResult.add_luck += 50;
					ShowLuckMessage(50);
				}

				if (  lastMechos != Gamer -> Pmechos -> type ) {
					if (uvsMechosTable[Gamer -> Pmechos -> type] -> constractor){
						GamerResult.dominance += 9;
						ShowDominanceMessage(9);
					} else {
						GamerResult.dominance += 5;
						ShowDominanceMessage(5);
					}

					uvsMechosTable[Gamer -> Pmechos -> type] -> gamer_use++;
		#ifndef _DEMO_
					Gamer -> Pmechos -> color = Gamer -> Pworld -> escT[0] -> Pbunch -> biosNindex;
		#else
					Gamer -> Pmechos -> color = CAR_COLOR[Gamer -> Pmechos -> type];
		#endif
				}

				if (Gamer -> Pworld -> escTmax)
					aci_curLocationName = Gamer -> Pescave -> name;
				else
					aci_curLocationName = "";
		*/
	} else {
		vangers::legacy::gamer()->get_shop(0);
	}

	//	uvsRestoreVanger();
}
#endif

int uvsSetItemType(int type, int param1, int param2) {
	if (type == -1)
		return -1;

	if (type >= vangers::legacy::max_item_type())
		ErrH.Abort("uvsSetItemType :: type >= MAX_ITEM_TYPE");

	int i = vangers::legacy::item_table()[type]->SteelerTypeEmpty;

	if (type == UVS_ITEM_TYPE::TABUTASK) {
		if (param2 & ((int)(UVS_TABUTASK_STATUS::GOOD) << 16))
			return TABUTASK_GOOD;

		if (param2 & ((int)(UVS_TABUTASK_STATUS::BAD) << 16))
			return TABUTASK_BAD;
	}

	if ((param1 || param2) && (vangers::legacy::item_table()[type]->type != UVS_ITEM_STATUS::GOODS))
		i = vangers::legacy::item_table()[type]->SteelerTypeFull;
	return i;
}

void uvsGamerResult::Init(void) {
	game_result = 0;
	game_elr_result = 0;
	game_ker_result = 0;
	game_pip_result = 0;
	game_zyk_result = 0;
	game_total = 0;
	dead_eleech = 0;
	dead_eleech_now = 0;
	dead_weezyk = 0;
	get_eleech = 0;
	get_weezyk = 0;
	eleech = 0;
	nymbos = 0;
	phlegma = 0;
	heroin = 0;
	shrub = 0;
	poponka = 0;
	toxick = 0;
	pipetka = 0;
	kernoboo = 0;
	weezyk = 0;
	eleepod = 0;
	beeboorat = 0;
	zeex = 0;
	rubbox = 0;
	nymbos_total = 0;
	phlegma_total = 0;
	heroin_total = 0;
	shrub_total = 0;
	poponka_total = 0;
	toxick_total = 0;
	theif = 0;
	theif_on_world = 0;
	cirt_bad = -1;
	cirt_good = -1;
	dolly = 0;
	//	beeb = 0;
	mechos_variant = 0;
	mechos_type = 0;
	vanger_kill = 0;
	key = 0;
	leepuringa = 0;
	protractor = 0;
	mechanic_messiah = 0;
	boot_sector = 0;
	peelot = 0;
	spummy = 0;
	fun83 = 0;
	earth_unable = 0;
	last_game_type = 0;
	luck = 15;
	dominance = 0;
	palochka = 0;
	pipka = 0;
	nobool = 0;
	boorawchick = 0;
	pereponka = 0;
	zeefick = 0;
	add_luck = 0;
	add_dominance = 0;
	dolly_cycle = -1;
	rubbox_count = 0;
	thief_leepuringa = 0;
	thief_palochka = 0;
	thief_pipka = 0;
	thief_nobool = 0;
	thief_boorawchick = 0;
	thief_pereponka = 0;
	thief_zeefick = 0;
	passagerOk = 0;
	nymbos_bonus = 1;
	phlegma_bonus = 1;
	heroin_bonus = 1;
	shrub_bonus = 1;
	poponka_bonus = 1;
	toxick_bonus = 1;
	BoorawchickGoHimself = 0;
	unik_poponka = 0;

	nymbos_buy = 0;
	phlegma_buy = 0;
	heroin_buy = 0;
	shrub_buy = 0;
	poponka_buy = 0;
	toxick_buy = 0;
}

void uvsGamerResult::LocalInit(void) {
	game_result = 0;
	game_total = 0;
	dead_eleech = 0;
	dead_eleech_now = 0;
	dead_weezyk = 0;
	get_eleech = 0;
	get_weezyk = 0;
	eleech = 0;
	/*	nymbos = 0;
		phlegma = 0;
		heroin = 0;
		shrub = 0;
		poponka = 0;
		toxick = 0;*/
	pipetka = 0;
	kernoboo = 0;
	weezyk = 0;
	eleepod = 0;
	beeboorat = 0;
	zeex = 0;
	rubbox = 0;
	theif = 0;
	cirt_bad = -1;
	cirt_good = -1;
	dolly = 0;
	vanger_kill = 0;
	leepuringa = 0;
	protractor = 0;
	palochka = 0;
	pipka = 0;
	nobool = 0;
	boorawchick = 0;
	pereponka = 0;
	zeefick = 0;
	last_game_type = 0;
}

void uvsGamerResult::Save(XStream &pfile) {
	pfile < game_result;
	pfile < game_total;
	pfile < game_elr_result;
	pfile < game_ker_result;
	pfile < game_pip_result;
	pfile < game_zyk_result;
	pfile < dead_eleech;
	pfile < dead_eleech_now;
	pfile < dead_weezyk;
	pfile < get_eleech;
	pfile < get_weezyk;
	pfile < eleech;
	pfile < nymbos;
	pfile < phlegma;
	pfile < heroin;
	pfile < shrub;
	pfile < poponka;
	pfile < toxick;
	pfile < pipetka;
	pfile < kernoboo;
	pfile < weezyk;
	pfile < eleepod;
	pfile < beeboorat;
	pfile < zeex;
	pfile < rubbox;
	pfile < nymbos_total;
	pfile < phlegma_total;
	pfile < heroin_total;
	pfile < shrub_total;
	pfile < poponka_total;
	pfile < toxick_total;
	pfile < theif;
	pfile < theif_on_world;
	pfile < cirt_bad;
	pfile < cirt_good;
	pfile < dolly;
	//	pfile <  beeb;
	pfile < mechos_variant;
	pfile < mechos_type;
	pfile < vanger_kill;
	pfile < key;
	pfile < leepuringa;
	pfile < earth_unable;
	pfile < last_game_type;
	pfile < luck;
	pfile < dominance;
	pfile < palochka;
	pfile < pipka;
	pfile < nobool;
	pfile < boorawchick;
	pfile < pereponka;
	pfile < zeefick;
	pfile < protractor;
	pfile < mechanic_messiah;
	pfile < boot_sector;
	pfile < peelot;
	pfile < spummy;
	pfile < fun83;
	pfile < add_luck;
	pfile < add_dominance;
	pfile < dolly_cycle;
	pfile < rubbox_count;
	pfile < thief_leepuringa;
	pfile < thief_palochka;
	pfile < thief_pipka;
	pfile < thief_nobool;
	pfile < thief_boorawchick;
	pfile < thief_pereponka;
	pfile < thief_zeefick;
	pfile < passagerOk;
	pfile < nymbos_bonus;
	pfile < phlegma_bonus;
	pfile < heroin_bonus;
	pfile < shrub_bonus;
	pfile < poponka_bonus;
	pfile < toxick_bonus;
	pfile < BoorawchickGoHimself;
	pfile < unik_poponka;

	for (int i = 0; i < (100 - 32); i++)
		pfile < int(0);
}

void uvsGamerResult::Load(XStream &pfile) {
	pfile > game_result;
	pfile > game_total;
	pfile > game_elr_result;

	if (game_elr_result < 0)
		game_elr_result = 200;
	if (game_elr_result > 1000)
		game_elr_result = 1000;

	pfile > game_ker_result;

	if (game_ker_result < 0)
		game_ker_result = 200;
	if (game_ker_result > 1000)
		game_ker_result = 1000;

	pfile > game_pip_result;

	if (game_pip_result < 0)
		game_pip_result = 200;
	if (game_pip_result > 1000)
		game_pip_result = 1000;

	pfile > game_zyk_result;

	if (game_zyk_result < 0)
		game_zyk_result = 200;
	if (game_zyk_result > 1000)
		game_zyk_result = 1000;

	pfile > dead_eleech;
	pfile > dead_eleech_now;
	pfile > dead_weezyk;
	pfile > get_eleech;
	pfile > get_weezyk;
	pfile > eleech;
	pfile > nymbos;
	pfile > phlegma;
	pfile > heroin;
	pfile > shrub;
	pfile > poponka;
	pfile > toxick;
	pfile > pipetka;
	pfile > kernoboo;
	pfile > weezyk;
	pfile > eleepod;
	pfile > beeboorat;
	pfile > zeex;
	pfile > rubbox;
	pfile > nymbos_total;
	pfile > phlegma_total;
	pfile > heroin_total;
	pfile > shrub_total;
	pfile > poponka_total;
	pfile > toxick_total;
	pfile > theif;
	pfile > theif_on_world;
	pfile > cirt_bad;
	pfile > cirt_good;
	pfile > dolly;
	//	pfile >  beeb;
	pfile > mechos_variant;
	pfile > mechos_type;
	pfile > vanger_kill;
	pfile > key;
	pfile > leepuringa;
	pfile > earth_unable;
	pfile > last_game_type;
	pfile > luck;
	pfile > dominance;
	pfile > palochka;
	pfile > pipka;
	pfile > nobool;
	pfile > boorawchick;
	pfile > pereponka;
	pfile > zeefick;
	pfile > protractor;
	pfile > mechanic_messiah;
	pfile > boot_sector;
	pfile > peelot;
	pfile > spummy;
	pfile > fun83;
	pfile > add_luck;
	pfile > add_dominance;
	pfile > dolly_cycle;
	pfile > rubbox_count;
	pfile > thief_leepuringa;
	pfile > thief_palochka;
	pfile > thief_pipka;
	pfile > thief_nobool;
	pfile > thief_boorawchick;
	pfile > thief_pereponka;
	pfile > thief_zeefick;
	pfile > passagerOk;
	pfile > nymbos_bonus;
	pfile > phlegma_bonus;
	pfile > heroin_bonus;
	pfile > shrub_bonus;
	pfile > poponka_bonus;
	pfile > toxick_bonus;
	pfile > BoorawchickGoHimself;
	pfile > unik_poponka;

	int local;
	for (int i = 0; i < (100 - 32); i++)
		pfile > local;
}

#ifndef _ROAD_
void AVIclose(void *) {}
#endif

extern int ChangeWorldSkipQuant;

void uvsPrepareQuant(void) {
	if (!ChangeWorldSkipQuant)
		GeneralSystemClose();

	vangers::legacy::gamer()->prepare_shop(1);

	MLReset();
	vMap->release();

	// status = UVS_VANGER_STATUS::IN_SHOP;
	int lastWorld = vangers::legacy::current_world();
	vangers::legacy::current_world() = -1;

	if (vangers::legacy::gamer_result().game_result) {
		WaitEndGameInTown(lastWorld);
	}

	uvsChangeRaiting();

	vangers::legacy::current_world() = lastWorld;
	if (vangers::legacy::gamer()->Pworld->escTmax) {
		vangers::legacy::current_cycle() = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->currentStage;

		if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
			vangers::legacy::current_world_unable() = 1;
		else
			vangers::legacy::current_world_unable() = 0;
	} else {
		vangers::legacy::current_cycle() = 0;
		vangers::legacy::current_world_unable() = 0;
	}
}

extern int GeneralSystemSkip;

void uvsCloseQuant(void) {
	// if (!uvsTownName){
	LoadingMessage(1);
	//		WorldTable[CurrentWorld] -> updateCrypt();
	GeneralSystemSkip = 1;
	//} else {
	//	GeneralSystemSkip = 0;
	//}

	GeneralMapReload = 1;
	GeneralSystemOpen();

	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		vangers::legacy::current_cycle() = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->Pbunch->currentStage;
		if (vangers::legacy::gamer()->Pworld->escT[0]->Pbunch->status == UVS_BUNCH_STATUS::UNABLE)
			vangers::legacy::current_world_unable() = 1;
		else
			vangers::legacy::current_world_unable() = 0;
	} else {
		vangers::legacy::current_cycle() = 0;
		vangers::legacy::current_world_unable() = 0;
	}

	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax) {
		vangers::legacy::world_pal_current() = vangers::legacy::current_cycle();
		CloseBunchPal();
		memcpy(vangers::legacy::act_int_pal(), vangers::legacy::world_pal_data()[vangers::legacy::world_pal_current()], 768);
		memcpy(vangers::legacy::palbuf(), vangers::legacy::act_int_pal(), 768);
		memcpy(vangers::legacy::palbuf_org(), vangers::legacy::act_int_pal(), 768);
		memcpy(vangers::legacy::palbuf_src(), vangers::legacy::act_int_pal(), 768);
		light_modulation = WorldLightParam[vangers::legacy::current_world()][vangers::legacy::world_pal_current()];
	}

	vangers::legacy::gamer()->get_shop(1);

	if (vangers::legacy::world_table()[vangers::legacy::current_world()]->escTmax)
		vangers::legacy::cur_location_name() = vangers::legacy::world_table()[vangers::legacy::current_world()]->escT[0]->name;
	else
		vangers::legacy::cur_location_name() = "";

	if (!uvsTownName) {
		uvsRestoreVanger();
	} else {
		uvsTownName = NULL;
	}
}

void uvsMechosSave(XStream &fin) {
	int i;

	for (i = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR; i < vangers::legacy::max_mechos_type(); i++)
		fin < vangers::legacy::mechos_table()[i]->constractor;

	for (i = 0; i < vangers::legacy::max_mechos_type(); i++) {
		fin < vangers::legacy::mechos_table()[i]->gamer_use;
		fin < vangers::legacy::mechos_table()[i]->gamer_kill;
	}

	for (i = 0; i < vangers::legacy::max_item_type(); i++)
		fin < vangers::legacy::item_table()[i]->gamer_use;
}

void uvsMechosLoad(XStream &fout) {
	int i;

	for (i = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR; i < vangers::legacy::max_mechos_type(); i++)
		fout > vangers::legacy::mechos_table()[i]->constractor;

	for (i = 0; i < vangers::legacy::max_mechos_type(); i++) {
		fout > vangers::legacy::mechos_table()[i]->gamer_use;
		fout > vangers::legacy::mechos_table()[i]->gamer_kill;
	}

	if (uvsLoadVersion > 0) {
		for (i = 0; i < vangers::legacy::max_item_type(); i++)
			fout > vangers::legacy::item_table()[i]->gamer_use;
	} else {
		for (i = 0; i < 64; i++)
			fout > vangers::legacy::item_table()[i]->gamer_use;
	}
}

void uvsMechos::sort(void) {
	status &= UVS_MECHOS_USED::USES;
	if (type < MAX_MECHOS_MAIN) {
		if (vangers::legacy::mechos_table()[type]->type == UVS_CAR_TYPE::ATW ||
			vangers::legacy::mechos_table()[type]->type == UVS_CAR_TYPE::TRACK ||
			vangers::legacy::mechos_table()[type]->type == UVS_CAR_TYPE::MICROBUS) {
			status |= UVS_MECHOS_USED::KILLER;
			status |= UVS_MECHOS_USED::CARAVAN;
		}

		status |= UVS_MECHOS_USED::RACE;
		status |= UVS_MECHOS_USED::HARVEST;
	}
}

void uvsCreateNewCrypt(int x, int y, int z, int type, int iWorld) {
	//	(new uvsCrypt(x, y, z, type)) -> link(WorldTable[iWorld] -> Pcrypt);
}

void uvsCreateNewItem(int x, int y, int z, int type, int iWorld) {
	(new uvsItem(x, y, z, type))->link(vangers::legacy::world_table()[iWorld]->Pitem);
}

void uvsCreateItem_in_Crypt(void) {
	/*		WorldTable[CurrentWorld] -> getItemFromCrypt(UVS_CRYPT::DEVICE);
			WorldTable[CurrentWorld] -> getItemFromCrypt(UVS_CRYPT::AMMO);
			WorldTable[CurrentWorld] -> getItemFromCrypt(UVS_CRYPT::ARMO_LIGHT);
			WorldTable[CurrentWorld] -> getItemFromCrypt(UVS_CRYPT::ARMO_HEAVY);*/
}

int uvsCatchDolly(uvsDolly *pd) {
	uvsElement *p = ETail;
	uvsVanger *v;
	uvsOrder *ord;

	while (p) {
		if (p->type == UVS_OBJECT::VANGER) {
			v = (uvsVanger *)p;
			if (v->shape != UVS_VANGER_SHAPE::GAMER) {
				ord = v->orderT;

				while (ord->target == UVS_TARGET::PASSAGE)
					ord++;

				if (ord->Ptarget == ((uvsTarget *)(pd)))
					v->go_to_GAMER();
			} //  end if
		} //  end if
		p = p->enext;
	} //  end while
	pd->status = UVS_DOLLY_STATUS::CATCH;
	SOUND_LARVA()

	vangers::legacy::world_table()[pd->biosNindex]->escT[0]->Pbunch->status |= (int)UVS_BUNCH_STATUS::KILL_GAMER;

#ifdef STAND_REPORT
	stand < vangers::legacy::con_timer().GetTime();
	stand < "  Catch Dolly " <= pd->gIndex < " from world " < pd->Pworld->name < "\n";
#endif

	return pd->gIndex;
}

int uvsFreeDolly(int _x, int _y, int _index_) {
	listElem *pd = DollyTail;

	while (pd) {
		if (((uvsDolly *)pd)->gIndex == _index_) {
			if (vangers::legacy::current_world() > 3) {
				//				((uvsDolly*)pd) -> status = UVS_DOLLY_STATUS::UNABLE;
				((uvsDolly *)pd)->status = 0;
				uvsCheckKronIventTabuTask(UVS_KRON_EVENT::KILL_DOLLY, ((uvsDolly *)pd)->biosNindex);
			} else
				((uvsDolly *)pd)->status = 0;

			((uvsDolly *)pd)->Pworld = vangers::legacy::world_table()[vangers::legacy::current_world()];
			((uvsDolly *)pd)->pos_x = _x;
			((uvsDolly *)pd)->pos_y = _y;
			((uvsDolly *)pd)->setSpeed();

#ifdef STAND_REPORT
			stand < vangers::legacy::con_timer().GetTime();
			stand < "  Free Dolly " <= ((uvsDolly *)pd)->gIndex < " in world " <
				vangers::legacy::world_table()[vangers::legacy::current_world()]->name < "\n";
#endif
			vangers::legacy::gamer_result().luck -= 10;
			ShowLuckMessage(-10);
			if (vangers::legacy::gamer_result().luck < 0)
				vangers::legacy::gamer_result().luck = 0;
			return 0;
		}
		pd = pd->next;
	}

	ErrH.Abort("uvsFreeDolly : dont find dolly");
	return 0;
}

int uvsgetDGdata(int code) {
	switch (code) {
	case DG_EXTERNS::INV_UNIQUE_POPONKA:
		return vangers::legacy::gamer_result().unik_poponka;
		break;
	case DG_EXTERNS::ELR_RESULT:
		//			if (GamerResult.get_eleech)
		return vangers::legacy::gamer_result().game_result;
		//			else
		//				return 0;
		break;
	case DG_EXTERNS::ELR_TOTAL:
		return (vangers::legacy::gamer_result().game_total);
		break;
	case DG_EXTERNS::ELR_RATING:
		return (vangers::legacy::gamer_result().game_elr_result);
		break;
	case DG_EXTERNS::KER_RESULT:
		return vangers::legacy::gamer_result().game_result;
		break;
	case DG_EXTERNS::KER_TOTAL:
		return (vangers::legacy::gamer_result().game_total);
		break;
	case DG_EXTERNS::KER_RATING:
		return (vangers::legacy::gamer_result().game_ker_result);
		break;
	case DG_EXTERNS::PIP_RESULT:
		return vangers::legacy::gamer_result().game_result;
		break;
	case DG_EXTERNS::PIP_TOTAL:
		return (vangers::legacy::gamer_result().game_total);
		break;
	case DG_EXTERNS::PIP_RATING:
		return (vangers::legacy::gamer_result().game_pip_result);
		break;
	case DG_EXTERNS::ZYK_RESULT:
		return vangers::legacy::gamer_result().game_result;
		break;
	case DG_EXTERNS::ZYK_TOTAL:
		return (vangers::legacy::gamer_result().game_total);
		break;
	case DG_EXTERNS::ZYK_RATING:
		return (vangers::legacy::gamer_result().game_zyk_result);
		break;
	case DG_EXTERNS::INV_BAD_CIRT:
		return (vangers::legacy::gamer_result().cirt_bad);
		break;
	case DG_EXTERNS::INV_GOOD_CIRT:
		return (vangers::legacy::gamer_result().cirt_good);
		break;
	case DG_EXTERNS::INV_NYMBOS:
		return (vangers::legacy::gamer_result().nymbos);
		break;
	case DG_EXTERNS::INV_PHLEGMA:
		return (vangers::legacy::gamer_result().phlegma);
		break;
	case DG_EXTERNS::INV_HEROIN:
		return (vangers::legacy::gamer_result().heroin);
		break;
	case DG_EXTERNS::INV_SHRUB:
		return (vangers::legacy::gamer_result().shrub);
		break;
	case DG_EXTERNS::INV_POPONKA:
		return (vangers::legacy::gamer_result().poponka);
		break;
	case DG_EXTERNS::INV_TOXICK:
		return (vangers::legacy::gamer_result().toxick);
		break;
	case DG_EXTERNS::INV_PIPETKA:
		return (vangers::legacy::gamer_result().pipetka);
		break;
	case DG_EXTERNS::INV_KERNOBOO:
		return (vangers::legacy::gamer_result().kernoboo);
		break;
	case DG_EXTERNS::INV_WEEZYK:
		return (vangers::legacy::gamer_result().weezyk);
		break;
	case DG_EXTERNS::INV_ELEECH:
		return (vangers::legacy::gamer_result().eleech);
		break;
	case DG_EXTERNS::INV_DEAD_ELEECH:
		return (vangers::legacy::gamer_result().dead_eleech_now);
		break;
	case DG_EXTERNS::INV_RUBBOX:
		return (vangers::legacy::gamer_result().rubbox);
		break;
	case DG_EXTERNS::KILLED_VANGERS:
		return (vangers::legacy::gamer_result().vanger_kill);
		break;
	case DG_EXTERNS::MECHOS_CHANGED:
		return (vangers::legacy::gamer_result().mechos_variant);
		break;
	case DG_EXTERNS::MECHOS_TYPE:
		return (vangers::legacy::gamer_result().mechos_type);
		break;
	case DG_EXTERNS::NYMBOS_DELIVERY:
		return (vangers::legacy::gamer_result().nymbos_total);
		break;
	case DG_EXTERNS::PHLEGMA_DELIVERY:
		return (vangers::legacy::gamer_result().phlegma_total);
		break;
	case DG_EXTERNS::HEROIN_DELIVERY:
		return (vangers::legacy::gamer_result().heroin_total);
		break;
	case DG_EXTERNS::SHRUB_DELIVERY:
		return (vangers::legacy::gamer_result().shrub_total);
		break;
	case DG_EXTERNS::POPONKA_DELIVERY:
		return (vangers::legacy::gamer_result().poponka_total);
		break;
	case DG_EXTERNS::TOXICK_DELIVERY:
		return (vangers::legacy::gamer_result().toxick_total);
		break;
	case DG_EXTERNS::NYMBOS_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().nymbos_total, vangers::legacy::gamer_result().nymbos_bonus);
		break;
	case DG_EXTERNS::PHLEGMA_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().phlegma_total, vangers::legacy::gamer_result().phlegma_bonus);
		break;
	case DG_EXTERNS::HEROIN_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().heroin_total, vangers::legacy::gamer_result().heroin_bonus);
		break;
	case DG_EXTERNS::SHRUB_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().shrub_total, vangers::legacy::gamer_result().shrub_bonus);
		break;
	case DG_EXTERNS::POPONKA_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().poponka_total, vangers::legacy::gamer_result().poponka_bonus);
		break;
	case DG_EXTERNS::TOXICK_BONUS:
		return vangers::core::GoodsBonusReady(vangers::legacy::gamer_result().toxick_total, vangers::legacy::gamer_result().toxick_bonus);
		break;
	case DG_EXTERNS::CYCLE:
		return (vangers::legacy::current_cycle());
		break;
	case DG_EXTERNS::BEEBS:
		return (aciGetCurCredits());
		break;
	case DG_EXTERNS::WEEZYK_ASSIGNMENT:
		return (vangers::legacy::gamer_result().get_weezyk);
		break;
	case DG_EXTERNS::INV_BAD_LARVA:
		return (vangers::legacy::gamer_result().dolly == UVS_DOLLY_TYPE::ALIEN);
		break;
	case DG_EXTERNS::LARVA_CYCLE:
		return (vangers::legacy::gamer_result().dolly_cycle);
		break;
	case DG_EXTERNS::INV_GOOD_LARVA:
		return (vangers::legacy::gamer_result().dolly == UVS_DOLLY_TYPE::OWN);
		break;
	case DG_EXTERNS::LUCK:
		if (vangers::legacy::gamer_result().luck + vangers::legacy::gamer_result().add_luck > 100)
			return 100;
		if (vangers::legacy::gamer_result().luck + vangers::legacy::gamer_result().add_luck < 0)
			return 0;
		return (vangers::legacy::gamer_result().luck + vangers::legacy::gamer_result().add_luck);
		break;
	case DG_EXTERNS::INV_MESSIAH:
		if (vangers::legacy::kron_active())
			return CheckThreallMessiah();
		else
			return (vangers::legacy::gamer_result().mechanic_messiah);
		break;
	case DG_EXTERNS::INV_ELEEPOD:
		return (vangers::legacy::gamer_result().eleepod);
		break;
	case DG_EXTERNS::INV_BEEBOORAT:
		return (vangers::legacy::gamer_result().beeboorat);
		break;
	case DG_EXTERNS::INV_ZEEX:
		return (vangers::legacy::gamer_result().zeex);
		break;
	case DG_EXTERNS::INV_LEEPURINGA:
		return (vangers::legacy::gamer_result().leepuringa);
		break;
	case DG_EXTERNS::INV_PALOCHKA:
		return (vangers::legacy::gamer_result().palochka);
		break;
	case DG_EXTERNS::INV_BOORAWCHICK:
		return (vangers::legacy::gamer_result().boorawchick);
		break;
	case DG_EXTERNS::INV_NOBOOL:
		return (vangers::legacy::gamer_result().nobool);
		break;
	case DG_EXTERNS::INV_PIPKA:
		return (vangers::legacy::gamer_result().pipka);
		break;
	case DG_EXTERNS::INV_PEREPONKA:
		return (vangers::legacy::gamer_result().pereponka);
		break;
	case DG_EXTERNS::INV_ZEEFICK:
		return (vangers::legacy::gamer_result().zeefick);
		break;
	case DG_EXTERNS::INV_PROTRACTOR:
		return (vangers::legacy::gamer_result().protractor);
		break;
	case DG_EXTERNS::INV_FUNCTION83:
		return (vangers::legacy::gamer_result().fun83);
		break;
	case DG_EXTERNS::INV_BOOTSECTOR:
		return (vangers::legacy::gamer_result().boot_sector);
		break;
	case DG_EXTERNS::INV_PEELOT:
		return (vangers::legacy::gamer_result().peelot);
		break;
	case DG_EXTERNS::INV_SPUMMY:
		return (vangers::legacy::gamer_result().spummy);
		break;
	case DG_EXTERNS::DOMINANCE:
		if (vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance > 100)
			return 100;
		if (vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance < -100)
			return -100;
		return (vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance);
		break;
	case DG_EXTERNS::TABUTASKS:
		return (vangers::legacy::gamer()->GoodTabuTask());
		break;
	case DG_EXTERNS::FRESH_TABUTASKS:
		return (vangers::legacy::gamer()->newGoodTabuTask());
		break;
	case DG_EXTERNS::WTABUTASKS:
		return (vangers::legacy::gamer()->GoodWorldTabuTask());
		break;
	case DG_EXTERNS::CIRT_DELIVERY:
		return (vangers::legacy::gamer()->CirtDelivery());
		break;
	case DG_EXTERNS::THIEF_LEEPURINGA:
		return (vangers::legacy::gamer_result().thief_leepuringa);
		break;
	case DG_EXTERNS::THIEF_PALOCHKA:
		return (vangers::legacy::gamer_result().thief_palochka);
		break;
	case DG_EXTERNS::THIEF_BOORAWCHICK:
		return (vangers::legacy::gamer_result().thief_boorawchick);
		break;
	case DG_EXTERNS::THIEF_NOBOOL:
		return (vangers::legacy::gamer_result().thief_nobool);
		break;
	case DG_EXTERNS::THIEF_PIPKA:
		return (vangers::legacy::gamer_result().thief_pipka);
		break;
	case DG_EXTERNS::THIEF_PEREPONKA:
		return (vangers::legacy::gamer_result().thief_pereponka);
		break;
	case DG_EXTERNS::THIEF_ZEEFICK:
		return (vangers::legacy::gamer_result().thief_zeefick);
		break;
	case DG_EXTERNS::TRUE_PASSENGER:
		return vangers::legacy::gamer_result().passagerOk;
		break;
	case DG_EXTERNS::HERE_LEEPURINGA:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::LEEPURINGA, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::LEEPURINGA, 0)
		);
		break;
	case DG_EXTERNS::HERE_PALOCHKA:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PALOCHKA, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PALOCHKA, 0)
		);
		break;
	case DG_EXTERNS::HERE_BOORAWCHICK:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::BOORAWCHICK, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::BOORAWCHICK, 0)
		);
		break;
	case DG_EXTERNS::HERE_NOBOOL:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::NOBOOL, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::NOBOOL, 0)
		);
		break;
	case DG_EXTERNS::HERE_PIPKA:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PIPKA, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PIPKA, 0)
		);
		break;
	case DG_EXTERNS::HERE_PEREPONKA:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PEREPONKA, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::PEREPONKA, 0)
		);
		break;
	case DG_EXTERNS::HERE_ZEEFICK:
		return (
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::ZEEFICK, uvsTreasureInShop) ||
			uvsReturnTreasureStatus(UVS_ITEM_TYPE::ZEEFICK, 0)
		);
		break;
	case DG_EXTERNS::BOORAWCHICK_RETURN:
		return vangers::legacy::gamer_result().BoorawchickGoHimself;
		break;
	case DG_EXTERNS::ZIGGER_ZAGGER:
		return (vangers::legacy::mechos_table()[19]->constractor == 1 || vangers::legacy::mechos_table()[19]->constractor == 3);
		break;
	case DG_EXTERNS::CART:
		return (vangers::legacy::mechos_table()[19]->constractor == 2 || vangers::legacy::mechos_table()[19]->constractor == 3);
		break;
	case DG_EXTERNS::PUT_PUT:
		return (vangers::legacy::mechos_table()[20]->constractor == 1 || vangers::legacy::mechos_table()[20]->constractor == 3);
		break;
	case DG_EXTERNS::BOX:
		return (vangers::legacy::mechos_table()[20]->constractor == 2 || vangers::legacy::mechos_table()[20]->constractor == 3);
		break;
	case DG_EXTERNS::RATTLE:
		return (vangers::legacy::mechos_table()[21]->constractor == 1 || vangers::legacy::mechos_table()[21]->constractor == 3);
		break;
	case DG_EXTERNS::HEAVY_IRON:
		return (vangers::legacy::mechos_table()[21]->constractor == 2 || vangers::legacy::mechos_table()[21]->constractor == 3);
		break;
	case DG_EXTERNS::STAR:
		return (vangers::legacy::mechos_table()[22]->constractor == 1 || vangers::legacy::mechos_table()[22]->constractor == 3);
		break;
	case DG_EXTERNS::WHIZZER:
		return (vangers::legacy::mechos_table()[22]->constractor == 2 || vangers::legacy::mechos_table()[22]->constractor == 3);
		break;
	case DG_EXTERNS::HUSKER:
		return (vangers::legacy::mechos_table()[23]->constractor == 1 || vangers::legacy::mechos_table()[23]->constractor == 3);
		break;
	case DG_EXTERNS::COGGED_WIDGET:
		return (vangers::legacy::mechos_table()[23]->constractor == 2 || vangers::legacy::mechos_table()[23]->constractor == 3);
		break;
	} // end switrh
	return 0;
}

void uvsMakeGamerFromSlave(uvsVanger *pv) {
	pv->shape = UVS_VANGER_SHAPE::GAMER;
	pv->status = UVS_VANGER_STATUS::MOVE_TO_MECHOS;
	pv->Pworld = vangers::legacy::gamer()->Pworld;

	vangers::legacy::gamer()->shape = UVS_VANGER_SHAPE::GAMER_SLAVE;
	vangers::legacy::gamer()->status = UVS_VANGER_STATUS::MOVEMENT;
	vangers::legacy::gamer()->gIndex = pv->gIndex;
	pv->gIndex = 0;
	vangers::legacy::gamer() = pv;
}

uvsVanger *uvsMakeNewGamerInEscave(uvsEscave *pe, int what) {
	uvsElement *p = ETail;
	uvsVanger *v;
	uvsMechos *pm;
	listElem *pl;

	//	FreeMechosList(GGamerList);

	while (p) {
		if (p->type == UVS_OBJECT::VANGER) {
			v = (uvsVanger *)p;
			if (v->status == UVS_VANGER_STATUS::ESCAVE_SLEEPING ||
				v->status == UVS_VANGER_STATUS::SPOT_SLEEPING) {
				if (what) {
					v->locTimer = 1;
					v->shape = UVS_VANGER_SHAPE::GAMER;
					v->status = UVS_VANGER_STATUS::SHOPPING;

					v->Pescave = pe;
					v->Pspot = NULL;
					v->Pworld = pe->Pworld;

					vangers::legacy::gamer()->shape = UVS_VANGER_SHAPE::GAMER_SLAVE;
					vangers::legacy::gamer()->gIndex = v->gIndex;
					v->gIndex = 0;
					vangers::legacy::gamer() = v;
				} else
					pe->Pshop->sellMechos(vangers::legacy::gamer()->Pmechos);

				pm = (uvsMechos *)pe->Pshop->Pmechos;
				pl = pe->Pshop->Pmechos->next;

				while (pl) {
					if (vangers::legacy::mechos_table()[pm->type]->price >
						vangers::legacy::mechos_table()[((uvsMechos *)pl)->type]->price)
						pm = (uvsMechos *)pl;
					pl = pl->next;
				}

				if (((listElem *)pm) == pe->Pshop->Pmechos) {
					pe->Pshop->Pmechos = pe->Pshop->Pmechos->next;
					if (pe->Pshop->Pmechos)
						pe->Pshop->Pmechos->prev = pm->prev;
				} else {
					if (pm->next)
						pm->next->prev = pm->prev;
					else
						pe->Pshop->Pmechos->prev = pm->prev;
					pm->prev->next = pm->next;
				}

				pm->type = RND(MAX_MECHOS_RAFFA) + MAX_MECHOS_MAIN;
				vangers::legacy::gamer()->Pmechos = pm;
				if (!vangers::legacy::gamer()->Pmechos)
					ErrH.Abort("uvsMakeNewGamer :: dont have any mechos in shop");

				//				aciCurCredits -= uvsMechosTable[pm -> type] -> price;

				//				if (aciCurCredits < 0)
				//					aciCurCredits = 0;

				if (what) {
					//					aciCurCredits -= uvsMechosTable[pm -> type] -> price;
					/*					if (!Gamer -> addItem(new uvsItem(UVS_ITEM_TYPE::SECTOR)))
											ErrH.Abort("uvsMakeNewGamerInEscave : dont add
					   artifact");*/
				}
				if (aciGetCurCredits() < 0)
					aciUpdateCurCredits(0);
				return vangers::legacy::gamer();
			} //  if status
		} //  end if vanger
		p = p->enext;
	} //  end while
	ErrH.Abort("uvsMakeNewGamer :: dont find free vanger");
	return NULL;
}

/*
void uvsMakeMechosSlaveList(void){
	listElem* pb = NULL;
	uvsElement* p = ETail;
	uvsVanger* v;

	while(p){
		if(p -> type == UVS_OBJECT::VANGER ){
			v = (uvsVanger*)p;
			if ( v -> shape == UVS_VANGER_SHAPE::GAMER_SLAVE && v -> Pworld ==
WorldTable[CurrentWorld] ){ (new uvsMechosList(uvsMechosType_to_AciInt(v -> Pmechos -> type), v)) ->
link(pb);
			}//  end if shape
		}//  end if vanger
		p = p -> enext;
	}//  end while

	if (WorldTable[CurrentWorld] -> escTmax){
		(new uvsMechosList(-1, NULL)) -> link(pb);
		aci_curLocationName = WorldTable[CurrentWorld] -> escT[0] -> name;
	}

	GGamerList = (uvsMechosList*)pb;
}
*/

void uvsChangeRaiting(void) {
	const vangers::core::GameReward reward =
		vangers::core::GameResultReward(vangers::legacy::gamer_result().last_game_type, vangers::legacy::gamer_result().game_result);

	switch (vangers::legacy::gamer_result().last_game_type) {
	case UVS_GAME_ID::ELEECH:
		vangers::legacy::gamer_result().game_elr_result += reward.rating;
		break;
	case UVS_GAME_ID::PIPETKA:
		vangers::legacy::gamer_result().game_pip_result += reward.rating;
		break;
	case UVS_GAME_ID::KERNOBOO:
		vangers::legacy::gamer_result().game_ker_result += reward.rating;
		break;
	case UVS_GAME_ID::WEEZYK:
		vangers::legacy::gamer_result().game_zyk_result += reward.rating;
		break;
	}
	if (reward.credits != 0) {
		aciUpdateCurCredits(aciGetCurCredits() + reward.credits);
	}
}

void uvsSetTownName(const char *_name_) {
	uvsTownName = _name_;
}

int uvsGenerateItemForCrypt(int type) {
	int itype, icount;

	auto size_of = [](int item_type) {
		if (item_type < 0 || item_type >= vangers::legacy::max_item_type() || vangers::legacy::item_table() == nullptr ||
			vangers::legacy::item_table()[item_type] == nullptr) {
			return 0;
		}
		return static_cast<int>(vangers::legacy::item_table()[item_type]->size);
	};
	auto next_roll = [&icount]() { return static_cast<int>(RND(icount)); };

	switch (type) {
	case UVS_CRYPT::DEVICE:
		itype = UVS_ITEM_TYPE::AMPUTATOR;
		icount = UVS_ITEM_TYPE::MECHOSCOPE + 1 - itype;
		return vangers::core::SelectCryptItem(
			vangers::core::CryptItemCategory::Device, itype, icount, size_of, next_roll
		);
	case UVS_CRYPT::ARMO_LIGHT:
		itype = UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT;
		icount = UVS_ITEM_TYPE::TERMINATOR2 + 1 - itype;
		return vangers::core::SelectCryptItem(
			vangers::core::CryptItemCategory::ArmoLight, itype, icount, size_of, next_roll
		);
	case UVS_CRYPT::ARMO_HEAVY:
		itype = UVS_ITEM_TYPE::MACHOTINE_GUN_LIGHT;
		icount = UVS_ITEM_TYPE::TERMINATOR2 + 1 - itype;
		return vangers::core::SelectCryptItem(
			vangers::core::CryptItemCategory::ArmoHeavy, itype, icount, size_of, next_roll
		);
	case UVS_CRYPT::AMMO:
		itype = UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO0;
		icount = UVS_ITEM_TYPE::GLUEK + 1 - UVS_ITEM_TYPE::SPEETLE_SYSTEM_AMMO0;
		return vangers::core::SelectCryptItem(
			vangers::core::CryptItemCategory::Ammo, itype, icount, size_of, next_roll
		);
	}
	return -1;
}

void uvsDomChangeFromItem(int type, int what, int where) {
	if (where) {
		if (what) {
			if (type == UVS_ITEM_TYPE::LEEPURINGA) {
				vangers::legacy::gamer_result().add_luck += 50;
				ShowLuckMessage(50);
			}
			if (type == UVS_ITEM_TYPE::BOORAWCHICK) {
				vangers::legacy::gamer_result().add_dominance += 50;
				ShowDominanceMessage(50);
			}
			if (type == UVS_ITEM_TYPE::PROTRACTOR) {
				vangers::legacy::gamer_result().add_luck += 20;
				ShowLuckMessage(20);
			}
			if (type == UVS_ITEM_TYPE::MECHANIC_MESSIAH) {
				vangers::legacy::gamer_result().add_dominance += 20;
				ShowDominanceMessage(20);
			}
		} else {
			if (type == UVS_ITEM_TYPE::LEEPURINGA) {
				vangers::legacy::gamer_result().add_luck -= 50;
				ShowLuckMessage(-50);
			}
			if (type == UVS_ITEM_TYPE::BOORAWCHICK) {
				vangers::legacy::gamer_result().add_dominance -= 50;
				ShowDominanceMessage(-50);
			}
			if (type == UVS_ITEM_TYPE::PROTRACTOR) {
				vangers::legacy::gamer_result().add_luck -= 20;
				ShowLuckMessage(-20);
			}
			if (type == UVS_ITEM_TYPE::MECHANIC_MESSIAH) {
				vangers::legacy::gamer_result().add_dominance -= 20;
				ShowDominanceMessage(-20);
			}
		}

		/*		if (GamerResult.dominance > 100) GamerResult.dominance = 100;
				if (GamerResult.luck > 100) GamerResult.luck = 100;

				if (GamerResult.dominance < -100) GamerResult.dominance = -100;
				if (GamerResult.luck < 0 ) GamerResult.luck = 0;*/
	}

	if (what) {
		if (!vangers::legacy::item_table()[type]->gamer_use) {
			vangers::legacy::item_table()[type]->gamer_use = 1;

			switch (vangers::legacy::item_table()[type]->type) {
			case UVS_ITEM_STATUS::ARTIFACT:
				vangers::legacy::gamer_result().dominance += 15;
				ShowDominanceMessage(15);
				if (vangers::legacy::gamer_result().dominance > 100)
					vangers::legacy::gamer_result().dominance = 100;
				break;
			case UVS_ITEM_STATUS::WEAPON:
				vangers::legacy::gamer_result().dominance += 3;
				ShowDominanceMessage(3);
				if (vangers::legacy::gamer_result().dominance > 100)
					vangers::legacy::gamer_result().dominance = 100;
				break;
			case UVS_ITEM_STATUS::DEVICE:
				vangers::legacy::gamer_result().dominance += 3;
				ShowDominanceMessage(3);
				if (vangers::legacy::gamer_result().dominance > 100)
					vangers::legacy::gamer_result().dominance = 100;
				break;
			case UVS_ITEM_STATUS::MECHOS_PART:
				vangers::legacy::gamer_result().dominance += 5;
				ShowDominanceMessage(5);
				if (vangers::legacy::gamer_result().dominance > 100)
					vangers::legacy::gamer_result().dominance = 100;
				break;
			} //  end switch
		} //  end if
	}
}

static void uvsRefreshCompletedTabuTaskSellPrice(uvsActInt *pa) {
	int param2;

	if (!pa)
		return;

	param2 = pa->param2 & 0x0000FFFF;
	pa->sell_price = 0;

	if (!vangers::legacy::gamer())
		return;

	if (vangers::legacy::gamer()->Pescave) {
		if ((vangers::legacy::gamer()->Pescave->TabuTaskID <= param2) &&
			(vangers::legacy::gamer()->Pescave->TabuTaskCount + vangers::legacy::gamer()->Pescave->TabuTaskID > param2))
			pa->sell_price = TabuTable[param2]->cash;
		return;
	}

	if (vangers::legacy::gamer()->Pspot) {
		if ((vangers::legacy::gamer()->Pspot->TabuTaskID <= param2) &&
			(vangers::legacy::gamer()->Pspot->TabuTaskCount + vangers::legacy::gamer()->Pspot->TabuTaskID > param2))
			pa->sell_price = TabuTable[param2]->cash;
	}
}

void uvsChangeGoodsInList(int world) {
	uvsActInt *pa = vangers::legacy::g_gamer();
	if (vangers::legacy::g_gamer()) {
		while (pa) {
			int type = ActInt_to_Item(pa->type);

			if (uvsChangeGoodsParam(type, pa->param1, pa->param2, world)) {
				//				uvs_aciChangeOneItem(pa -> type, uvsSetItemType(type, pa -> param1,
				// pa -> param2), pa);
				uvs_aciChangeOneItem(
					pa->type, uvsSetItemType(type, pa->param1, pa->param2), pa->pos_x, pa->pos_y
				);
				if (uvsSetItemType(type, pa->param1, pa->param2) == TABUTASK_GOOD) {
					SOUND_SUCCESS();
					pa->type = TABUTASK_GOOD;
					uvsRefreshCompletedTabuTaskSellPrice(pa);
				} else {
					SOUND_FAILED();
					pa->type = TABUTASK_BAD;
				}
			}

			pa = (uvsActInt *)(pa->next);
		} //  end while
	} //  end if

	if (vangers::legacy::kron_active())
		ChangeItemData(world);
	uvsWorld *pw = (uvsWorld *)WorldTail;

	while (pw) {
		pw->ChangeGoodsInList(world);
		pw = (uvsWorld *)pw->next;
	}
}

int uvsTagetID(char *s) {
	int i;
	for (i = 0; i < UVS_TARGET::NONE; i++)
		if (!strcmp(s, PrmTargetName[i]))
			return i;

	ErrH.Abort("uvsTabuTask:: Bad Target");
	return -1;
}

int uvsTagetWorkID(char *s) {
	int i;
	for (i = 0; i <= UVS_TABUTASK_WORK::NONE; i++)
		if (!strcmp(s, PrmTargetWorkName[i]))
			return i;

	ErrH.Abort("uvsTabuTask:: Bad Work");
	return -1;
}

uvsTabuTaskType::~uvsTabuTaskType(void) {
	delete[] item;
	delete[] item_count;
	delete[] real_count;
}

uvsTabuTaskType::uvsTabuTaskType(PrmFile *pfile, char *atom) {
	uvsEscave *pe = NULL;
	uvsSpot *ps = NULL;
	int i;

	pe = (uvsEscave *)EscaveTail->seekName(atom);
	ps = (uvsSpot *)SpotTail->seekName(atom);

	if (ps || pe) {
		if (_pe_)
			_pe_->TabuTaskCount = MAX_TABUTASK - _pe_->TabuTaskID;
		if (_ps_)
			_ps_->TabuTaskCount = MAX_TABUTASK - _ps_->TabuTaskID;

		if (pe) {
			pe->TabuTaskID = MAX_TABUTASK;
			_pe_ = pe;
			_ps_ = NULL;
		}

		if (ps) {
			ps->TabuTaskID = MAX_TABUTASK;
			_ps_ = ps;
			_pe_ = NULL;
		}
		atom = pfile->getAtom();
	}

	MAX_TABUTASK++;

	cash = atoi(atom);				//  стоимость
	luck = atoi(pfile->getAtom());	//  параметр удачи
	cycle = atoi(pfile->getAtom()); //  время в циклах

	target = uvsTagetID(pfile->getAtom()); //  тип-обьект задания

	if (target == UVS_TARGET::ESCAVE || target == UVS_TARGET::SPOT) {
		atom = pfile->getAtom();
	}

	work_on_target = uvsTagetWorkID(pfile->getAtom()); //  цель для обьукта
	item_number = atoi(pfile->getAtom());			   //  количество предметов

	item = new int[item_number];
	item_count = new int[item_number];
	real_count = new int[item_number];

	for (i = 0; i < item_number; i++) {
		if (target != UVS_TARGET::VANGERS)
			item[i] = GetItem_as_name(pfile->getAtom()); //  предмет дя задания
		else
			item[i] = atoi(pfile->getAtom());
		item_count[i] = atoi(pfile->getAtom()); //  количество для задания
		real_count[i] = 0;
	}

	status = 0;

	if (target != UVS_TARGET::RACE)
		*real_count = 0;
	else {
		*real_count = atoi(pfile->getAtom());
		param = GetMechos_as_name(pfile->getAtom());
	}

	Ptarget = NULL;

	if (target == UVS_TARGET::ESCAVE) {
		uvsEscave *pe = (uvsEscave *)EscaveTail->seekName(atom);

		if (pe)
			Ptarget = (uvsTarget *)pe;
		else
			ErrH.Abort("uvsTabuTaskType :: Bad Escave Name");
	} else if (target == UVS_TARGET::SPOT) {
		uvsSpot *ps = (uvsSpot *)SpotTail->seekName(atom);

		if (ps)
			Ptarget = (uvsTarget *)ps;
		else
			ErrH.Abort("uvsTabuTaskType :: Bad Spot Name");
	}

	Pworld = (uvsWorld *)WorldTail->seekName(pfile->getAtom());

	if (!Pworld)
		ErrH.Abort("uvsTabuTaskType :: Bad World Name");
	priority = atoi(pfile->getAtom());
}

int uvsTabuTaskType::is_able(void) {
	int i;
	int world = vangers::legacy::gamer()->Pworld->gIndex;
	if ((work_on_target == UVS_TABUTASK_WORK::DELIVER_OR) && (vangers::legacy::mechos_table()[20]->constractor == 3))
		return 0;

	if (target == UVS_TARGET::RACE) {
		for (i = 0; i < item_number; i++)
			if (!uvsCheckItem(item[i]))
				return 0;
	}

	if ((work_on_target == UVS_TABUTASK_WORK::DELIVER_OR ||
			work_on_target == UVS_TABUTASK_WORK::DELIVER_ONE ||
			work_on_target == UVS_TABUTASK_WORK::DELIVER)) {
		for (i = 0; i < item_number; i++)
			if (!uvsCheckItem(item[i]))
				return 0;
	}

	switch (priority) {
	case 1:
		break;
	case 2:
		if (world == 0 && aciWorldLinkExist(0, 1, 0) == 0)
			return 0;
		if (world == 1 && dgD->bStatus < 1)
			return 0;
		if (world == 2 && vangers::legacy::gamer_result().game_zyk_result == 0)
			return 0;
		break;
	case 3:
		if (world == 0 && uvsSecretON() == 0)
			return 0;
		if (world == 1 && dgD->bStatus < 2)
			return 0;
		if (world == 2 && (uvsSecretON() == 0 || vangers::legacy::gamer_result().game_zyk_result == 0))
			return 0;
		break;
	case 4:
		if (world == 0)
			return 0;
		if (world == 1 && (dgD->bStatus < 2 || uvsSecretON() == 0))
			return 0;
		if (world == 2)
			return 0;
		break;
	} //  end switch

	if (Pworld)
		return Pworld->GamerVisit;
	else
		return 1;
}

char *uvsGetLarvaWorld(int n) {
	uvsWorld *Pworld = vangers::legacy::gamer()->Pworld;

	if (Pworld->escTmax) {
		uvsBunch *pb = Pworld->escT[0]->Pbunch;

		return pb->cycleTable[n].Pdolly->Pworld->name;
	} else
		return NULL;
}

uvsPassage *GetPassage(int fromWID, int toWID) {
	uvsWorld *nextW;
	uvsWorld *fromW;

	if (fromWID < 0 || fromWID >= WORLD_MAX || toWID < 0 || toWID >= WORLD_MAX)
		return NULL;

	if (!vangers::legacy::world_table()[fromWID] || !vangers::legacy::world_table()[toWID])
		return NULL;

	if (fromWID == toWID)
		return NULL;

	if (fromWID >= MAIN_WORLD_MAX) {
		if (vangers::legacy::world_table()[fromWID]->pssTmax <= 0 || !vangers::legacy::world_table()[fromWID]->pssT ||
			!vangers::legacy::world_table()[fromWID]->pssT[0])
			return NULL;
		return vangers::legacy::world_table()[fromWID]->pssT[0];
	}

	if (toWID >= MAIN_WORLD_MAX) {
		int lastID = toWID;
		if (vangers::legacy::world_table()[toWID]->pssTmax <= 0 || !vangers::legacy::world_table()[toWID]->pssT ||
			!vangers::legacy::world_table()[toWID]->pssT[0] || !vangers::legacy::world_table()[toWID]->pssT[0]->Poutput)
			return NULL;
		toWID = vangers::legacy::world_table()[toWID]->pssT[0]->Poutput->gIndex;

		if (fromWID == toWID)
			return vangers::legacy::world_table()[fromWID]->getPassage(getWorld(lastID));
		;
	}

	if (toWID < 0 || toWID >= MAIN_WORLD_MAX)
		return NULL;

	unsigned int linkage = ChainMap[toWID + fromWID * MAIN_WORLD_MAX], mI;

	mI = linkage & (0x0000000F);
	nextW = getWorld(mI);

	if (!nextW)
		nextW = getWorld(toWID);
	fromW = getWorld(fromWID);
	if (!fromW || !nextW)
		return NULL;

	return fromW->getPassage(nextW);
}

uvsVanger *FindFreeVanger(void) {
	uvsElement *p = ETail;
	uvsVanger *v;
	while (p) {
		if (p->type == UVS_OBJECT::VANGER && ((uvsVanger *)p)->shape != UVS_VANGER_SHAPE::GAMER) {
			v = (uvsVanger *)p;
			if (v->status == UVS_VANGER_STATUS::SPOT_SLEEPING ||
				v->status == UVS_VANGER_STATUS::ESCAVE_SLEEPING) {
				if (vangers::legacy::gamer()->Pworld->escTmax)
					v->Pworld = vangers::legacy::gamer()->Pworld;
				else
					v->Pworld = vangers::legacy::world_table()[RND(3)];

				v->Pescave = vangers::legacy::gamer()->Pescave;
				v->Pspot = vangers::legacy::gamer()->Pspot;
				v->shape = UVS_VANGER_SHAPE::TABUTASK;

				if (v->Pescave) {
					v->pos_x = v->Pescave->pos_x + 1024;
					v->pos_y = v->Pescave->pos_y + (1 - RND(2)) * 1000;
				} else {
					v->pos_x = v->Pspot->pos_x + 1024;
					v->pos_y = v->Pspot->pos_y + (1 - RND(2)) * 1000;
				}
				v->Pworld->escT[0]->Pshop->sellMechos(v->Pmechos);

				if (!v->Pmechos)
					return NULL;
				return v;
			}
		}
		p = p->enext;
	}
	return NULL;
}

void uvsCheckVangerTabuTask(uvsVanger *pv, int how) {
	int i;

	for (i = 0; i < MAX_TABUTASK; i++) {
		if (TabuTable[i]->status == UVS_TABUTASK_STATUS::ACTIVE) {
			switch (TabuTable[i]->target) {
			case UVS_TARGET::VANGER: {
				const vangers::core::TabutaskVangerDecision decision =
					vangers::core::DecideTabutaskVangerWork(
						static_cast<vangers::core::TabutaskVangerWork>(
							TabuTable[i]->work_on_target
						),
						static_cast<vangers::core::TabutaskHow>(how),
						TabuTable[i]->Ptarget == ((uvsTarget *)pv)
					);
				if (decision.matched) {
					if (decision.bad)
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::BAD);
					if (decision.good)
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
					if (decision.sleep)
						TabuTable[i]->status = UVS_TABUTASK_STATUS::SLEEP;
					if (decision.ok)
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					if (decision.update_town)
						uvsChangeTownTabuTask(i);
					if (decision.bunch_slave)
						pv->shape = UVS_VANGER_SHAPE::BUNCH_SLAVE;
				}
				break;
			}
			case UVS_TARGET::VANGERS:
				if (how == uvsVANGER_KILLED) {
					switch (TabuTable[i]->work_on_target) {
					case UVS_TABUTASK_WORK::KILL:
						int NEEDFlag = *TabuTable[i]->item;
						const int Mask = vangers::core::BuildKillMask(
							pv->status == UVS_VANGER_STATUS::RACE,
							pv->status == UVS_VANGER_STATUS::RACE_HUNTER,
							pv->Pmechos->color,
							vangers::legacy::current_world(),
							vangers::legacy::current_cycle()
						);

						if (vangers::core::KillFlagsMatch(NEEDFlag, Mask)) {
							bool completed = false;
							*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
								*TabuTable[i]->real_count, *TabuTable[i]->item_count, 1, &completed
							);

							if (completed) {
								uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
								uvsChangeTownTabuTask(i);
								TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
							}
						};
						break;
					} //  ens switch
				} //  end if
				break;
			case UVS_TARGET::RAFFA:
				if (vangers::legacy::mechos_table()[pv->Pmechos->type]->type == UVS_CAR_TYPE::RAFFA &&
					how == uvsVANGER_KILLED) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, 1, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					} //  end if

				} //  end if
				break;
			} //  end switch
		} //  end if
	} //  end for i
}

void uvsCheckKronIventTabuTask(int KronType, int KronCount, int MYresult, int MYitem) {
	int i;
	int gamer_mechos_type;
#ifdef TABU_REPORT
	tabu < vangers::legacy::con_timer().GetTime();
	tabu < " Kron Type " <= KronType < "KronCount " <= KronCount < "MYresult " <= MYresult <
		"MYitem " <= MYitem < "\n";
#endif
	if (vangers::legacy::gamer() && vangers::legacy::gamer()->Pmechos)
		gamer_mechos_type = vangers::legacy::gamer()->Pmechos->type;
	else
		gamer_mechos_type = lastMechos;
	for (i = 0; i < MAX_TABUTASK; i++) {
		if (TabuTable[i]->status == UVS_TABUTASK_STATUS::ACTIVE) {
			switch (TabuTable[i]->target) {
			case UVS_TARGET::DOLLY:
				if (KronType == UVS_KRON_EVENT::END_CYCLE) {
					if ((TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::CHANGE_CYCLE) &&
						(i >= vangers::legacy::gamer()->Pescave->TabuTaskID &&
							i < vangers::legacy::gamer()->Pescave->TabuTaskCount + vangers::legacy::gamer()->Pescave->TabuTaskID)) {
						//						if ((*TabuTable[i] -> real_count) == KronCount){
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						*TabuTable[i]->real_count = 0;
						//						}
					} //  end if
				} else if (KronType == UVS_KRON_EVENT::KILL_DOLLY) {
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::KILL) {
						if ((*TabuTable[i]->item_count) == KronCount) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
							uvsChangeTownTabuTask(i);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
							*TabuTable[i]->real_count = 0;
						} //  if
					} //// if
				} //  end fi
				break;
			case UVS_TARGET::BEEB:
				switch (KronType) {
				case UVS_KRON_EVENT::BEEB:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::KILL_BEEB) {
						bool completed = false;
						*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
							*TabuTable[i]->real_count,
							*TabuTable[i]->item_count,
							KronCount,
							&completed
						);

						if (completed) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
							uvsChangeTownTabuTask(i);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						}
					}
					break;
				case UVS_KRON_EVENT::GOLD_BEEB:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::KILL_BEEB ||
						TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::KILL_GOLD_BEEB) {
						bool completed = false;
						*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
							*TabuTable[i]->real_count,
							*TabuTable[i]->item_count,
							KronCount,
							&completed
						);

						if (completed) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
							uvsChangeTownTabuTask(i);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						}
					}
					break;
				} //  end switch
				break;
			case UVS_TARGET::GRIB:
				if (KronType == UVS_KRON_EVENT::GRIB) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::HIVE:
				if (KronType == UVS_KRON_EVENT::HIVE) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::CRYPT:
				if (KronType == UVS_KRON_EVENT::CRYPT) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::WHIRLPOOL:
				if (KronType == UVS_KRON_EVENT::WHIRLPOOL) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::SWAMP:
				if (KronType == UVS_KRON_EVENT::SWAMP) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::SHEILD:
				if (KronType == UVS_KRON_EVENT::RECHARGE_SHEILD) {
					bool completed = false;
					*TabuTable[i]->real_count = vangers::core::AdvanceTabuTask(
						*TabuTable[i]->real_count, *TabuTable[i]->item_count, KronCount, &completed
					);

					if (completed) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} //  end if
				break;
			case UVS_TARGET::PASSAGE:
				if (KronType == UVS_KRON_EVENT::ARK_NOY) {
					uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
					uvsChangeTownTabuTask(i);
					TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					*TabuTable[i]->real_count = 0;
				} //  end if
				break;
			case UVS_TARGET::ESCAVE:
			case UVS_TARGET::SPOT:
				switch (KronType) {
				case UVS_KRON_EVENT::DAMAGE:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::GO_WITHOUT_DAMAGE) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::BAD);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::SLEEP;
						*TabuTable[i]->real_count = 0;
					}
					break;
				case UVS_KRON_EVENT::FLY_ONLINE:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::GO_FLY) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						uvsChangeTownTabuTask(i);
						*TabuTable[i]->real_count = 0;
					}
					break;
				case UVS_KRON_EVENT::GRIB:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::GO_WITHOUT_GRIB) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::BAD);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::SLEEP;
						*TabuTable[i]->real_count = 0;
					}
					break;
				case UVS_KRON_EVENT::BAD_CIRT:
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::DELIVER_BAD_CIRT) {
						uvsTarget *pt;

						if (vangers::legacy::gamer()->Pescave)
							pt = (uvsTarget *)vangers::legacy::gamer()->Pescave;
						else
							pt = (uvsTarget *)vangers::legacy::gamer()->Pspot;

						if (pt == TabuTable[i]->Ptarget) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
							uvsChangeTownTabuTask(i);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
							*TabuTable[i]->real_count = 0;
						} //  end if
					} //  end if
					break;
				} //  end switch
				break;
			case UVS_TARGET::VANGERS:
				if (KronType == UVS_KRON_EVENT::SHOT) {
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::SHOT_ANY) {
						int NEEDFlag = *TabuTable[i]->item;

						if (vangers::core::ShotFlagsMatch(NEEDFlag, KronCount)) {
							(*TabuTable[i]->real_count)++;
#ifdef TABU_REPORT
							tabu < " count " <= (*TabuTable[i]->real_count) < " need " <=
								(*TabuTable[i]->item_count) < "\n ";
#endif
							if ((*TabuTable[i]->real_count) >= (*TabuTable[i]->item_count)) {
								uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
								uvsChangeTownTabuTask(i);
								TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
								*TabuTable[i]->real_count = 0;
							} //  end if
						} //  end if
					} // end if
				} //  end if
				break;
			case UVS_TARGET::RACE:
				if (KronType == UVS_KRON_EVENT::END_RACE && vangers::core::RaceTaskMatches(
																KronCount,
																*TabuTable[i]->item_count,
																MYresult,
																*TabuTable[i]->real_count,
																MYitem,
																*TabuTable[i]->item
															)) {
					const bool raffa_required =
						TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::END_RACE_RAFFA;
					const bool gamer_is_raffa =
						gamer_mechos_type >= 0 && vangers::legacy::mechos_table()[gamer_mechos_type] != NULL &&
						vangers::legacy::mechos_table()[gamer_mechos_type]->type == UVS_CAR_TYPE::RAFFA;
					if (vangers::core::RaceTaskMechAllowed(
							raffa_required, TabuTable[i]->param, gamer_mechos_type, gamer_is_raffa
						)) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
					}
				} else if (KronType == UVS_KRON_EVENT::WEAPON_ON &&
						   (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::END_RACE_WEAPON)) {
					if (vangers::legacy::gamer()->Pworld->gIndex < 3) {
						uvsBunch *pb = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;

						if (pb->cycleTable[pb->currentStage].Pgame &&
							pb->cycleTable[pb->currentStage].Pgame->GoodsTypeEnd ==
								(*TabuTable[i]->item)) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::BAD);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::SLEEP;
						} //  end if
					} //  end if
				} //  end if
			} //  end if
		} //  end if status
	} //  end for i
}

void uvsCheckItemOnTabuTask(listElem *&pe, int ID, int IDcount, int what) {
	int i, j, komplit;

	for (i = 0; i < MAX_TABUTASK; i++) {
		if (TabuTable[i]->status == UVS_TABUTASK_STATUS::ACTIVE) {
			if ((TabuTable[i]->target == UVS_TARGET::ITEM) && (i >= ID) && (i < ID + IDcount)) {
				switch (TabuTable[i]->work_on_target) {
				case UVS_TABUTASK_WORK::DELIVER:
				case UVS_TABUTASK_WORK::DELIVER_ONE:
				case UVS_TABUTASK_WORK::DELIVER_OR:
					if (what) {
						for (j = 0; j < TabuTable[i]->item_number; j++) {
							int l_count = TabuTable[i]->item_count[j] - TabuTable[i]->real_count[j];
							TabuTable[i]->real_count[j] += ItemCount(pe, TabuTable[i]->item[j]);
							uvsDeleteItem(pe, TabuTable[i]->item[j], l_count);
							//							uvs_aciKillItem(uvsItemTable[  TabuTable[i]
							//-> item[j] ] -> SteelerTypeFull);
						}
					} else {
						for (j = 0; j < TabuTable[i]->item_number; j++)
							TabuTable[i]->real_count[j] -= ItemCount(pe, TabuTable[i]->item[j]);
					}

					if (!what)
						break;

					komplit = vangers::core::TabuDeliveryComplete(
								  TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::DELIVER_OR
									  ? vangers::core::TabuDeliveryMode::Any
									  : vangers::core::TabuDeliveryMode::All,
								  TabuTable[i]->real_count,
								  TabuTable[i]->item_count,
								  TabuTable[i]->item_number
							  )
								  ? 1
								  : 0;

					if (komplit) {
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						*TabuTable[i]->real_count = 0;
					}
					if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::DELIVER_ONE)
						for (j = 0; j < TabuTable[i]->item_number; j++)
							TabuTable[i]->real_count[j] = 0;
					break;
				} //  end switch
			} else if ((TabuTable[i]->target == UVS_TARGET::ESCAVE) ||
					   (TabuTable[i]->target == UVS_TARGET::SPOT)) {
				int _ID_;

				if (TabuTable[i]->target == UVS_TARGET::ESCAVE)
					_ID_ = ((uvsEscave *)TabuTable[i]->Ptarget)->TabuTaskID;
				else
					_ID_ = ((uvsSpot *)TabuTable[i]->Ptarget)->TabuTaskID;

				if (_ID_ == ID) {
					switch (TabuTable[i]->work_on_target) {
					case UVS_TABUTASK_WORK::GO_WITHOUT_DAMAGE:
					case UVS_TABUTASK_WORK::GO_WITHOUT_GRIB:
						//					case UVS_TABUTASK_WORK::GO_FLY:
						if (!what)
							break;
						uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
						uvsChangeTownTabuTask(i);
						TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
						*TabuTable[i]->real_count = 0;
						break;
					case UVS_TABUTASK_WORK::DELIVER:
					case UVS_TABUTASK_WORK::DELIVER_ONE:
					case UVS_TABUTASK_WORK::DELIVER_OR:
						if (what) {
							for (j = 0; j < TabuTable[i]->item_number; j++) {
								int l_count =
									TabuTable[i]->item_count[j] - TabuTable[i]->real_count[j];
								TabuTable[i]->real_count[j] += ItemCount(pe, TabuTable[i]->item[j]);
								uvsDeleteItem(pe, TabuTable[i]->item[j], l_count);
								//							uvs_aciKillItem(uvsItemTable[
								// TabuTable[i] -> item[j] ] -> SteelerTypeFull);
							}
						} else {
							for (j = 0; j < TabuTable[i]->item_number; j++)
								TabuTable[i]->real_count[j] -= ItemCount(pe, TabuTable[i]->item[j]);
						}

						if (!what)
							break;

						komplit = vangers::core::TabuDeliveryComplete(
									  TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::DELIVER_OR
										  ? vangers::core::TabuDeliveryMode::Any
										  : vangers::core::TabuDeliveryMode::All,
									  TabuTable[i]->real_count,
									  TabuTable[i]->item_count,
									  TabuTable[i]->item_number
								  )
									  ? 1
									  : 0;

						if (komplit) {
							uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
							uvsChangeTownTabuTask(i);
							TabuTable[i]->status = UVS_TABUTASK_STATUS::OK;
							*TabuTable[i]->real_count = 0;
						}
						if (TabuTable[i]->work_on_target == UVS_TABUTASK_WORK::DELIVER_ONE)
							for (j = 0; j < TabuTable[i]->item_number; j++)
								TabuTable[i]->real_count[j] = 0;
						break;
					} //  end switch
				} // end if _ID_
			} //  end if taget
		} //  end if status
	} //  end for i
}

void uvsChangeTabuTask(int type, int status) {
	uvsActInt *pa = vangers::legacy::g_gamer();

	if (status == UVS_TABUTASK_STATUS::BAD) {
		ShowTaskMessage(-TabuTable[type]->luck);
	} else {
		ShowTaskMessage(TabuTable[type]->luck);
	}

	if (vangers::legacy::g_gamer()) {
		while (pa) {
			int _type_ = ActInt_to_Item(pa->type);

			if (_type_ == UVS_ITEM_TYPE::TABUTASK && (pa->param2 == type)) {
				pa->param2 = vangers::core::MarkTabuTask(pa->param2, status);
				vangers::legacy::gamer_result().luck = vangers::core::AdjustTabuTaskLuck(
					vangers::legacy::gamer_result().luck,
					TabuTable[pa->param2 & 0x0000FFFF]->luck,
					status != UVS_TABUTASK_STATUS::BAD
				);

				if (status == UVS_TABUTASK_STATUS::GOOD) {
					SOUND_SUCCESS();
					//					uvs_aciChangeOneItem(pa -> type, TABUTASK_GOOD, pa );
					uvs_aciChangeOneItem(pa->type, TABUTASK_GOOD, pa->pos_x, pa->pos_y);

					pa->type = TABUTASK_GOOD;
					uvsRefreshCompletedTabuTaskSellPrice(pa);
				} else {
					SOUND_FAILED()
					uvs_aciChangeOneItem(pa->type, TABUTASK_BAD, pa->pos_x, pa->pos_y);
					//					uvs_aciChangeOneItem(pa -> type, TABUTASK_BAD, pa);

					pa->type = TABUTASK_BAD;
				}
			}

			pa = (uvsActInt *)(pa->next);
		} //  end while
	} //  end if

	if (vangers::legacy::kron_active())
		ChangeTabutaskItem(type, status);

	uvsWorld *pw = (uvsWorld *)WorldTail;

	while (pw) {
		pw->ChangeTabuTaskInList(type, status);
		pw = (uvsWorld *)pw->next;
	}

#ifdef VANGERS_SCRIPTING
	if (status == UVS_TABUTASK_STATUS::GOOD || status == UVS_TABUTASK_STATUS::BAD) {
		uvsLiveNotifyTabutaskEvent(
			UVS_LIVE_TABUTASK_RESOLVE, type, status == UVS_TABUTASK_STATUS::GOOD ? 1 : -1
		);
	}
#endif
}

char *uvsGetNameByID(int type, int &ID) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;
	uvsSpot *ps = (uvsSpot *)SpotTail;

	while (pe) {
		ID = pe->SeekID(type);
		if (ID != -1)
			return pe->name;
		pe = (uvsEscave *)pe->next;
	}

	while (ps) {
		ID = ps->SeekID(type);
		if (ID != -1)
			return ps->name;
		ps = (uvsSpot *)ps->next;
	}

	return NULL;
}

void uvsActIntSell(uvsActInt *pa) {
	uvsEscave *pe;
	uvsSpot *ps;
	char *NameTo;
	char *NameFrom;
	int ID;

	switch (pa->type) {
	case ACI_TABUTASK:
		//	case TABUTASK_BAD:
		//		GamerResult.luck -= TabuTable[pa -> param2 & 0x0000FFFF] -> luck;
		TabuTable[pa->param2 & 0x0000FFFF]->Erase(pa->param1, pa->param2);

		vangers::legacy::gamer_result().luck = vangers::core::TabuTaskSaleLuck(vangers::legacy::gamer_result().luck);
		break;
	case TABUTASK_GOOD:
		//		GamerResult.luck += TabuTable[pa -> param2 & 0x0000FFFF] -> luck;
		//		if (GamerResult.luck > 100) GamerResult.luck = 100;
		break;
	case ACI_ELEEPOD:
	case ACI_BEEBOORAT:
	case ACI_ZEEX:
		pe = uvsGetEscaveByID(pa->param2 & 0x0000FFFF);
		ps = uvsGetSpotByID(pa->param2 & 0x0000FFFF);

		NameFrom = uvsGetNameByID(pa->param2 & 0x0000FFFF, ID);
		NameTo = uvsGetNameByID(pa->param2 >> 16, ID);

		const bool destination_is_current =
			NameTo != nullptr && !strcmp(NameTo, vangers::legacy::cur_location_name());
		const bool source_is_current =
			NameFrom != nullptr && !strcmp(NameFrom, vangers::legacy::cur_location_name());

		if (!destination_is_current) {
			const bool roll_zero = RND(2) == 0;
			if (vangers::core::PassengerSaleRevenge(
					destination_is_current, roll_zero, source_is_current
				)) {
				if (ps) {
					ps->Pworld->escT[0]->Pbunch->status |= (int)UVS_BUNCH_STATUS::KILL_GAMER;
				} else if (pe) {
					pe->Pbunch->status |= (int)UVS_BUNCH_STATUS::KILL_GAMER;
				}
			}
		} //  end if

		break;
	}
}

void uvsActIntSellMechos(uvsActInt *pn) {
	int first_constr = vangers::legacy::max_mechos_type() - MAX_MECHOS_CONSTRACTOR;
	uvsBunch *pm = vangers::legacy::gamer()->Pworld->escT[0]->Pbunch;

	int cq = pm->cycleTable[pm->currentStage].cirtQ;
	int mq = pm->cycleTable[pm->currentStage].cirtMAX;

	if (((uvsActInt *)pn)->type >= first_constr && ((uvsActInt *)pn)->price == 1) {
		((uvsActInt *)pn)->price = vangers::legacy::mechos_table()[(((uvsActInt *)pn)->type)]->price;

		vangers::core::MechTradePrice adjusted = vangers::core::AdjustMechTradePrice(
			((uvsActInt *)pn)->price,
			((uvsActInt *)pn)->sell_price,
			cq,
			mq,
			vangers::legacy::gamer_result().dominance + vangers::legacy::gamer_result().add_dominance,
			true
		);
		((uvsActInt *)pn)->price = adjusted.buy;
		((uvsActInt *)pn)->sell_price = adjusted.sell;

		if (((uvsActInt *)pn)->sell_price > ((uvsActInt *)pn)->price)
			((uvsActInt *)pn)->sell_price = ((uvsActInt *)pn)->price;
	}
}

void uvsKronDeleteItem(int type, int param1, int param2) {
	uvsWorld *pw = vangers::legacy::gamer()->Pworld;
	uvsItem *pi;

	if (type == UVS_ITEM_TYPE::BOORAWCHICK) {
		((uvsItem *)vangers::legacy::world_table()[1]->escT[0]->Pitem)->param1 = uvsTreasureInWait;
	} else {
		switch (vangers::legacy::item_table()[type]->type) {
		case UVS_ITEM_STATUS::MECHOS_PART:
			//			if (ConTimer.day < 10)
			//				ErrH.Abort("Its not MY");
			while (pw == vangers::legacy::gamer()->Pworld)
				pw = vangers::legacy::world_table()[RND(3)];

			pi = new uvsItem(type);
			pi->param1 = param1;
			pi->param2 = param2;
			pi->link(pw->sptT[RND(pw->sptTmax)]->Pshop->Pitem);
			break;
		case UVS_ITEM_STATUS::ARTIFACT:
			//			if (ConTimer.day < 10)
			//				ErrH.Abort("Its not MY");
		case UVS_ITEM_STATUS::TREASURE:

			while (pw == vangers::legacy::gamer()->Pworld)
				pw = vangers::legacy::world_table()[RND(3)];

			if (((uvsItem *)pw->escT[0]->Pitem)->type != type) {
				pi = new uvsItem(type);
				pi->param1 = param1;
				pi->param2 = param2;
				pi->link(pw->escT[0]->Pshop->Pitem);
			} else {
				pi = new uvsItem(type);
				pi->param1 = param1;
				pi->param2 = param2;
				pi->link(pw->sptT[RND(pw->sptTmax)]->Pshop->Pitem);
			}
			break;
		case UVS_ITEM_STATUS::GOODS:
			if ((type == UVS_ITEM_TYPE::TABUTASK) && ((param2 & 0xFFFF0000) == 0)) {
				TabuTable[param2 & 0x0000FFFF]->Erase(param1, param2);
			} else if (type == UVS_ITEM_TYPE::ELEEPOD || type == UVS_ITEM_TYPE::BEEBOORAT ||
					   type == UVS_ITEM_TYPE::ZEEX) {
				uvsEscave *pe = uvsGetEscaveByID(param2 & 0x0000FFFF);
				uvsSpot *ps = uvsGetSpotByID(param2 & 0x0000FFFF);

				if (pe) {
					pe->PassagerStatistic[vangers::legacy::current_world()] += 1;
				}

				if (ps) {
					ps->PassagerStatistic[vangers::legacy::current_world()] += 1;
				}
			}
			break;
		} //  end switch
	} //  end if
}

int uvsGameRaceNumber(void) {
	uvsWorld *pw = vangers::legacy::gamer()->Pworld;
	if (pw->escTmax) {
		uvsBunch *pb = pw->escT[0]->Pbunch;

		uvsCultGame *pg = pb->cycleTable[pb->currentStage].Pgame;

		if (pg && pg->GameType == UVS_GAME_TYPE::RACE) {
			return (pg->total + 1);
		} else
			return 0;
	} else
		return 0;
}

int uvsGameRaceFinish(void) {
	uvsWorld *pw = vangers::legacy::gamer()->Pworld;
	if (pw->escTmax) {
		uvsBunch *pb = pw->escT[0]->Pbunch;

		uvsCultGame *pg = pb->cycleTable[pb->currentStage].Pgame;

		if (pg && pg->GameType == UVS_GAME_TYPE::RACE) {
			return pg->result;
		} else
			return 0;
	} else
		return 0;
}

void uvsChangeTownTabuTask(int type) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;
	uvsSpot *ps = (uvsSpot *)SpotTail;
	int ID;

	while (pe) {
		ID = pe->SeekID(type);
		if (ID != -1) {
			pe->TabuTaskGood++;
			return;
		}
		pe = (uvsEscave *)pe->next;
	}

	while (ps) {
		ID = ps->SeekID(type);
		if (ID != -1) {
			ps->TabuTaskGood++;
			return;
		}
		ps = (uvsSpot *)ps->next;
	}
}

#ifdef _IN_FILE_
XStream ff("out", XS_OUT);
#endif

int uvsPrepareItemToDiagen(
	int type,
	int param1,
	int param2,
	int &what,
	int &ID,
	char *&NameFrom,
	char *&NameTo
) {
	switch (type) {
	case UVS_ITEM_TYPE::POPONKA:
		what = DG_POPONKA;
		ID = param2;

		if (ID >= DG_POPONKA_MAX || ID < 0)
			ID = 0;

		NameFrom = NULL;
		NameTo = NULL;
		return 1;
		break;
	case UVS_ITEM_TYPE::TABUTASK:
		what = DG_TABUTASK;
#ifdef _IN_FILE_
		ff <= (param2 & 0x0000FFFF) < "\n";
#endif
		NameFrom = uvsGetNameByID(param2 & 0x0000FFFF, ID);
#ifdef _IN_FILE_
		ff < NameFrom < "\n";
#endif
		NameTo = NULL;
		ID = (param2 & 0x0000FFFF) - ID;
#ifdef _IN_FILE_
		ff <= ID < "\n";
#endif
		return 1;
		break;
	case UVS_ITEM_TYPE::ELEEPOD:
	case UVS_ITEM_TYPE::BEEBOORAT:
	case UVS_ITEM_TYPE::ZEEX:
		what = DG_PASSENGER;
		NameFrom = uvsGetNameByID(param2 & 0x0000FFFF, ID);
		NameTo = uvsGetNameByID(param2 >> 16, ID);
		ID = 0;
		return 1;
		break;
	} //  end switch
	return 0;
}

void uvsRestoreTabuTask(void) {
	int i;
	for (i = 0; i < MAX_TABUTASK; i++) {
		if (TabuTable[i]->status == UVS_TABUTASK_STATUS::SLEEP)
			TabuTable[i]->status = 0;
	} //  end for
}

void uvsChangeLuck(void) {
	vangers::legacy::gamer_result().luck += 20;
	ShowLuckMessage(20);
	if (vangers::legacy::gamer_result().luck > 100)
		vangers::legacy::gamer_result().luck = 100;
}

void uvsChangeDominance(void) {
	vangers::legacy::gamer_result().dominance += 20;
	ShowDominanceMessage(20);
	if (vangers::legacy::gamer_result().dominance > 100)
		vangers::legacy::gamer_result().dominance = 100;
}

uvsEscave *uvsGetEscaveByID(int type) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;
	int ID;

	while (pe) {
		ID = pe->SeekID(type);
		if (ID != -1)
			return pe;
		pe = (uvsEscave *)pe->next;
	}

	return NULL;
}

uvsSpot *uvsGetSpotByID(int type) {
	uvsSpot *ps = (uvsSpot *)SpotTail;
	int ID;

	while (ps) {
		ID = ps->SeekID(type);
		if (ID != -1)
			return ps;
		ps = (uvsSpot *)ps->next;
	}

	return NULL;
}

uvsVanger *uvsCreateNetVanger(int CarType, int Color, int PassageIndex, int TownTabutaskID) {
	uvsVanger *pv = FindFreeVanger();
	pv->shape = UVS_VANGER_SHAPE::NETWORK;
	pv->status = UVS_VANGER_STATUS::MOVEMENT;
	pv->Pmechos->type = CarType;
	pv->Pmechos->color = Color;
	pv->Pworld = vangers::legacy::world_table()[vangers::legacy::current_world()];
	pv->owner = NULL;

	if (pv->Pitem)
		ErrH.Abort("uvsCreateNetVanger : Pitem not NULL");
	pv->Pitem = NULL;

	if (PassageIndex != -1 && TownTabutaskID == -1) {
		pv->Pescave = NULL;
		pv->Pspot = NULL;
		pv->Ppassage = vangers::legacy::world_table()[vangers::legacy::current_world()]->getPassage(vangers::legacy::world_table()[PassageIndex]);
		//		addVanger(pv, pv -> Ppassage);
	} else if (PassageIndex == -1 && TownTabutaskID != -1) {
		pv->Pescave = uvsGetEscaveByID(TownTabutaskID);
		pv->Pspot = uvsGetSpotByID(TownTabutaskID);

		//		if (pv -> Pescave)
		//			addVanger(pv, pv -> Pescave);
		//		else
		//			addVanger(pv, pv -> Pspot);
	} else {
		pv->Pescave = NULL;
		pv->Pspot = NULL;
		pv->Ppassage = NULL;
		//		addVanger(pv, PassageIndex, TownTabutaskID);
	}
	return pv;
}

int uvsReturnTreasureStatus(int Type, int TreasureStatus) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;

	while (pe) {
		if (((uvsItem *)pe->Pitem)->type == Type &&
			((uvsItem *)pe->Pitem)->param1 == TreasureStatus)
			return 1;
		pe = (uvsEscave *)pe->next;
	}

	uvsSpot *ps = (uvsSpot *)SpotTail;

	while (ps) {
		if (ps->Pitem && ((uvsItem *)ps->Pitem)->type == Type &&
			((uvsItem *)ps->Pitem)->param1 == TreasureStatus)
			return 1;
		ps = (uvsSpot *)ps->next;
	}

	return 0;
}

int uvsReturnWorldGamerVisit(int where) {
	if (where < 0 || where > 9)
		ErrH.Abort("uvsReturnWorldGamerVisit : Bad world");
	return vangers::legacy::world_table()[where]->GamerVisit;
}

// сколько раз был мире, английское имя которого на чинается с символа wc
int getWorldVisitStats(char wc) {
	uvsWorld *pw = (uvsWorld *)WorldTail;

	while (pw && pw->name[0] != wc) {
		pw = (uvsWorld *)pw->next;
	}

	if (!pw)
		ErrH.Abort("getWorldVisitStats :: Incorrect world name");

	return pw->GamerVisit;
}

// сколько пассажиров из эскейва, имя которого начинается на efrom,
// оставлено на мире wto
int getPassangerStats(char efrom, char wto) {
	uvsWorld *pw = (uvsWorld *)WorldTail;

	while (pw && pw->name[0] != wto) {
		pw = (uvsWorld *)pw->next;
	}

	if (!pw)
		ErrH.Abort("getPassangerStats :: Incorrect world name");

	uvsEscave *pe = (uvsEscave *)EscaveTail;
	while (pe) {
		if (pe->name[0] == efrom)
			return pe->PassagerStatistic[pw->gIndex];
		pe = (uvsEscave *)pe->next;
	}

	uvsSpot *ps = (uvsSpot *)SpotTail;

	while (ps) {
		if (ps->name[0] == efrom)
			return ps->PassagerStatistic[pw->gIndex];
		ps = (uvsSpot *)ps->next;
	}

	return 0;
}

// возвращает количество пассажиров в трюме (до их изъятия при въезде в
// эскейв), едущих из эскейва, первый символ названия которого efrom
int getPassangerFrom(char efrom) {
	uvsEscave *pe = (uvsEscave *)EscaveTail;
	while (pe) {
		if (pe->name[0] == efrom)
			return pe->PassagerFrom;
		pe = (uvsEscave *)pe->next;
	}

	uvsSpot *ps = (uvsSpot *)SpotTail;

	while (ps) {
		if (ps->name[0] == efrom)
			return ps->PassagerFrom;
		ps = (uvsSpot *)ps->next;
	}
	return 0;
}

void uvsPassagerFromStatistic(void) {
	vangers::legacy::gamer_result().passagerOk = 0;
	char *NameTo;
	int ID;

	uvsEscave *pe = (uvsEscave *)EscaveTail;
	while (pe) {
		pe->PassagerFrom = 0;
		pe = (uvsEscave *)pe->next;
	}

	uvsSpot *ps = (uvsSpot *)SpotTail;
	while (ps) {
		ps->PassagerFrom = 0;
		ps = (uvsSpot *)ps->next;
	}

	uvsItem *pi = GetItem(vangers::legacy::gamer()->Pitem, UVS_ITEM_TYPE::ELEEPOD, 0);

	while (pi) {
		pe = uvsGetEscaveByID(pi->param2 & 0x0000FFFF);
		ps = uvsGetSpotByID(pi->param2 & 0x0000FFFF);

		if (ps)
			ps->PassagerFrom++;
		else
			pe->PassagerFrom++;

		NameTo = uvsGetNameByID(pi->param2 >> 16, ID);

		if (!strcmp(vangers::legacy::cur_location_name(), NameTo))
			vangers::legacy::gamer_result().passagerOk++;

		pi = GetItem(pi->next, UVS_ITEM_TYPE::ELEEPOD, 0);
	}

	pi = GetItem(vangers::legacy::gamer()->Pitem, UVS_ITEM_TYPE::BEEBOORAT, 0);

	while (pi) {
		pe = uvsGetEscaveByID(pi->param2 & 0x0000FFFF);
		ps = uvsGetSpotByID(pi->param2 & 0x0000FFFF);

		if (ps)
			ps->PassagerFrom++;
		else
			pe->PassagerFrom++;

		NameTo = uvsGetNameByID(pi->param2 >> 16, ID);

		if (!strcmp(vangers::legacy::cur_location_name(), NameTo))
			vangers::legacy::gamer_result().passagerOk++;

		pi = GetItem(pi->next, UVS_ITEM_TYPE::BEEBOORAT, 0);
	}

	pi = GetItem(vangers::legacy::gamer()->Pitem, UVS_ITEM_TYPE::ZEEX, 0);

	while (pi) {
		pe = uvsGetEscaveByID(pi->param2 & 0x0000FFFF);
		ps = uvsGetSpotByID(pi->param2 & 0x0000FFFF);

		if (ps)
			ps->PassagerFrom++;
		else
			pe->PassagerFrom++;

		NameTo = uvsGetNameByID(pi->param2 >> 16, ID);

		if (!strcmp(vangers::legacy::cur_location_name(), NameTo))
			vangers::legacy::gamer_result().passagerOk++;

		pi = GetItem(pi->next, UVS_ITEM_TYPE::ZEEX, 0);
	}

#ifdef STAND_REPORT
	stand < "\nGood Passage " <= vangers::legacy::gamer_result().passagerOk < "\n";
#endif
}

void uvsTabuComplete(int i) {
	uvsChangeTabuTask(i, UVS_TABUTASK_STATUS::GOOD);
	uvsChangeTownTabuTask(i);
}

void uvsTabuCreate(uvsActInt *pa, int num) {
	int TabuTaskID;
	if (vangers::legacy::gamer()->Pescave)
		TabuTaskID = vangers::legacy::gamer()->Pescave->TabuTaskID + num - 1;
	else
		TabuTaskID = vangers::legacy::gamer()->Pspot->TabuTaskID + num - 1;

	pa->param1 = vangers::legacy::gamer()->Pworld->gIndex << 16;
	pa->param2 = TabuTaskID;
	pa->price = 1;
	pa->sell_price = 1;
}

void uvsBoorawchickZero(void) {
	vangers::legacy::gamer_result().BoorawchickGoHimself = 0;
}

void uvsDeleteItem(listElem *&pe, int type, int count) {
	uvsItem *pi = (uvsItem *)pe;
	uvsItem *pl;
	int i = 0;

	while (pi) {
		if (pi->type == type && i < count) {
			pl = pi;
			pi = (uvsItem *)pi->next;
			pl->delink(pe);
			delete pl;
			i++;
		} else
			pi = (uvsItem *)pi->next;
	} //  end while

	i = 0;
	uvsActInt *pa = vangers::legacy::g_gamer();
	uvsActInt *pp;
	while (pa) {
		pp = (uvsActInt *)pa->next;

		if (vangers::legacy::item_table()[type]->SteelerTypeFull == pa->type && i < count) {
			uvs_aciKillOneItem(pa->type, pa->pos_x, pa->pos_y);
			pa->delink(vangers::legacy::g_gamer());
			delete pa;
			i++;
		}
		pa = pp;
	} //  end while
} //

int uvsCheckItemOnLive(int type) {
	uvsBunch *pb = (uvsBunch *)BunchTail;
	uvsCultGame *pg;

	while (pb) {
		pg = pb->cycleTable[pb->currentStage].Pgame;

		if (pg) {
			if (pg->GoodsTypeBeg == type)
				return 1;
		}
		pb = (uvsBunch *)pb->next;
	} //  end while
	return 0;
}

int uvsCheckItem(int type) {
	int i;
	uvsBunch *pb = (uvsBunch *)BunchTail;
	uvsCultGame *pg;

	while (pb) {
		for (i = 0; i < pb->cycleN; i++) {
			pg = pb->cycleTable[i].Pgame;

			if (pg) {
				if (pg->GoodsTypeBeg == type && pb->cycleTable[i].Pdolly->status)
					return 0;
			}
		} //  end for
		pb = (uvsBunch *)pb->next;
	} //  end while
	return 1;
}

int uvsSecretON(void) {
	int i, j;

	for (i = 0; i < 3; i++)
		for (j = 3; j < 10; j++)
			if (aciWorldLinkExist(i, j, 0))
				return 1;

	return 0;
}

void uvsOnKillItem(void) {
	vangers::legacy::gamer_result().luck -= 10;
	ShowLuckMessage(-10);
	if (vangers::legacy::gamer_result().luck < 0)
		vangers::legacy::gamer_result().luck = 0;
}

int uvsKillerNow(void) {
	uvsElement *p = ETail;
	int count = 0;
	while (p) {
		if (p->type == UVS_OBJECT::VANGER && ((uvsVanger *)p)->shape == UVS_VANGER_SHAPE::KILLER) {
			count++;
		}
		p = p->enext;
	} //  end while
	return count;
}
/*
void uvsCheckItemOne(listElem* pi){
	while(pi){
		if (uvsItemTable[ ((uvsItem*)pi) -> type ] -> type == UVS_ITEM_STATUS::MECHOS_PART ||
			uvsItemTable[ ((uvsItem*)pi) -> type ] -> type == UVS_ITEM_STATUS::ARTIFACT)
			ErrH.Abort("ITS VERY BAD THINHG");
		pi = pi -> next;
	}
}

void uvsCheckAllItem(void){
	listElem* pw = WorldTail;
	while(pw){
		uvsCheckItemOne(((uvsWorld*)pw) -> Pitem);
		pw = pw -> next;
	}

	pw = EscaveTail;
	while(pw){
		uvsCheckItemOne(((uvsEscave*)pw) -> Pshop -> Pitem);
		pw = pw -> next;
	}

	pw = SpotTail;
	while(pw){
		if (((uvsSpot*)pw) -> Pshop)
			uvsCheckItemOne(((uvsSpot*)pw) -> Pshop -> Pitem);
		pw = pw -> next;
	}

	uvsElement* p = ETail;
	while(p){
		if(p -> type == UVS_OBJECT::VANGER){
			uvsCheckItemOne(((uvsVanger*)p) -> Pitem);
		}
		p = p -> enext;
	}//  end while
}
*/
void uvsLuckChange(int delta) {
	vangers::legacy::gamer_result().luck += delta;
	ShowLuckMessage(delta);
	if (vangers::legacy::gamer_result().luck < 0)
		vangers::legacy::gamer_result().luck = 0;
	if (vangers::legacy::gamer_result().luck > 100)
		vangers::legacy::gamer_result().luck = 100;
}

int uvsWorldToCross(int fromWID, int toWID) {
	uvsWorld *fromW = vangers::legacy::world_table()[fromWID];
	uvsWorld *toW = vangers::legacy::world_table()[toWID];
	uvsWorld *nextW, *tmpW = NULL;
	uvsWorld *lastfromW = NULL, *lasttoW = NULL;
	uvsPassage *pp;
	int i = 0;
	int _i_ = 0;

	if (fromWID == 7 || toWID == 7)
		return -1;

	if (fromW->gIndex >= MAIN_WORLD_MAX) {
		lastfromW = fromW;
		fromW = fromW->pssT[0]->Poutput;

		_i_ += 1;
	}

	if (toW->gIndex >= MAIN_WORLD_MAX) {
		lasttoW = toW;
		toW = toW->pssT[0]->Poutput;
		_i_ += 1;
	}

	unsigned int linkage = ChainMap[toW->gIndex + fromW->gIndex * MAIN_WORLD_MAX], mI;

	if (fromW == toW)
		return _i_;

	for (i = 0; i < 8; i++, _i_++) {
		mI = (linkage & (0x0000000F << 4 * i)) >> 4 * i;
		nextW = getWorld(mI);

		if (!nextW)
			nextW = toW;
		pp = fromW->getPassage(nextW);

		if (!pp)
			ErrH.Abort("buildWay:: not passage");

		fromW = nextW;
		if (fromW == toW)
			break;
	}
	_i_++;
	return (_i_);
}
