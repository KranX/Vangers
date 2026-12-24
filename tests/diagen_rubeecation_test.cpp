#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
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
std::vector<int> g_luck_changes;
std::vector<int> g_events;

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

bool containsMolecule(const std::vector<std::string> &molecules, const char *name) {
	return std::find(molecules.begin(), molecules.end(), name) != molecules.end();
}

void resetState() {
	std::memset(g_dgdata, 0, sizeof(g_dgdata));
	std::memset(&GamerResult, 0, sizeof(GamerResult));
	g_luck_changes.clear();
	g_events.clear();
	aciEscaveDead = 0;
	aciEscaveEmpty = 0;
	NetworkON = 0;
	uvsCurrentWorldUnableBefore = 0;
	aciUpdateCurCredits(50000);
	g_dgdata[DG_EXTERNS::HERE_BOORAWCHICK] = 1;
}

void initFreshDiagen() {
	delete dgD;
	dgD = new DiagenDispatcher();
	dgD->init();
	resetState();
}

std::vector<std::string> readDialogue() {
	std::vector<std::string> molecules;
	int guard = 0;
	while (!dgD->isEnd() && guard++ < 200) {
		dgD->getNextPhrase();
		if (dgD->currentR && dgD->currentR->currentM) {
			std::string name = dgD->currentR->currentM->name;
			if (molecules.empty() || molecules.back() != name)
				molecules.push_back(name);
		}
	}
	check(guard < 200, "Dialogue session did not terminate");
	return molecules;
}

std::vector<std::string> runFullSession(const char *roomName) {
	const int offers = countEvents(AML_ACCEPT_RUBBOX);
	dgD->checkSession(roomName);
	dgD->startSession(roomName);
	auto molecules = readDialogue();
	// Simulate clicking the offered Rubbox before leaving, as in aciGetRubox().
	if (countEvents(AML_ACCEPT_RUBBOX) > offers)
		dgD->onRubboxPickedUp();
	dgD->endSession();
	return molecules;
}

void testAgentRuBeecationDemotesAndResetsProgress() {
	initFreshDiagen();
	dgD->bStatus = 2;
	GamerResult.rubbox = 0;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 2;
	GamerResult.heroin_total = 5;
	GamerResult.shrub_total = 5;
	GamerResult.game_ker_result = 150;
	GamerResult.game_pip_result = 150;
	aciUpdateCurCredits(50000);

	auto ruBeecationMolecules = runFullSession("VigBoo");
	check(
		containsMolecule(ruBeecationMolecules, "Agent ruBeecation"),
		"Expected Agent ruBeecation to trigger"
	);
	check(dgD->bStatus == 0, "Agent ruBeecation must demote bStatus to 0 (Boond)");
	check(aciGetCurCredits() == 600, "Agent ruBeecation must cap credits at 600");
	check(g_luck_changes.empty(), "RuBeecation must not apply bDegradation luck penalty");
	check(GamerResult.heroin_total == 0, "RuBeecation must reset heroin_total");
	check(GamerResult.shrub_total == 0, "RuBeecation must reset shrub_total");
	check(GamerResult.game_ker_result == 0, "RuBeecation must reset game_ker_result");
	check(GamerResult.game_pip_result == 0, "RuBeecation must reset game_pip_result");
	check(countEvents(AML_EXPROPRIATION) == 1, "Agent ruBeecation must confiscate exactly once");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Agent ruBeecation must not swap mechos to Raffa");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Agent ruBeecation must offer a new Rubbox");

	// Next VigBoo visit with Rubbox and kept mechos must greet as Boond and not auto-promote.
	check(GamerResult.rubbox == 1, "Pickup must update the inventory seen by Diagen");
	auto followUpVigBoo = runFullSession("VigBoo");
	check(
		containsMolecule(followUpVigBoo, "Boond Arrival"),
		"Demoted Agent must be greeted as Boond on next VigBoo visit"
	);
	check(
		!containsMolecule(followUpVigBoo, "Agent Arrival"),
		"Demoted Agent must not be greeted as Agent"
	);
	check(
		!containsMolecule(followUpVigBoo, "Commissar Promotion"),
		"Demoted Agent must not immediately re-promote to Commissar"
	);
	check(dgD->bStatus == 0, "bStatus must stay 0 before re-earning promotion");

	// Lampasso with Heroin must no longer treat the player as an Agent.
	g_dgdata[DG_EXTERNS::INV_HEROIN] = 1;
	auto lampassoMolecules = runFullSession("Lampasso");
	check(
		containsMolecule(lampassoMolecules, "Boond Arrival"),
		"Demoted Agent must be greeted as Boond in Lampasso"
	);
	check(
		!containsMolecule(lampassoMolecules, "Heroin in Inventory (Agent)"),
		"Demoted Agent must not trigger Agent-only Heroin dialogue in Lampasso"
	);
	g_dgdata[DG_EXTERNS::INV_HEROIN] = 0;

	// Re-earning Commissar via deliveries must promote to Commissar, not straight to Agent.
	GamerResult.heroin_total = 3;
	GamerResult.shrub_total = 3;
	auto commissarPromo = runFullSession("VigBoo");
	check(
		containsMolecule(commissarPromo, "Commissar Promotion"),
		"Re-earning delivery quota must allow Commissar Promotion"
	);
	check(
		!containsMolecule(commissarPromo, "Agent Promotion"),
		"Re-earning Commissar must not immediately jump to Agent"
	);
	check(dgD->bStatus == 1, "bStatus must advance to 1 (Commissar)");

	// Discounted wasRubeecated threshold (> 50000 beebs instead of 150000) promotes back to Agent.
	aciUpdateCurCredits(50001);
	auto agentPromo = runFullSession("VigBoo");
	check(
		containsMolecule(agentPromo, "Agent Promotion"),
		"wasRubeecated beebs threshold (>50000) must allow Agent Promotion"
	);
	check(dgD->bStatus == 2, "bStatus must advance back to 2 (Agent)");
}

