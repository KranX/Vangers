#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "global.h"
#include "lang.h"
#include "localization/catalog.h"

#include "common.h"
#include "uvs/diagen.h"

#include "actint/credits.h"
#include "actint/mlconsts.h"

#include "3d/parser.h"
#include "units/compas.h"
#include "units/uvsapi.h"
#include "uvs/univang.h"

int aciCurCredits00, aciCurCredits01, aciCurCredits02, aciCurCredits03;
int aciCurCredits04, aciCurCredits05, aciCurCredits06, aciCurCredits07;
int aciEscaveDead = 0;
int aciEscaveEmpty = 0;
int NetworkON = 0;
int RACE_WAIT = 100;
int uvsCurrentWorldUnableBefore = 0;
int GlobalFuryLevel = 0;
uvsGamerResult GamerResult;
uvsWorld *WorldTable[10] = {};

namespace {

int g_lang = RUSSIAN;
int g_dgdata[DG_EXTERNS::MAX];
int g_cycle_exist = 1;
int g_spummy_death = 0;
int g_messiah_kill_added = 0;
int g_protractor_kill_added = 0;
std::vector<int> g_events;
std::vector<std::pair<int, int>> g_opened_links;
std::vector<std::pair<int, int>> g_opened_crypts;

int countEvents(int code) {
	int count = 0;
	for (int ev : g_events) {
		if (ev == code)
			count++;
	}
	return count;
}

void check(bool condition, const char *message) {
	if (!condition) {
		std::fprintf(stderr, "FAIL: %s\n", message);
		std::exit(1);
	}
}

bool hasLink(int w1, int w2) {
	for (const auto &link : g_opened_links) {
		if ((link.first == w1 && link.second == w2) || (link.first == w2 && link.second == w1))
			return true;
	}
	return false;
}

bool hasCrypt(int world, int id) {
	for (const auto &crypt : g_opened_crypts) {
		if (crypt.first == world && crypt.second == id)
			return true;
	}
	return false;
}

int findCellStatus(dgRoom *room, const char *name) {
	for (int i = 0; i < room->gridSX * room->gridSY; i++) {
		if (room->grid[i] && !std::strcmp(room->grid[i]->Name, name))
			return room->status[i];
	}
	return -1;
}

void setCellStatus(dgRoom *room, const char *name, uchar statusValue) {
	for (int i = 0; i < room->gridSX * room->gridSY; i++) {
		if (room->grid[i] && !std::strcmp(room->grid[i]->Name, name)) {
			room->status[i] = statusValue;
			return;
		}
	}
	check(false, "Expected dialogue cell not found");
}

void resetState() {
	std::memset(g_dgdata, 0, sizeof(g_dgdata));
	g_cycle_exist = 1;
	g_spummy_death = 0;
	g_messiah_kill_added = 0;
	g_protractor_kill_added = 0;
	g_events.clear();
	g_opened_links.clear();
	g_opened_crypts.clear();
	aciEscaveDead = 0;
	aciEscaveEmpty = 0;
	NetworkON = 0;
	uvsCurrentWorldUnableBefore = 0;
	aciUpdateCurCredits(50000);
	g_dgdata[DG_EXTERNS::HERE_BOORAWCHICK] = 1;
	// No container. Two zeroes instead mean a container full of useless soil.
	g_dgdata[DG_EXTERNS::INV_GOOD_CIRT] = -1;
	g_dgdata[DG_EXTERNS::INV_BAD_CIRT] = -1;
}

void initFreshDiagen() {
	delete dgD;
	dgD = new DiagenDispatcher();
	dgD->init();
	resetState();
}

std::vector<std::string> runFullSession(const char *roomName) {
	dgD->checkSession(roomName);
	dgD->startSession(roomName);
	std::vector<std::string> phrases;
	int guard = 0;
	while (!dgD->isEnd() && guard++ < 200) {
		if (dgD->getNextPhrase() && dgD->currentR->currentM)
			phrases.emplace_back(dgD->currentR->currentM->name);
	}
	check(guard < 200, "Dialogue session did not terminate");
	dgD->endSession();
	return phrases;
}

void testVigBooRuBeecationPreservesStoryCells() {
	initFreshDiagen();
	dgD->bStatus = 2;
	g_dgdata[DG_EXTERNS::INV_RUBBOX] = 0;
	g_dgdata[DG_EXTERNS::CIRT_DELIVERY] = 80;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 5;

	dgRoom *vig = dgD->seekR("VigBoo");
	check(
		findCellStatus(vig, "Key to Boozeena Gift") == DG_CELLSTATUS::WAITING,
		"Key to Boozeena Gift should start WAITING"
	);
	check(
		findCellStatus(vig, "Hideout Open") == DG_CELLSTATUS::WAITING,
		"Hideout Open should start WAITING"
	);

	runFullSession("VigBoo");

	check(
		findCellStatus(vig, "Key to Boozeena Gift") == DG_CELLSTATUS::WAITING,
		"Key to Boozeena Gift must remain WAITING after Agent ruBeecation clear"
	);
	check(
		findCellStatus(vig, "Hideout Open") == DG_CELLSTATUS::WAITING,
		"Hideout Open must remain WAITING after Agent ruBeecation clear"
	);
	check(!hasLink(1, 4), "Khox link must not open during ruBeecation");
	check(!hasCrypt(1, 1), "Hideout crypt must not open during ruBeecation");
	check(countEvents(AML_EXPROPRIATION) == 1, "Agent ruBeecation should confiscate once");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Full Agent ruBeecation should issue a Rubbox");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Agent ruBeecation must not swap to Raffa");

