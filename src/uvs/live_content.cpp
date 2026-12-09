#include "live_content.h"

#include <iostream>

#include "univang.h"

#include <cstring>
#include <string_view>

namespace vangers::uvs {
namespace {

bool ValidItemStatus(int type) {
	return type >= UVS_ITEM_STATUS::ARTIFACT && type <= UVS_ITEM_STATUS::MECHOS_PART;
}

bool ValidateDefinition(const LiveItemDefinition &definition, std::string *reason) {
	if (definition.name.empty() || definition.name.size() > 64) {
		*reason = "item name must be 1..64 bytes";
		return false;
	}
	if (definition.name.find('\0') != std::string::npos) {
		*reason = "item name must not contain NUL";
		return false;
	}
	if (!ValidItemStatus(definition.type)) {
		*reason = "item status must be 1..8";
		return false;
	}
	if (definition.size < 0 || definition.size > 3) {
		*reason = "item size must be 0..3";
		return false;
	}
	if (definition.count < 0 || definition.steeler_full < 0 ||
		definition.steeler_empty < 0) {
		*reason = "item count/steeler fields must be non-negative";
		return false;
	}
	return true;
}

bool HasName(const std::vector<uvsItemType *> &items, std::string_view name) {
	for (const uvsItemType *item : items) {
		if (item != nullptr && item->name != nullptr && name == item->name) {
			return true;
		}
	}
	return false;
}

} // namespace

bool AppendItemDefinitions(
	const std::vector<LiveItemDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	if (uvsItemTable == nullptr || MAX_ITEM_TYPE < 0) {
		if (error != nullptr) {
			*error = "live item table is not loaded";
		}
		return false;
	}

	std::vector<uvsItemType *> created;
	created.reserve(definitions.size());
	int next_steeler = 1;
	for (int index = 0; index < MAX_ITEM_TYPE; ++index) {
		const uvsItemType *item = uvsItemTable[index];
		if (item != nullptr) {
			next_steeler = std::max(next_steeler, item->SteelerTypeFull + 1);
			next_steeler = std::max(next_steeler, item->SteelerTypeEmpty + 1);
		}
	}
	for (const LiveItemDefinition &definition : definitions) {
		std::string reason;
		if (!ValidateDefinition(definition, &reason)) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		bool duplicate = false;
		for (int index = 0; index < MAX_ITEM_TYPE; ++index) {
			const uvsItemType *item = uvsItemTable[index];
			if (item != nullptr && item->name != nullptr && definition.name == item->name) {
				duplicate = true;
				break;
			}
		}
		if (!duplicate) {
			duplicate = HasName(created, definition.name);
		}
		if (duplicate) {
			if (warnings != nullptr) {
				warnings->push_back("item already exists: " + definition.name);
			}
			continue;
		}

		uvsItemType *item = new uvsItemType;
		item->name = new char[definition.name.size() + 1];
		std::memcpy(item->name, definition.name.data(), definition.name.size());
		item->name[definition.name.size()] = '\0';
		item->type = definition.type;
		item->SteelerTypeFull =
			definition.steeler_full == 0 ? next_steeler++ : definition.steeler_full;
		item->SteelerTypeEmpty =
			definition.steeler_empty == 0 ? next_steeler++ : definition.steeler_empty;
		item->size = definition.size;
		item->count = definition.count;
		item->param1 = definition.param1;
		item->param2 = definition.param2;
		item->gamer_use = 0;
		created.push_back(item);
	}

	if (created.empty()) {
		return true;
	}

	const int base_count = MAX_ITEM_TYPE;
	uvsItemType **table = new uvsItemType *[base_count + static_cast<int>(created.size())];
	for (int index = 0; index < base_count; ++index) {
		table[index] = uvsItemTable[index];
	}
	for (std::size_t index = 0; index < created.size(); ++index) {
		table[base_count + index] = created[index];
	}
	delete[] uvsItemTable;
	uvsItemTable = table;
	MAX_ITEM_TYPE = base_count + static_cast<int>(created.size());
	return true;
}

} // namespace vangers::uvs