void testCommissarRuBeecationDemotesAndKeepsDiscount() {
	initFreshDiagen();
	dgD->bStatus = 1;
	GamerResult.rubbox = 0;
	GamerResult.heroin_total = 4;
	GamerResult.shrub_total = 4;
	GamerResult.game_ker_result = 120;
	GamerResult.game_pip_result = 120;
	aciUpdateCurCredits(20000);

	auto ruBeecationMolecules = runFullSession("VigBoo");
	check(
		containsMolecule(ruBeecationMolecules, "Commissar ruBeecation"),
		"Expected Commissar ruBeecation to trigger"
	);
	check(dgD->bStatus == 0, "Commissar ruBeecation must demote bStatus to 0 (Boond)");
	check(g_luck_changes.empty(), "Commissar ruBeecation must not penalize luck");
	check(
		GamerResult.heroin_total == 0 && GamerResult.shrub_total == 0,
		"Commissar ruBeecation must reset delivery counters"
	);
	check(
		GamerResult.game_ker_result == 0 && GamerResult.game_pip_result == 0,
		"Commissar ruBeecation must reset sport ratings"
	);
	check(countEvents(AML_EXPROPRIATION) == 1, "Commissar ruBeecation must confiscate once");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 1, "Commissar ruBeecation must swap to Raffa");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Commissar ruBeecation must offer a new Rubbox");

	// Verify discounted 30000 beebs threshold for Commissar Promotion works.
	aciUpdateCurCredits(30000);
	auto promoMolecules = runFullSession("VigBoo");
	check(
		containsMolecule(promoMolecules, "Commissar Promotion"),
		"wasRubeecated beebs threshold (>=30000) must allow Commissar Promotion"
	);
	check(dgD->bStatus == 1, "bStatus must advance to 1 (Commissar)");
}