	// Key to Boozeena Gift does not require Agent rank and must open on return with a Rubbox.
	g_dgdata[DG_EXTERNS::INV_RUBBOX] = 1;
	runFullSession("VigBoo");

	check(hasLink(1, 4), "Khox link must open on follow-up visit with Rubbox");
	check(
		findCellStatus(vig, "Key to Boozeena Gift") == DG_CELLSTATUS::USED,
		"Key to Boozeena Gift should become USED once delivered"
	);

	// Hideout Open also requires Agent rank (BSTATUS == 2); restore Agent eligibility explicitly
	// so this test stays valid regardless of whether ruBeecation demotes bStatus.
	dgD->bStatus = 2;
	runFullSession("VigBoo");

	check(hasCrypt(1, 1), "Hideout crypt must open once Agent returns with Rubbox");
	check(
		findCellStatus(vig, "Hideout Open") == DG_CELLSTATUS::USED,
		"Hideout Open should become USED once delivered"
	);
}

void testVigBooEarlyExitRespectsClear() {
	initFreshDiagen();
	dgD->bStatus = 2;
	g_dgdata[DG_EXTERNS::INV_RUBBOX] = 0;
	g_dgdata[DG_EXTERNS::CIRT_DELIVERY] = 80;

	dgRoom *vig = dgD->seekR("VigBoo");
	dgD->checkSession("VigBoo");
	dgD->startSession("VigBoo");
	dgD->getNextPhrase(); // Executes Agent ruBeecation StartCMD (sets ClearStatus = 1)
	dgD->endSession();	  // Exit early before remaining phrases

	check(
		findCellStatus(vig, "Key to Boozeena Gift") == DG_CELLSTATUS::WAITING,
		"Early exit after clear must keep Key to Boozeena Gift WAITING"
	);
	check(!hasLink(1, 4), "Early exit after clear must not open Khox link prematurely");
	check(countEvents(AML_EXPROPRIATION) == 1, "Early exit must not trigger a second confiscation");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Early exit must not trigger Boond change2raffa");
	// Exiting before reading to the end skips the current molecule's PostCMD (acceptRubbox).
	check(countEvents(AML_ACCEPT_RUBBOX) == 0, "Early exit does not run unfinished PostCMD");

	// Simulate returning later after obtaining a Rubbox.
	g_dgdata[DG_EXTERNS::INV_RUBBOX] = 1;
	runFullSession("VigBoo");
	check(hasLink(1, 4), "Khox link must open on subsequent normal visit");
}

void testSpobsNoProtractorPreservesKey2Threall() {
	initFreshDiagen();
	g_dgdata[DG_EXTERNS::INV_PROTRACTOR] = 0;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 5;

	dgRoom *spobs = dgD->seekR("Spobs");
	runFullSession("Spobs");

	check(
		findCellStatus(spobs, "Introduction") == DG_CELLSTATUS::WAITING,
		"Spobs Introduction must remain WAITING when Protractor is absent"
	);
	check(
		findCellStatus(spobs, "Key2Threall Accept") == DG_CELLSTATUS::WAITING,
		"Key2Threall Accept must remain WAITING when Protractor is absent"
	);
	check(dgD->sStatus == 0, "sStatus must stay 0 when Protractor is absent");
	check(!hasLink(3, 8), "Threall link must not open when Protractor is absent");

	// Also verify exiting immediately before any getNextPhrase() stops at clear in endSession().
	dgD->checkSession("Spobs");
	dgD->startSession("Spobs");
	dgD->endSession();
	check(
		findCellStatus(spobs, "Key2Threall Accept") == DG_CELLSTATUS::WAITING,
		"Immediate exit without Protractor must not consume Key2Threall Accept"
	);
	check(dgD->sStatus == 0, "Immediate exit without Protractor must not promote sStatus");
	check(!hasLink(3, 8), "Immediate exit without Protractor must not open Threall");

	g_dgdata[DG_EXTERNS::INV_PROTRACTOR] = 1;
	runFullSession("Spobs");

	check(dgD->sStatus == 1, "sStatus must advance to 1 on visit with Protractor");
	check(hasLink(3, 8), "Threall link must open on visit with Protractor");
	check(
		findCellStatus(spobs, "Key2Threall Accept") == DG_CELLSTATUS::USED,
		"Key2Threall Accept should become USED once delivered"
	);
}

