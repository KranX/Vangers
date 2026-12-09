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

uvsItemType **uvsItemTable = MakeTable(2);
int MAX_ITEM_TYPE = 2;

int main() {
	using vangers::uvs::AppendItemDefinitions;
	using vangers::uvs::LiveItemDefinition;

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
	Check(uvsItemTable[2] != nullptr && std::strcmp(uvsItemTable[2]->name, "MOD_GOODS") == 0,
		  "first mod item name");
	Check(uvsItemTable[2] != nullptr && uvsItemTable[2]->type == UVS_ITEM_STATUS::GOODS,
		  "first mod item status");
	Check(uvsItemTable[2] != nullptr && uvsItemTable[2]->size == 2, "first mod item size");
	Check(uvsItemTable[2] != nullptr && uvsItemTable[2]->param1 == 7, "first mod item param1");
	Check(
		uvsItemTable[2] != nullptr && uvsItemTable[2]->SteelerTypeFull != 0 &&
			uvsItemTable[2]->SteelerTypeEmpty != 0 &&
			uvsItemTable[2]->SteelerTypeFull != uvsItemTable[2]->SteelerTypeEmpty,
		"default steeler types are assigned uniquely"
	);
	Check(uvsItemTable[3] != nullptr && std::strcmp(uvsItemTable[3]->name, "MOD_WEAPON") == 0,
		  "second mod item name");
	Check(uvsItemTable[3] != nullptr && uvsItemTable[3]->SteelerTypeFull == 101,
		  "second mod item steeler type");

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
	Check(uvsItemTable[4] != nullptr && std::strcmp(uvsItemTable[4]->name, "MOD_NEW") == 0,
		  "appended item name");

	// Nothing valid means no table change.
	const int before = MAX_ITEM_TYPE;
	warnings.clear();
	definitions = {
		Definition("BAD_ONE", 0, 1, 1),
		Definition("BAD_TWO", UVS_ITEM_STATUS::GOODS, -1, 1),
	};
	Check(AppendItemDefinitions(definitions, &warnings, &error), "invalid-only batch succeeds", error);
	Check(warnings.size() == 2, "invalid-only batch reports entries");
	Check(MAX_ITEM_TYPE == before, "invalid-only batch leaves the table unchanged");

	// Empty input is a no-op.
	warnings.clear();
	Check(AppendItemDefinitions({}, &warnings, &error), "empty batch succeeds", error);
	Check(MAX_ITEM_TYPE == before, "empty batch leaves the table unchanged");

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

	for (int index = 0; index < MAX_ITEM_TYPE; ++index) {
		delete uvsItemTable[index];
	}
	delete[] uvsItemTable;

	return failures == 0 ? 0 : 1;
}