void testBoondRuBeecationResetsCountersWithoutLuckPenalty() {
	initFreshDiagen();
	dgD->bStatus = 0;
	GamerResult.rubbox = 0;
	GamerResult.heroin_total = 3;
	GamerResult.shrub_total = 3;
	aciUpdateCurCredits(10000);

	auto ruBeecationMolecules = runFullSession("VigBoo");
	check(
		containsMolecule(ruBeecationMolecules, "Boond ruBeecation"),
		"Expected Boond ruBeecation to trigger"
	);
	check(dgD->bStatus == 0, "Boond ruBeecation must keep bStatus at 0");
	check(g_luck_changes.empty(), "Boond ruBeecation must not penalize luck");
	check(
		GamerResult.heroin_total == 0 && GamerResult.shrub_total == 0,
		"Boond ruBeecation must reset delivery counters"
	);
	check(countEvents(AML_EXPROPRIATION) == 1, "Boond ruBeecation must confiscate once");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 1, "Boond ruBeecation must swap to Raffa");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Boond ruBeecation must offer a new Rubbox");
}

void testAgentEarlyExitReentryPreservesMechos() {
	initFreshDiagen();
	dgD->bStatus = 2;
	GamerResult.rubbox = 0;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 2;
	GamerResult.heroin_total = 5;
	GamerResult.shrub_total = 5;
	GamerResult.game_ker_result = 150;
	GamerResult.game_pip_result = 150;
	aciUpdateCurCredits(50000);

	// Visit 1: exit early after the first phrase, before PostCMD (acceptRubbox) runs.
	dgD->checkSession("VigBoo");
	dgD->startSession("VigBoo");
	dgD->getNextPhrase();
	dgD->endSession();

	check(dgD->bStatus == 2, "Early exit before acceptRubbox must keep Agent rank until completed");
	check(countEvents(AML_EXPROPRIATION) == 1, "Early exit must not trigger a second confiscation");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Early exit must not swap Agent mechos to Raffa");
	check(countEvents(AML_ACCEPT_RUBBOX) == 0, "Early exit does not run PostCMD acceptRubbox");

	// Visit 2: re-entering VigBoo still without a Rubbox must re-run Agent ruBeecation (not Boond),
	// keep the mechos, issue the Rubbox, and commit demotion + counter reset on completion.
	g_events.clear();
	auto retryMolecules = runFullSession("VigBoo");
	check(
		containsMolecule(retryMolecules, "Agent ruBeecation"),
		"Re-entering after interrupted Agent ruBeecation must run Agent ruBeecation"
	);
	check(
		!containsMolecule(retryMolecules, "Boond ruBeecation"),
		"Re-entering after interrupted Agent ruBeecation must not run Boond ruBeecation"
	);
	check(countEvents(AML_EXPROPRIATION) == 1, "Retry must confiscate once");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Retry must preserve Agent mechos");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Retry must offer the Rubbox");
	check(dgD->bStatus == 0, "Completing Agent ruBeecation must demote bStatus to 0");
	check(
		GamerResult.heroin_total == 0 && GamerResult.shrub_total == 0,
		"Completing Agent ruBeecation must reset delivery counters"
	);
	check(
		GamerResult.game_ker_result == 0 && GamerResult.game_pip_result == 0,
		"Completing Agent ruBeecation must reset sport ratings"
	);
	check(g_luck_changes.empty(), "Completing Agent ruBeecation must not penalize luck");
}

void testUnclaimedOfferExpiresOnExit() {
	initFreshDiagen();
	dgD->bStatus = 2;
	dgD->checkSession("VigBoo");
	dgD->startSession("VigBoo");
	readDialogue();
	dgD->endSession();
	check(dgD->bStatus == 2, "Leaving an offer unclaimed must not demote the Agent");

	// A later pickup outside ruBeecation must not complete the abandoned offer.
	GamerResult.rubbox = 1;
	dgD->startSession("VigBoo");
	dgD->onRubboxPickedUp();
	check(dgD->bStatus == 2, "Unrelated Rubbox pickup must not demote the Agent");
	dgD->endSession();
}