void testThreallNoMessiahPreservesAddMessiahKill() {
	initFreshDiagen();
	g_dgdata[DG_EXTERNS::INV_MESSIAH] = 0;
	g_cycle_exist = 0; // infernals_task > 0

	dgRoom *threall = dgD->seekR("Threall");
	// Threall is entered via dgInThreall() without checkSession().
	dgD->startSession("Threall");
	int guard = 0;
	while (!dgD->isEnd() && guard++ < 200)
		dgD->getNextPhrase();
	dgD->endSession();

	check(
		findCellStatus(threall, "Introduction and Infernals Task") == DG_CELLSTATUS::WAITING,
		"Threall intro must remain WAITING when Messiah is absent"
	);
	check(
		findCellStatus(threall, "Add Messiah SpectorsKill Function") == DG_CELLSTATUS::WAITING,
		"Add Messiah SpectorsKill Function must remain WAITING when Messiah is absent"
	);
	check(g_messiah_kill_added == 0, "addSpectorsKill2Messiah must not run without Messiah");

	g_dgdata[DG_EXTERNS::INV_MESSIAH] = 1;
	dgD->startSession("Threall");
	guard = 0;
	while (!dgD->isEnd() && guard++ < 200)
		dgD->getNextPhrase();
	dgD->endSession();

	check(g_messiah_kill_added == 1, "addSpectorsKill2Messiah must run on return with Messiah");
}

void preparePodishReturn(bool glorxKey) {
	initFreshDiagen();
	runFullSession("Podish");
	runFullSession("Incubator");
	if (glorxKey)
		g_opened_links.emplace_back(0, 1);
}

void testPodishFirstReturn() {
	for (bool key : {false, true}) {
		for (bool phlegma : {false, true}) {
			preparePodishReturn(key);
			g_dgdata[DG_EXTERNS::INV_PHLEGMA] = phlegma;
			const auto phrases = runFullSession("Podish");
			if (phlegma)
				check(
					phrases == std::vector<std::string>{"Phlegma in Inventory"},
					"First return should greet the Phlegma delivery, not continue an unheard story"
				);
			else
				check(phrases.empty(), "First empty-handed return must not start a monologue");
			auto *podish = dgD->seekR("Podish");
			check(
				findCellStatus(podish, "Cirt Story") == DG_CELLSTATUS::WAITING &&
					findCellStatus(podish, "Cirt Story Add") == DG_CELLSTATUS::WAITING,
				"First return must not consume either part of the Cirt story"
			);
		}
	}
}

void testPodishCirtStoryAccess() {
	struct Case {
		int podishVisits, incubatorVisits, rating, mechosChanges;
		bool eligible;
	};
	const Case cases[] = {
		{9, 10, 150, 4, false},
		{10, 9, 150, 4, false},
		{10, 10, 0, 0, true},
		{2, 1, 151, 0, true},
		{2, 1, 0, 5, true},
	};
	for (const auto &c : cases) {
		for (bool key : {false, true}) {
			preparePodishReturn(key);
			auto *podish = dgD->seekR("Podish");
			podish->visitCounter = c.podishVisits - 1; // startSession counts the return.
			dgD->seekR("Incubator")->visitCounter = c.incubatorVisits;
			g_dgdata[DG_EXTERNS::ELR_RATING] = c.rating;
			g_dgdata[DG_EXTERNS::MECHOS_CHANGED] = c.mechosChanges;
			const auto phrases = runFullSession("Podish");
			// The prize and Eleepods story can precede these lines.
			const auto story = std::find(phrases.begin(), phrases.end(), "Cirt Story");
			std::vector<std::string> expected;
			if (c.eligible) {
				expected.assign(10, "Cirt Story");
				if (!key)
					expected.insert(expected.end(), 2, "Cirt Story Add");
			}
			check(
				std::equal(story, phrases.end(), expected.begin(), expected.end()),
				"Only a player without the Glorx key should hear the two lines after Cirt Story"
			);
			check(
				findCellStatus(podish, "Cirt Story Add") ==
					(c.eligible && !key ? DG_CELLSTATUS::USED : DG_CELLSTATUS::WAITING),
				"Cirt Story Add must only be consumed together with the story and without the key"
			);
		}
	}
}

