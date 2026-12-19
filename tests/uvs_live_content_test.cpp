#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "uvs/live_content.h"
#include "uvs/univang.h"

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

uvsItemType *MakeItem(const char *name, int type) {
	uvsItemType *item = new uvsItemType;
	item->name = new char[std::strlen(name) + 1];
	std::strcpy(item->name, name);
	item->type = type;
	return item;
}

uvsItemType **MakeTable(int count) {
	uvsItemType **table = new uvsItemType *[count];
	for (int index = 0; index < count; ++index) {
		table[index] = nullptr;
	}
	return table;
}

uvsMechosType *MakeMech(const char *name, int type) {
	uvsMechosType *mech = new uvsMechosType;
	mech->name = new char[std::strlen(name) + 1];
	std::strcpy(mech->name, name);
	mech->type = type;
	return mech;
}

uvsMechosType **MakeMechTable(int count) {
	uvsMechosType **table = new uvsMechosType *[count];
	for (int index = 0; index < count; ++index) {
		table[index] = nullptr;
	}
	return table;
}

uvsWorld *MakeWorld(const char *name, int x_power, int y_power) {
	uvsWorld *world = new uvsWorld;
	world->name = new char[std::strlen(name) + 1];
	std::strcpy(world->name, name);
	world->x_size = 1 << x_power;
	world->y_size = 1 << y_power;
	return world;
}

vangers::uvs::LiveMechDefinition MechDefinition(const char *name, int type, int category) {
	vangers::uvs::LiveMechDefinition definition;
	definition.name = name;
	definition.model = "MODEL";
	definition.type = type;
	definition.category = category;
	return definition;
}

vangers::uvs::LiveItemDefinition Definition(
	const char *name,
	int type,
	int size,
	int count,
	int steeler_full = 0,
	int steeler_empty = 0,
	int param1 = 0,
	int param2 = 0
) {
	vangers::uvs::LiveItemDefinition definition;
	definition.name = name;
	definition.type = type;
	definition.size = size;
	definition.count = count;
	definition.steeler_full = steeler_full;
	definition.steeler_empty = steeler_empty;
	definition.param1 = param1;
	definition.param2 = param2;
	return definition;
}

} // namespace

namespace vangers::legacy {
LegacyRuntime &runtime() {
	static LegacyRuntime state;
	return state;
}
} // namespace vangers::legacy

uvsItemType **&uvsItemTable = vangers::legacy::item_table();
int &MAX_ITEM_TYPE = vangers::legacy::max_item_type();
uvsMechosType **&uvsMechosTable = vangers::legacy::mechos_table();
int &MAX_MECHOS_TYPE = vangers::legacy::max_mechos_type();
uvsWorld **WorldTable = vangers::legacy::world_table();

// The real destructors live in univang.cpp, which this table-level test does
// not link. The fake objects are intentionally leaked for the test process.
uvsWorld::~uvsWorld(void) {}
uvsSpot::~uvsSpot(void) {}
uvsPassage::~uvsPassage(void) {}
uvsEscave::~uvsEscave(void) {}
uvsTabuTaskType::~uvsTabuTaskType(void) {}
uvsShop::~uvsShop(void) {}
void uvsShop::addItem(uvsItem *item) {
	((listElem *)item)->link(Pitem);
}
void uvsMechos::sort(void) {}
listElem *PassageTail = nullptr;
listElem *EscaveTail = nullptr;
listElem *SpotTail = nullptr;
listElem *TabuTaskTypeTail = nullptr;
int MAX_TABUTASK = 0;
int &BaseWorldCount = vangers::legacy::base_world_count();

bool uvsAppendWorld(uvsWorld *world) {
	for (int index = 0; index < WORLD_MAX; ++index) {
		if (WorldTable[index] == nullptr) {
			world->gIndex = index;
			WorldTable[index] = world;
			return true;
		}
	}
	return false;
}

void uvsCopyWorldColorTables(int, int) {}
void uvsSetWorldLightParam(int, int, int, int) {}
bool uvsCloneBunchForTown(uvsEscave *town, const uvsEscave *template_town) {
	if (town == nullptr || template_town == nullptr || template_town->Pbunch == nullptr) {
		return false;
	}
	town->Pbunch = template_town->Pbunch;
	return true;
}

void listElem::link(listElem *&tail) {
	if (!tail) {
		tail = this;
	} else {
		tail->prev->next = this;
		prev = tail->prev;
	}
	next = nullptr;
	tail->prev = this;
}