void testSaveBeforeRubboxPickup() {
	initFreshDiagen();
	dgD->bStatus = 2;
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 2;
	GamerResult.heroin_total = 5;
	GamerResult.game_ker_result = 150;
	dgD->checkSession("VigBoo");
	dgD->startSession("VigBoo");
	readDialogue();
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "Expected a Rubbox offer before saving");

	// Save while the offer is visible, before the separate EV_GET_RUBOX click.
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	const auto path = std::filesystem::temp_directory_path() /
					  ("vangers-rubbox-" + std::to_string(stamp) + ".sav");
	const auto savedResult = GamerResult;
	const int savedCredits = aciGetCurCredits();
	{
		XStream out(path.string().c_str(), XS_OUT);
		dgD->save(out);
	}
	initFreshDiagen();
	GamerResult = savedResult;
	aciUpdateCurCredits(savedCredits);
	g_dgdata[DG_EXTERNS::MECHOS_TYPE] = 2;
	{
		XStream in(path.string().c_str(), XS_IN);
		dgD->load(in);
	}
	std::filesystem::remove(path);

	dgD->startSession("VigBoo");
	dgD->getNextPhrase(); // The UI requests the first phrase even when the saved dialogue ended.
	readDialogue();
	dgD->endSession();
	check(dgD->bStatus == 2, "Loading an unclaimed offer must keep Agent rank");
	check(
		GamerResult.heroin_total == 5 && GamerResult.game_ker_result == 150,
		"An unclaimed offer must not reset progress"
	);

	auto retry = runFullSession("VigBoo");
	check(containsMolecule(retry, "Agent ruBeecation"), "Agent must be able to retry after load");
	check(countEvents(AML_ACCEPT_RUBBOX) == 1, "The retry must offer one replacement");
	check(countEvents(AML_CHANGE_TO_RAFFA) == 0, "Loading before pickup must not cost the mechos");
	check(dgD->bStatus == 0, "Picking up the replacement on retry must demote the Agent");
}

void runSuiteForLanguage(int language, const char *locale) {
	g_lang = language;
	vangers::localization::request_locale(locale);
	testAgentRuBeecationDemotesAndResetsProgress();
	testCommissarRuBeecationDemotesAndKeepsDiscount();
	testBoondRuBeecationResetsCountersWithoutLuckPenalty();
	testAgentEarlyExitReentryPreservesMechos();
	testUnclaimedOfferExpiresOnExit();
	testSaveBeforeRubboxPickup();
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
void aciOpenWorldLink(int, int) {}
void OpenCrypt(int, int) {}
void uvsLuckChange(int val) {
	g_luck_changes.push_back(val);
}
void uvsSetTownName(const char *) {}
char *uvsGetLarvaWorld(int) {
	static char worldName[] = "Fostral";
	return worldName;
}
int uvsgetDGdata(int code) {
	switch (code) {
	case DG_EXTERNS::BEEBS:
		return aciGetCurCredits();
	case DG_EXTERNS::INV_RUBBOX:
		return GamerResult.rubbox;
	case DG_EXTERNS::HEROIN_DELIVERY:
		return GamerResult.heroin_total;
	case DG_EXTERNS::SHRUB_DELIVERY:
		return GamerResult.shrub_total;
	case DG_EXTERNS::KER_RATING:
		return GamerResult.game_ker_result;
	case DG_EXTERNS::PIP_RATING:
		return GamerResult.game_pip_result;
	default:
		return (code >= 0 && code < DG_EXTERNS::MAX) ? g_dgdata[code] : 0;
	}
}
int getPreviousCycle(int) {
	return 0;
}
int isCycleExist(int, char) {
	return 1;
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
void addInfernalsKill2Protractor(void) {}
void addSpectorsKill2Messiah(void) {}
int isMessiahSpectorsKillActive(void) {
	return 0;
}
int isSpummyDeath(void) {
	return 0;
}
void uvsBoorawchickZero(void) {}
int aciWorldLinkExist(int, int, int) {
	return 0;
}

int main() {
	runSuiteForLanguage(RUSSIAN, "ru");
	runSuiteForLanguage(ENGLISH, "en");
	runSuiteForLanguage(ENGLISH, "ja");
	delete dgD;
	return 0;
}