void testPodishSavedCirtStory() {
	initFreshDiagen();
	runFullSession("Podish");
	dgD->startSession("Incubator");
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	const auto path =
		std::filesystem::temp_directory_path() / ("vangers-cirt-" + std::to_string(stamp) + ".sav");
	{
		XStream out(path, XS_OUT);
		dgD->save(out);
	}
	initFreshDiagen();
	auto *podish = dgD->seekR("Podish");
	// The saved WAITING state overrides the initial grid, even if the cell starts dormant.
	setCellStatus(podish, "Cirt Story Add", DG_CELLSTATUS::DORMANT);
	{
		XStream in(path, XS_IN);
		dgD->load(in);
	}
	std::filesystem::remove(path);
	dgD->startSession("Incubator");
	dgD->endSession();
	check(
		findCellStatus(podish, "Cirt Story Add") == DG_CELLSTATUS::WAITING,
		"Save must restore the pending continuation by name"
	);
	check(runFullSession("Podish").empty(), "Saved WAITING must not bypass Cirt Story access");
	g_dgdata[DG_EXTERNS::MECHOS_CHANGED] = 5;
	const auto phrases = runFullSession("Podish");
	check(
		phrases.size() == 12 && phrases.front() == "Cirt Story" &&
			phrases.back() == "Cirt Story Add",
		"The restored story must still play in full when unlocked"
	);
	check(runFullSession("Podish").empty(), "Neither half of the story should repeat");
}

void testPodishSpummyDeathPreservesWeexowKey() {
	initFreshDiagen();
	// Complete Leepky Introduction first.
	runFullSession("Podish");

	dgRoom *podish = dgD->seekR("Podish");
	g_spummy_death = 1;
	g_dgdata[DG_EXTERNS::CIRT_DELIVERY] = 80;
	runFullSession("Podish");

	check(
		findCellStatus(podish, "Key to Weexow Gift") == DG_CELLSTATUS::WAITING,
		"Key to Weexow Gift must remain WAITING after Spummy Death clear"
	);
	check(!hasLink(0, 6), "Weexow link must not open during Spummy Death clear");

	g_spummy_death = 0;
	runFullSession("Podish");
	check(hasLink(0, 6), "Weexow link must open once Podish session is not cleared");
}

void testRecoverDamagedSaves() {
	// VigBoo: Key to Boozeena Gift burned to USED without Khox link.
	initFreshDiagen();
	dgD->bStatus = 2;
	g_dgdata[DG_EXTERNS::INV_RUBBOX] = 1;
	g_dgdata[DG_EXTERNS::CIRT_DELIVERY] = 80;
	dgRoom *vig = dgD->seekR("VigBoo");
	setCellStatus(vig, "Key to Boozeena Gift", DG_CELLSTATUS::USED);

	runFullSession("VigBoo");
	check(hasLink(1, 4), "Damaged VigBoo save must recover and open Khox link");
	check(g_opened_links.size() == 1, "Khox link should open exactly once");

	// Subsequent visit with link already open must not re-trigger the cell.
	runFullSession("VigBoo");
	check(g_opened_links.size() == 1, "Already-open Khox link must not re-open");

	// Podish: Key to Weexow Gift burned to USED without Weexow link.
	initFreshDiagen();
	runFullSession("Podish");
	g_dgdata[DG_EXTERNS::CIRT_DELIVERY] = 80;
	dgRoom *podish = dgD->seekR("Podish");
	setCellStatus(podish, "Key to Weexow Gift", DG_CELLSTATUS::USED);
	runFullSession("Podish");
	check(hasLink(0, 6), "Damaged Podish save must recover and open Weexow link");

	// Spobs: Key2Threall Accept burned to USED while sStatus == 0 and Threall link absent.
	initFreshDiagen();
	g_dgdata[DG_EXTERNS::INV_PROTRACTOR] = 1;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 5;
	dgRoom *spobs = dgD->seekR("Spobs");
	setCellStatus(spobs, "Key2Threall Accept", DG_CELLSTATUS::USED);
	runFullSession("Spobs");
	check(dgD->sStatus == 1, "Damaged Spobs save must recover and promote sStatus");
	check(hasLink(3, 8), "Damaged Spobs save must recover and open Threall link");

	// Threall: Add Messiah SpectorsKill Function burned to USED while ability is still inactive.
	initFreshDiagen();
	g_dgdata[DG_EXTERNS::INV_MESSIAH] = 1;
	g_cycle_exist = 0; // infernals_task > 0
	dgRoom *threall = dgD->seekR("Threall");
	setCellStatus(threall, "Introduction and Infernals Task", DG_CELLSTATUS::USED);
	setCellStatus(threall, "Add Messiah SpectorsKill Function", DG_CELLSTATUS::USED);
	dgD->startSession("Threall");
	int guard = 0;
	while (!dgD->isEnd() && guard++ < 200)
		dgD->getNextPhrase();
	dgD->endSession();
	check(g_messiah_kill_added == 1, "Damaged Threall save must recover and call addMessiahKill");

	// Subsequent visit once ability is active must not re-trigger the cell.
	dgD->startSession("Threall");
	guard = 0;
	while (!dgD->isEnd() && guard++ < 200)
		dgD->getNextPhrase();
	dgD->endSession();
	check(g_messiah_kill_added == 1, "Already-active Messiah kill ability must not re-trigger");
}

