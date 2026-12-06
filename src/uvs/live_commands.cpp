#include "live_commands.h"

#include "live_inventory.h"

#include <iostream>

#include "univang.h"

namespace vangers::uvs {
namespace {

bool ValidItemType(int type) noexcept {
	return type >= 0 && type < MAX_ITEM_TYPE && uvsItemTable != nullptr &&
		   uvsItemTable[type] != nullptr;
}

const uvsMechosType *MechType(const uvsVanger *vanger) noexcept {
	if (vanger == nullptr || vanger->Pmechos == nullptr || uvsMechosTable == nullptr) {
		return nullptr;
	}
	const int type = vanger->Pmechos->type;
	if (type < 0 || type >= MAX_MECHOS_TYPE || uvsMechosTable[type] == nullptr) {
		return nullptr;
	}
	return uvsMechosTable[type];
}

void CollectUsedSlots(const uvsVanger *vanger, int used[4]) noexcept {
	used[0] = used[1] = used[2] = used[3] = 0;
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (!ValidItemType(item->type)) {
			continue;
		}
		const int size = uvsItemTable[item->type]->size;
		if (size >= 0 && size < 4) {
			++used[size];
		}
	}
}

int CountItems(const uvsVanger *vanger, int type) noexcept {
	int count = 0;
	for (listElem *element = vanger->Pitem; element != nullptr; element = element->next) {
		const uvsItem *item = static_cast<const uvsItem *>(element);
		if (item->type == type) {
			++count;
		}
	}
	return count;
}

} // namespace

int FindItemType(std::string_view name) noexcept {
	if (uvsItemTable == nullptr || MAX_ITEM_TYPE <= 0) {
		return -1;
	}
	for (int type = 0; type < MAX_ITEM_TYPE; ++type) {
		const uvsItemType *entry = uvsItemTable[type];
		if (entry != nullptr && entry->name != nullptr && name == entry->name) {
			return type;
		}
	}
	return -1;
}

bool AddItems(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}
	if (uvsItemTable == nullptr) {
		if (error != nullptr) {
			*error = "item table is not loaded";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}

	const uvsMechosType *mech = MechType(vanger);
	if (mech == nullptr) {
		if (error != nullptr) {
			*error = "live actor has no mech";
		}
		return false;
	}

	const int size = uvsItemTable[type]->size;
	if (size < 0 || size >= 4) {
		if (error != nullptr) {
			*error = "invalid item slot size";
		}
		return false;
	}

	int used[4];
	CollectUsedSlots(vanger, used);
	if (!FitsItemBox(mech->box, used, size, count)) {
		if (error != nullptr) {
			*error = "live inventory is full";
		}
		return false;
	}

	for (int i = 0; i < count; ++i) {
		uvsItem *created = new uvsItem(type);
		vanger->addItem(created, 1);
	}
	return true;
}

bool RemoveItems(uvsVanger *vanger, std::string_view item, int count, std::string *error) {
	if (vanger == nullptr) {
		if (error != nullptr) {
			*error = "live actor is unavailable";
		}
		return false;
	}
	if (count <= 0) {
		if (error != nullptr) {
			*error = "item count must be positive";
		}
		return false;
	}

	const int type = FindItemType(item);
	if (!ValidItemType(type)) {
		if (error != nullptr) {
			*error = "unknown item: " + std::string(item);
		}
		return false;
	}
	if (CountItems(vanger, type) < count) {
		if (error != nullptr) {
			*error = "live actor does not own enough items";
		}
		return false;
	}

	int remaining = count;
	listElem *element = vanger->Pitem;
	while (element != nullptr && remaining > 0) {
		listElem *next = element->next;
		uvsItem *entry = static_cast<uvsItem *>(element);
		if (entry->type == type) {
			entry->delink(vanger->Pitem);
			delete entry;
			--remaining;
		}
		element = next;
	}
	return true;
}

} // namespace vangers::uvs