listElem *listElem::seekName(const char *name) {
	for (listElem *entry = this; entry != nullptr; entry = entry->next) {
		const char *entry_name = entry->GetName();
		if (entry_name != nullptr && std::strcmp(entry_name, name) == 0) {
			return entry;
		}
	}
	return nullptr;
}
int MAX_MECHOS_MAIN = 2;
int MAX_MECHOS_RAFFA = 1;
int MAX_MECHOS_CONSTRACTOR = 1;

int main() {
	using vangers::uvs::AppendItemDefinitions;
	using vangers::uvs::AppendMechDefinitions;
	using vangers::uvs::ApplyPassageDefinitions;
	using vangers::uvs::ApplyTabutaskDefinitions;
	using vangers::uvs::ApplyTownAdditions;
	using vangers::uvs::ApplyTownDefinitions;
	using vangers::uvs::ApplyWorldAdditions;
	using vangers::uvs::ApplyWorldDefinitions;
	using vangers::uvs::LiveItemDefinition;
	using vangers::uvs::LiveMechDefinition;
	using vangers::uvs::LivePassageDefinition;
	using vangers::uvs::LiveTabutaskOfferDefinition;
	using vangers::uvs::LiveTownDefinition;
	using vangers::uvs::LiveWorldDefinition;

	uvsItemTable = MakeTable(2);
	MAX_ITEM_TYPE = 2;
	uvsMechosTable = MakeMechTable(4);
	MAX_MECHOS_TYPE = 4;
	BaseWorldCount = 0;

	uvsItemTable[0] = MakeItem("BASE_GOODS", UVS_ITEM_STATUS::GOODS);
	uvsItemTable[1] = MakeItem("BASE_WEAPON", UVS_ITEM_STATUS::WEAPON);
	uvsItemType *const base_goods = uvsItemTable[0];
	uvsItemType *const base_weapon = uvsItemTable[1];

	std::vector<std::string> warnings;
	std::string error;
	std::vector<LiveItemDefinition> definitions{
		Definition("MOD_GOODS", UVS_ITEM_STATUS::GOODS, 2, 5, 0, 0, 7, 9),
		Definition("MOD_WEAPON", UVS_ITEM_STATUS::WEAPON, 1, 1, 101, 102, 1, 2),
	};
	error.clear();
	Check(AppendItemDefinitions(definitions, &warnings, &error), "append valid items", error);
	Check(warnings.empty(), "valid items produce no warnings");
	Check(MAX_ITEM_TYPE == 4, "append grows the table");
	Check(uvsItemTable[0] == base_goods, "base item 0 keeps its slot");
	Check(uvsItemTable[1] == base_weapon, "base item 1 keeps its slot");
	Check(
		uvsItemTable[2] != nullptr && std::strcmp(uvsItemTable[2]->name, "MOD_GOODS") == 0,
		"first mod item name"
	);
	Check(
		uvsItemTable[2] != nullptr && uvsItemTable[2]->type == UVS_ITEM_STATUS::GOODS,
		"first mod item status"
	);
	Check(uvsItemTable[2] != nullptr && uvsItemTable[2]->size == 2, "first mod item size");
	Check(uvsItemTable[2] != nullptr && uvsItemTable[2]->param1 == 7, "first mod item param1");
	Check(
		uvsItemTable[2] != nullptr && uvsItemTable[2]->SteelerTypeFull != 0 &&
			uvsItemTable[2]->SteelerTypeEmpty != 0 &&
			uvsItemTable[2]->SteelerTypeFull != uvsItemTable[2]->SteelerTypeEmpty,
		"default steeler types are assigned uniquely"
	);
	Check(
		uvsItemTable[3] != nullptr && std::strcmp(uvsItemTable[3]->name, "MOD_WEAPON") == 0,
		"second mod item name"
	);
	Check(
		uvsItemTable[3] != nullptr && uvsItemTable[3]->SteelerTypeFull == 101,
		"second mod item steeler type"
	);

	// Duplicates and invalid entries are skipped independently.
	warnings.clear();
	definitions = {
		Definition("BASE_GOODS", UVS_ITEM_STATUS::GOODS, 1, 1),
		Definition("MOD_GOODS", UVS_ITEM_STATUS::GOODS, 1, 1),
		Definition("INVALID_STATUS", 120, 1, 1),
		Definition("INVALID_SIZE", UVS_ITEM_STATUS::GOODS, 4, 1),
		Definition("INVALID_COUNT", UVS_ITEM_STATUS::GOODS, 1, -1),
		Definition("MOD_NEW", UVS_ITEM_STATUS::DEVICE, 0, 1, 55, 56),
	};
	Check(AppendItemDefinitions(definitions, &warnings, &error), "mixed items are reported", error);
	Check(warnings.size() == 5, "five entries are skipped");
	Check(MAX_ITEM_TYPE == 5, "one valid entry is appended");
	Check(
		uvsItemTable[4] != nullptr && std::strcmp(uvsItemTable[4]->name, "MOD_NEW") == 0,
		"appended item name"
	);

	// Nothing valid means no table change.
	const int before = MAX_ITEM_TYPE;
	warnings.clear();
	definitions = {
		Definition("BAD_ONE", 0, 1, 1),
		Definition("BAD_TWO", UVS_ITEM_STATUS::GOODS, -1, 1),
	};
	Check(
		AppendItemDefinitions(definitions, &warnings, &error), "invalid-only batch succeeds", error
	);
	Check(warnings.size() == 2, "invalid-only batch reports entries");
	Check(MAX_ITEM_TYPE == before, "invalid-only batch leaves the table unchanged");

	// Empty input is a no-op.
	warnings.clear();
	Check(AppendItemDefinitions({}, &warnings, &error), "empty batch succeeds", error);
	Check(MAX_ITEM_TYPE == before, "empty batch leaves the table unchanged");

	// A scripted item can enter a legacy shop list with a buy/sell price.
	uvsEscave *shop_town = new uvsEscave;
	shop_town->name = new char[10];
	std::strcpy(shop_town->name, "TEST_TOWN");
	shop_town->Pshop = new uvsShop;
	shop_town->Pshop->Price = new int[MAX_ITEM_TYPE * 3]();
	shop_town->Pshop->ItemHere = new char[MAX_ITEM_TYPE]();
	shop_town->link(EscaveTail);
	LiveItemDefinition priced = Definition("MOD_SHOP", UVS_ITEM_STATUS::DEVICE, 0, 1, 77, 78);
	priced.shop = "TEST_TOWN";
	priced.price = 250;
	priced.sell_price = 100;
	warnings.clear();
	Check(AppendItemDefinitions({priced}, &warnings, &error), "append shop item", error);
	Check(MAX_ITEM_TYPE == before + 1, "shop item grows the table");
	const int shop_index = MAX_ITEM_TYPE - 1;
	Check(shop_town->Pshop->Price[MAX_ITEM_TYPE + shop_index] == 100, "shop item sell price");
	Check(shop_town->Pshop->Price[MAX_ITEM_TYPE * 2 + shop_index] == 250, "shop item buy price");
	Check(shop_town->Pshop->ItemHere[shop_index] == 1, "shop item availability");
	bool shop_item_found = false;
	for (listElem *entry = shop_town->Pshop->Pitem; entry != nullptr; entry = entry->next) {
		if (static_cast<uvsItem *>(entry)->type == shop_index) {
			shop_item_found = true;
		}
	}
	Check(shop_item_found, "shop item enters the legacy Pitem list");

	// Missing live table is a structural error.
	uvsItemType **saved_table = uvsItemTable;
	const int saved_count = MAX_ITEM_TYPE;
	uvsItemTable = nullptr;
	MAX_ITEM_TYPE = 0;
	error.clear();
	Check(!AppendItemDefinitions(definitions, nullptr, &error), "missing table fails");
	Check(!error.empty(), "missing table reports an error");
	uvsItemTable = saved_table;
	MAX_ITEM_TYPE = saved_count;

	// World replacements patch existing slots and never add a world.
	WorldTable[0] = MakeWorld("BASE_WORLD", 11, 14);
	WorldTable[1] = MakeWorld("SECOND_WORLD", 10, 10);
	std::vector<std::string> world_warnings;
	auto make_world = [](const char *name, int x_power, int y_power) {
		LiveWorldDefinition world;
		world.name = name;
		world.x_power = x_power;
		world.y_power = y_power;
		return world;
	};
	std::vector<LiveWorldDefinition> worlds{
		make_world("BASE_WORLD", 12, 13),
		make_world("MISSING_WORLD", 4, 4),
		make_world("SECOND_WORLD", 1, 2),
		make_world("SECOND_WORLD", 3, 3),
	};
	error.clear();
	Check(ApplyWorldDefinitions(worlds, &world_warnings, &error), "apply valid worlds", error);
	Check(world_warnings.size() == 2, "unknown and duplicate worlds are skipped");
	Check(
		WorldTable[0] != nullptr && WorldTable[0]->x_size == (1 << 12) &&
			WorldTable[0]->y_size == (1 << 13),
		"world replacement patches the existing slot"
	);
	Check(
		WorldTable[1] != nullptr && WorldTable[1]->x_size == 2 && WorldTable[1]->y_size == 4,
		"first world replacement wins"
	);
	Check(WorldTable[2] == nullptr, "world replacement never adds a slot");

	world_warnings.clear();
	Check(ApplyWorldDefinitions({}, &world_warnings, &error), "empty world batch succeeds");
	Check(world_warnings.empty(), "empty world batch produces no warnings");

	uvsWorld *saved_worlds[WORLD_MAX] = {};
	for (int index = 0; index < WORLD_MAX; ++index) {
		saved_worlds[index] = WorldTable[index];
		WorldTable[index] = nullptr;
	}
	error.clear();
	Check(!ApplyWorldDefinitions(worlds, nullptr, &error), "missing world table fails");
	Check(!error.empty(), "missing world table reports an error");
	for (int index = 0; index < WORLD_MAX; ++index) {
		WorldTable[index] = saved_worlds[index];
	}

	// Pack worlds are appended after the base slots and can use a template for
	// size/light defaults. Existing names are skipped on save load.
	LiveWorldDefinition added_world;
	added_world.name = "MOD_WORLD";
	added_world.add = true;
	added_world.x_power = 4;
	added_world.y_power = 5;
	added_world.template_name = "BASE_WORLD";
	added_world.light[0] = 210;
	added_world.light[1] = 240;
	added_world.light[2] = 180;
	world_warnings.clear();
	error.clear();
	Check(
		ApplyWorldAdditions({added_world}, &world_warnings, &error), "apply world addition", error
	);
	Check(world_warnings.empty(), "valid world addition produces no warnings");
	Check(
		WorldTable[2] != nullptr && WorldTable[2]->name != nullptr &&
			std::strcmp(WorldTable[2]->name, "MOD_WORLD") == 0 && WorldTable[2]->gIndex == 2 &&
			WorldTable[2]->x_size == 16 && WorldTable[2]->y_size == 32,
		"world addition is appended"
	);
	world_warnings.clear();
	Check(
		ApplyWorldAdditions({added_world}, &world_warnings, &error),
		"duplicate world addition is a no-op",
		error
	);
	Check(world_warnings.empty(), "duplicate world addition produces no warning");

	uvsEscave *pack_template_town = new uvsEscave;
	pack_template_town->name = new char[std::strlen("PACK_TEMPLATE_TOWN") + 1];
	std::strcpy(pack_template_town->name, "PACK_TEMPLATE_TOWN");
	pack_template_town->Pworld = WorldTable[0];
	pack_template_town->link(EscaveTail);
	LiveTownDefinition pack_world_town;
	pack_world_town.name = "PACK_WORLD_TOWN";
	pack_world_town.world = "MOD_WORLD";
	pack_world_town.x = 2;
	pack_world_town.y = 3;
	pack_world_town.add = true;
	pack_world_town.escave = true;
	pack_world_town.template_name = "PACK_TEMPLATE_TOWN";
	world_warnings.clear();
	error.clear();
	Check(
		ApplyTownAdditions({pack_world_town}, &world_warnings, &error),
		"add town to a pack world",
		error
	);
	Check(world_warnings.empty(), "pack-world town produces no warnings");
	uvsEscave *pack_world_escave = static_cast<uvsEscave *>(
		EscaveTail != nullptr ? EscaveTail->seekName("PACK_WORLD_TOWN") : nullptr
	);
	Check(
		pack_world_escave != nullptr && pack_world_escave->Pworld == WorldTable[2] &&
			WorldTable[2]->escTmax == 1,
		"pack-world town links to the appended world"
	);

	added_world.name = "MOD_WORLD_2";
	added_world.template_name = "MISSING";
	world_warnings.clear();
	Check(
		ApplyWorldAdditions({added_world}, &world_warnings, &error),
		"missing world template still appends",
		error
	);
	Check(world_warnings.size() == 1, "missing world template produces a warning");
	Check(
		WorldTable[3] != nullptr && WorldTable[3]->gIndex == 3, "second world addition is appended"
	);

	// Town replacements reposition existing escaves/spots in linked arrays.
	uvsSpot *town = new uvsSpot;
	town->name = new char[std::strlen("BASE_TOWN") + 1];
	std::strcpy(town->name, "BASE_TOWN");
	town->Pworld = WorldTable[0];
	town->pos_x = 3;
	town->pos_y = 4;
	WorldTable[0]->sptTmax = 1;
	WorldTable[0]->sptT = new uvsSpot *[1];
	WorldTable[0]->sptT[0] = town;

	std::vector<std::string> town_warnings;
	std::vector<LiveTownDefinition> towns{
		{"BASE_TOWN", "", 100, 200},
		{"MISSING_TOWN", "", 1, 1},
		{"BASE_TOWN", "", 300, 400},
	};
	error.clear();
	Check(ApplyTownDefinitions(towns, &town_warnings, &error), "apply valid towns", error);
	Check(town_warnings.size() == 2, "unknown and duplicate towns are skipped");
	Check(town->pos_x == 100 && town->pos_y == 200, "town replacement patches the existing spot");

	town_warnings.clear();
	towns = {{"BASE_TOWN", "", 5000, 1}};
	error.clear();
	Check(ApplyTownDefinitions(towns, &town_warnings, &error), "out-of-bounds town is reported");
	Check(town_warnings.size() == 1, "out-of-bounds town is skipped");
	Check(town->pos_x == 100 && town->pos_y == 200, "out-of-bounds town is unchanged");

	town_warnings.clear();
	Check(ApplyTownDefinitions({}, &town_warnings, &error), "empty town batch succeeds");
	Check(town_warnings.empty(), "empty town batch produces no warnings");

	for (int index = 0; index < WORLD_MAX; ++index) {
		saved_worlds[index] = WorldTable[index];
		WorldTable[index] = nullptr;
	}
	error.clear();
	Check(!ApplyTownDefinitions(towns, nullptr, &error), "missing town world table fails");
	Check(!error.empty(), "missing town world table reports an error");
	for (int index = 0; index < WORLD_MAX; ++index) {
		WorldTable[index] = saved_worlds[index];
	}

	// Passage additions link into the global passage list and bump the source
	// world's array count before the live arrays are built.
	std::vector<std::string> passage_warnings;
	std::vector<LivePassageDefinition> passages{
		{"MOD_PASSAGE", "BASE_WORLD", "SECOND_WORLD", 1, 2},
		{"MOD_TO_MOD_WORLD", "BASE_WORLD", "MOD_WORLD", 3, 4},
		{"MISSING", "NO_WORLD", "SECOND_WORLD", 0, 0},
		{"MOD_PASSAGE", "BASE_WORLD", "SECOND_WORLD", 0, 0},
		{"BAD_POS", "BASE_WORLD", "SECOND_WORLD", 5000, 0},
	};
	error.clear();
	Check(
		ApplyPassageDefinitions(passages, &passage_warnings, &error), "apply valid passages", error
	);
	Check(passage_warnings.size() == 3, "invalid passages are skipped");
	Check(PassageTail != nullptr, "passage is linked");
	if (PassageTail != nullptr) {
		uvsPassage *passage = static_cast<uvsPassage *>(PassageTail);
		Check(
			passage->name != nullptr && std::strcmp(passage->name, "MOD_PASSAGE") == 0,
			"passage name"
		);
		Check(
			passage->Pworld == WorldTable[0] && passage->Poutput == WorldTable[1], "passage worlds"
		);
		Check(passage->pos_x == 1 && passage->pos_y == 2, "passage position");
	}
	Check(WorldTable[0]->pssTmax == 2, "passage world count grows");

	passage_warnings.clear();
	Check(ApplyPassageDefinitions({}, &passage_warnings, &error), "empty passage batch succeeds");
	Check(passage_warnings.empty(), "empty passage batch produces no warnings");

	// Mech insertion keeps the main/raffa/constructor group boundaries.
	uvsMechosType *base_main_0 = MakeMech("BASE_MAIN_0", UVS_CAR_TYPE::LIGHT);
	uvsMechosType *base_main_1 = MakeMech("BASE_MAIN_1", UVS_CAR_TYPE::TRACK);
	uvsMechosType *base_raffa = MakeMech("BASE_RAFFA", UVS_CAR_TYPE::RAFFA);
	uvsMechosType *base_constructor = MakeMech("BASE_CONSTRUCTOR", UVS_CAR_TYPE::SPECIAL);
	uvsMechosTable[0] = base_main_0;
	uvsMechosTable[1] = base_main_1;
	uvsMechosTable[2] = base_raffa;
	uvsMechosTable[3] = base_constructor;

	std::vector<std::string> mech_warnings;
	std::vector<LiveMechDefinition> mechs{
		MechDefinition("MOD_MAIN", UVS_CAR_TYPE::LIGHT, 0),
		MechDefinition("MOD_RAFFA", UVS_CAR_TYPE::RAFFA, 1),
		MechDefinition("MOD_CONSTRUCTOR", UVS_CAR_TYPE::SPECIAL, 2),
	};
	mechs[0].price = 100;
	mechs[0].sell_price = 40;
	mechs[0].box[0] = 2;
	error.clear();
	Check(AppendMechDefinitions(mechs, &mech_warnings, &error), "append valid mechs", error);
	Check(mech_warnings.empty(), "valid mechs produce no warnings");
	Check(
		MAX_MECHOS_MAIN == 3 && MAX_MECHOS_RAFFA == 2 && MAX_MECHOS_CONSTRACTOR == 2 &&
			MAX_MECHOS_TYPE == 7,
		"mech group counts"
	);
	Check(
		uvsMechosTable[0] == base_main_0 && uvsMechosTable[1] == base_main_1,
		"base main mechs keep their slots"
	);
	Check(
		uvsMechosTable[2] != nullptr && std::strcmp(uvsMechosTable[2]->name, "MOD_MAIN") == 0,
		"mod main mech index"
	);
	Check(uvsMechosTable[3] == base_raffa, "base raffa mech shifted");
	Check(
		uvsMechosTable[4] != nullptr && std::strcmp(uvsMechosTable[4]->name, "MOD_RAFFA") == 0,
		"mod raffa mech index"
	);
	Check(uvsMechosTable[5] == base_constructor, "base constructor mech shifted");
	Check(
		uvsMechosTable[6] != nullptr &&
			std::strcmp(uvsMechosTable[6]->name, "MOD_CONSTRUCTOR") == 0,
		"mod constructor mech index"
	);
	Check(uvsMechosTable[2] != nullptr && uvsMechosTable[2]->price == 100, "mech price");
	Check(uvsMechosTable[2] != nullptr && uvsMechosTable[2]->box[0] == 2, "mech box");
	Check(std::strcmp(vangers::uvs::LiveMechModelName(2), "MODEL") == 0, "mech model override");
	Check(
		std::strcmp(vangers::uvs::LiveMechModelName(6), "MODEL") == 0,
		"constructor mech model override"
	);
	Check(
		std::strcmp(vangers::uvs::LiveMechModelName(0), "BASE_MAIN_0") == 0,
		"mech model falls back to the type name"
	);

	mech_warnings.clear();
	mechs = {
		MechDefinition("MOD_MAIN", UVS_CAR_TYPE::LIGHT, 0),
		MechDefinition("BAD_CATEGORY", UVS_CAR_TYPE::LIGHT, 3),
		MechDefinition("BAD_TYPE", 6, 0),
		MechDefinition("MOD_OTHER", UVS_CAR_TYPE::MICROBUS, 0),
	};
	Check(AppendMechDefinitions(mechs, &mech_warnings, &error), "mixed mechs", error);
	Check(mech_warnings.size() == 3, "three mech entries are skipped");
	Check(
		MAX_MECHOS_MAIN == 4 && MAX_MECHOS_RAFFA == 2 && MAX_MECHOS_CONSTRACTOR == 2 &&
			MAX_MECHOS_TYPE == 8,
		"one mech is inserted"
	);
	Check(
		uvsMechosTable[3] != nullptr && std::strcmp(uvsMechosTable[3]->name, "MOD_OTHER") == 0,
		"second mod main mech index"
	);
	Check(uvsMechosTable[4] == base_raffa, "raffa mech shifted again");
	Check(
		uvsMechosTable[7] != nullptr &&
			std::strcmp(uvsMechosTable[7]->name, "MOD_CONSTRUCTOR") == 0,
		"constructor mech stays at the group end"
	);

	// Pack task offers append to the last base task town without moving base
	// task ids. The fake base list has one task owned by TestTown.
	uvsEscave *task_town = new uvsEscave;
	task_town->name = new char[std::strlen("TestTown") + 1];
	std::strcpy(task_town->name, "TestTown");
	task_town->Pworld = WorldTable[0];
	task_town->TabuTaskID = 0;
	task_town->TabuTaskCount = 1;
	task_town->link(EscaveTail);

	uvsTabuTaskType *base_task = new uvsTabuTaskType;
	base_task->item_number = 1;
	base_task->item = new int[1]{0};
	base_task->item_count = new int[1]{1};
	base_task->real_count = new int[1]{0};
	base_task->link(TabuTaskTypeTail);
	MAX_TABUTASK = 1;

	LiveTabutaskOfferDefinition item_offer;
	item_offer.name = "mod:tabutask/courier";
	item_offer.town = "TestTown";
	item_offer.world = "BASE_WORLD";
	item_offer.target = "item";
	item_offer.work = "deliver";
	item_offer.cash = 100;
	item_offer.luck = 5;
	item_offer.cycle = 10;
	item_offer.priority = 1;
	item_offer.items = {"BASE_GOODS"};
	item_offer.counts = {2};

	LiveTabutaskOfferDefinition town_offer;
	town_offer.name = "mod:tabutask/visit";
	town_offer.town = "TestTown";
	town_offer.world = "BASE_WORLD";
	town_offer.target = "escave";
	town_offer.target_town = "TestTown";
	town_offer.work = "go_out";

	std::vector<std::string> task_warnings;
	error.clear();
	Check(
		ApplyTabutaskDefinitions({item_offer, town_offer}, &task_warnings, &error),
		"apply tabutask offers",
		error
	);
	Check(task_warnings.empty(), "valid tabutask offers produce no warnings");
	Check(MAX_TABUTASK == 3, "tabutask offers grow the table");
	Check(task_town->TabuTaskCount == 3, "last task town count grows");
	Check(
		TabuTaskTypeTail != nullptr &&
			static_cast<uvsTabuTaskType *>(TabuTaskTypeTail) == base_task,
		"base task keeps its id"
	);
	uvsTabuTaskType *item_task = static_cast<uvsTabuTaskType *>(base_task->next);
	Check(
		item_task != nullptr && item_task->cash == 100 &&
			item_task->work_on_target == UVS_TABUTASK_WORK::DELIVER &&
			item_task->item_number == 1 && item_task->item[0] == 0 && item_task->item_count[0] == 2,
		"item offer fields"
	);
	uvsTabuTaskType *town_task =
		item_task != nullptr ? static_cast<uvsTabuTaskType *>(item_task->next) : nullptr;
	Check(
		town_task != nullptr && town_task->Ptarget == static_cast<uvsTarget *>(task_town),
		"town offer target"
	);

	// Mid-list insertion: a second base task town keeps its tasks after the
	// first town's range; pack offers for the first town shift it by one.
	uvsEscave *second_task_town = new uvsEscave;
	second_task_town->name = new char[std::strlen("SecondTaskTown") + 1];
	std::strcpy(second_task_town->name, "SecondTaskTown");
	second_task_town->Pworld = WorldTable[0];
	second_task_town->TabuTaskID = 3;
	second_task_town->TabuTaskCount = 1;
	second_task_town->link(EscaveTail);
	uvsTabuTaskType *second_base_task = new uvsTabuTaskType;
	second_base_task->link(TabuTaskTypeTail);
	++MAX_TABUTASK;

	LiveTabutaskOfferDefinition mid_offer = item_offer;
	mid_offer.name = "mod:tabutask/mid";
	mid_offer.work = "mod:tabutask_work/scan";
	mid_offer.work_id = 20;
	task_warnings.clear();
	error.clear();
	Check(
		ApplyTabutaskDefinitions({mid_offer}, &task_warnings, &error),
		"mid-list tabutask offer applies",
		error
	);
	Check(task_warnings.empty(), "mid-list offer produces no warnings");
	Check(MAX_TABUTASK == 5, "mid-list offer grows the table");
	Check(task_town->TabuTaskCount == 4, "first town range grows");
	Check(second_task_town->TabuTaskID == 4, "later task town id shifts by the inserted count");
	uvsTabuTaskType *mid_task = static_cast<uvsTabuTaskType *>(town_task->next);
	Check(
		mid_task != nullptr && mid_task->work_on_target == 20,
		"custom work id is stored on the task"
	);
	Check(
		mid_task != nullptr && mid_task->next == second_base_task &&
			second_base_task->next == nullptr,
		"mid-list task is inserted before the later town range"
	);

	LiveTabutaskOfferDefinition second_offer = town_offer;
	second_offer.name = "mod:tabutask/second";
	second_offer.town = "SecondTaskTown";
	task_warnings.clear();
	error.clear();
	Check(
		ApplyTabutaskDefinitions({second_offer}, &task_warnings, &error),
		"second task town offer applies",
		error
	);
	Check(task_warnings.empty(), "second town offer produces no warnings");
	Check(MAX_TABUTASK == 6, "second town offer grows the table");
	Check(second_task_town->TabuTaskCount == 2, "second town range grows");
	Check(
		second_base_task->next != nullptr &&
			static_cast<uvsTabuTaskType *>(second_base_task->next)->next == nullptr,
		"second town offer is appended after its base task"
	);

	task_warnings.clear();
	LiveTabutaskOfferDefinition wrong_town = item_offer;
	wrong_town.town = "OtherTown";
	error.clear();
	Check(
		ApplyTabutaskDefinitions({wrong_town}, &task_warnings, &error),
		"wrong town offer is skipped",
		error
	);
	Check(task_warnings.size() == 1, "wrong town produces a warning");
	Check(MAX_TABUTASK == 6, "skipped offer does not grow the table");

	task_warnings.clear();
	LiveTabutaskOfferDefinition bad_item = item_offer;
	bad_item.name = "mod:tabutask/bad";
	bad_item.items = {"MISSING_ITEM"};
	error.clear();
	Check(
		ApplyTabutaskDefinitions({bad_item}, &task_warnings, &error),
		"unknown item offer is skipped",
		error
	);
	Check(task_warnings.size() == 1, "unknown item produces a warning");
	Check(MAX_TABUTASK == 6, "unknown item does not grow the table");

	// New towns clone a template before the per-world arrays are linked.
	LiveTownDefinition town_add;
	town_add.name = "MOD_TOWN";
	town_add.world = "BASE_WORLD";
	town_add.x = 10;
	town_add.y = 20;
	town_add.add = true;
	town_add.escave = true;
	town_add.template_name = "TestTown";
	std::vector<std::string> town_add_warnings;
	error.clear();
	Check(
		ApplyTownAdditions({town_add}, &town_add_warnings, &error), "add town from template", error
	);
	Check(town_add_warnings.empty(), "valid town addition produces no warnings");
	uvsEscave *added_town = static_cast<uvsEscave *>(
		EscaveTail != nullptr ? EscaveTail->seekName("MOD_TOWN") : nullptr
	);
	Check(
		added_town != nullptr && added_town->Pworld == WorldTable[0] && added_town->pos_x == 10 &&
			added_town->pos_y == 20,
		"added town fields"
	);
	Check(
		WorldTable[0] != nullptr && WorldTable[0]->escTmax == 1,
		"added town grows the world town count"
	);
	town_add_warnings.clear();
	error.clear();
	Check(
		ApplyTownAdditions({town_add}, &town_add_warnings, &error),
		"duplicate town addition is a no-op",
		error
	);
	Check(town_add_warnings.empty(), "duplicate town addition produces no warning");
	town_add.template_name = "MISSING";
	town_add.name = "MOD_TOWN_2";
	town_add_warnings.clear();
	error.clear();
	Check(
		ApplyTownAdditions({town_add}, &town_add_warnings, &error),
		"unknown town template is skipped",
		error
	);
	Check(town_add_warnings.size() == 1, "unknown town template produces a warning");
	Check(EscaveTail->seekName("MOD_TOWN_2") == nullptr, "unknown template adds no town");
	uvsMechosType **saved_mech_table = uvsMechosTable;
	const int saved_mech_count = MAX_MECHOS_TYPE;
	uvsMechosTable = nullptr;
	MAX_MECHOS_TYPE = 0;
	error.clear();
	Check(!AppendMechDefinitions(mechs, nullptr, &error), "missing mech table fails");
	Check(!error.empty(), "missing mech table reports an error");
	uvsMechosTable = saved_mech_table;
	MAX_MECHOS_TYPE = saved_mech_count;

	for (int index = 0; index < MAX_MECHOS_TYPE; ++index) {
		delete uvsMechosTable[index];
	}
	delete[] uvsMechosTable;

	for (int index = 0; index < MAX_ITEM_TYPE; ++index) {
		delete uvsItemTable[index];
	}
	delete[] uvsItemTable;

	return failures == 0 ? 0 : 1;
}