void runSuiteForLanguage(int language, const char *locale) {
	g_lang = language;
	vangers::localization::request_locale(locale);
	testVigBooRuBeecationPreservesStoryCells();
	testVigBooEarlyExitRespectsClear();
	testSpobsNoProtractorPreservesKey2Threall();
	testThreallNoMessiahPreservesAddMessiahKill();
	testPodishFirstReturn();
	testPodishCirtStoryAccess();
	testPodishSavedCirtStory();
	testPodishSpummyDeathPreservesWeexowKey();
	testRecoverDamagedSaves();
}

} // namespace

Language lang() {
	return static_cast<Language>(g_lang);
}

Parser::Parser(const std::filesystem::path &name, const char *): XBuffer(0, 0) {
	const auto path = name.is_absolute() ? name : std::filesystem::path(TEST_DATA_DIR) / name;
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	check(file.is_open(), "Failed to open diagen container");
	const auto size = file.tellg();
	check(size > 0, "Empty diagen container");
	file.seekg(0, std::ios::beg);
	alloc(static_cast<unsigned int>(size) + 1);
	file.read(address(), size);
	check(file.gcount() == size, "Short read on diagen container");
	set(0, XB_BEG);
}

void dg_SendEvent(int code) {
	g_events.push_back(code);
}
void aciOpenWorldLink(int w1, int w2) {
	g_opened_links.push_back({w1, w2});
}
void OpenCrypt(int world, int id) {
	g_opened_crypts.push_back({world, id});
}
void uvsLuckChange(int) {}
void uvsSetTownName(const char *) {}
char *uvsGetLarvaWorld(int) {
	static char worldName[] = "Fostral";
	return worldName;
}
int uvsgetDGdata(int code) {
	return (code >= 0 && code < DG_EXTERNS::MAX) ? g_dgdata[code] : 0;
}
int getPreviousCycle(int) {
	return 0;
}
int isCycleExist(int, char) {
	return g_cycle_exist;
}
int getWorldVisitStats(char) {
	return 0;
}
int getPassangerStats(char, char) {
	return 0;
}
int getPassangerFrom(char) {
	return 0;
}
char *StringOfBoozeeniada(void) {
	static char code[] = "000";
	return code;
}
int getSpobsState(void) {
	return 1;
}
int getThreallState(void) {
	return 1;
}
void addInfernalsKill2Protractor(void) {
	g_protractor_kill_added++;
}
void addSpectorsKill2Messiah(void) {
	g_messiah_kill_added++;
}
int isMessiahSpectorsKillActive(void) {
	return g_messiah_kill_added > 0 ? 1 : 0;
}
int isSpummyDeath(void) {
	return g_spummy_death;
}
void uvsBoorawchickZero(void) {}
int aciWorldLinkExist(int w1, int w2, int) {
	return hasLink(w1, w2) ? 1 : 0;
}

int main() {
	runSuiteForLanguage(RUSSIAN, "ru");
	runSuiteForLanguage(ENGLISH, "en");
	runSuiteForLanguage(ENGLISH, "ja");
	delete dgD;
	return 0;
}
