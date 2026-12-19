#include "live_content.h"

#include <iostream>

#include "core/tabutask_names.h"
#include "univang.h"

extern int MAX_MECHOS_MAIN;
extern int MAX_MECHOS_RAFFA;
extern int MAX_MECHOS_CONSTRACTOR;

#include <algorithm>
#include <cstring>
#include <string_view>
#include <unordered_map>

extern listElem *PassageTail;
extern listElem *EscaveTail;
extern listElem *SpotTail;
extern listElem *TabuTaskTypeTail;
extern int MAX_TABUTASK;

namespace vangers::uvs {
namespace {

std::unordered_map<int, std::string> g_mech_models;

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
	if (definition.count < 0 || definition.steeler_full < 0 || definition.steeler_empty < 0) {
		*reason = "item count/steeler fields must be non-negative";
		return false;
	}
	if (definition.price < 0 || definition.sell_price < 0) {
		*reason = "item price/sell values must be non-negative";
		return false;
	}
	if (definition.shop.size() > 96 || definition.shop.find('\0') != std::string::npos ||
		definition.shop.find("..") != std::string::npos ||
		definition.shop.find('/') != std::string::npos ||
		definition.shop.find('\\') != std::string::npos) {
		*reason = "item shop must be a safe 1..96 byte town name";
		return false;
	}
	return true;
}

struct CreatedItem {
	uvsItemType *item = nullptr;
	const LiveItemDefinition *definition = nullptr;
};

bool HasName(const std::vector<CreatedItem> &items, std::string_view name) {
	for (const CreatedItem &entry : items) {
		if (entry.item != nullptr && entry.item->name != nullptr && name == entry.item->name) {
			return true;
		}
	}
	return false;
}

bool ShopHasItem(uvsShop *shop, int type) {
	if (shop == nullptr) {
		return false;
	}
	for (listElem *entry = shop->Pitem; entry != nullptr; entry = entry->next) {
		if (static_cast<uvsItem *>(entry)->type == type) {
			return true;
		}
	}
	return false;
}

bool ValidateMechDefinition(const LiveMechDefinition &definition, std::string *reason) {
	if (definition.name.empty() || definition.name.size() > 64) {
		*reason = "mech name must be 1..64 bytes";
		return false;
	}
	if (definition.name.find('\0') != std::string::npos) {
		*reason = "mech name must not contain NUL";
		return false;
	}
	if (definition.model.empty() || definition.model.size() > 64) {
		*reason = "mech model must be 1..64 bytes";
		return false;
	}
	if (definition.model.find('\0') != std::string::npos) {
		*reason = "mech model must not contain NUL";
		return false;
	}
	if (definition.type < UVS_CAR_TYPE::RAFFA || definition.type > UVS_CAR_TYPE::SPECIAL) {
		*reason = "mech type must be 0..5";
		return false;
	}
	if (definition.category < 0 || definition.category > 2) {
		*reason = "mech category must be 0..2";
		return false;
	}
	if (definition.price < 0 || definition.sell_price < 0) {
		*reason = "mech price/sell values must be non-negative";
		return false;
	}
	for (int value : definition.box) {
		if (value < 0) {
			*reason = "mech box values must be non-negative";
			return false;
		}
	}
	return true;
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
	if (vangers::legacy::item_table() == nullptr || vangers::legacy::max_item_type() < 0) {
		if (error != nullptr) {
			*error = "live item table is not loaded";
		}
		return false;
	}

	std::vector<CreatedItem> created;
	created.reserve(definitions.size());
	int next_steeler = 1;
	for (int index = 0; index < vangers::legacy::max_item_type(); ++index) {
		const uvsItemType *item = vangers::legacy::item_table()[index];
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
		for (int index = 0; index < vangers::legacy::max_item_type(); ++index) {
			const uvsItemType *item = vangers::legacy::item_table()[index];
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
		CreatedItem entry;
		entry.item = item;
		entry.definition = &definition;
		created.push_back(entry);
	}

	if (created.empty()) {
		return true;
	}

	const int base_count = vangers::legacy::max_item_type();
	uvsItemType **table = new uvsItemType *[base_count + static_cast<int>(created.size())];
	for (int index = 0; index < base_count; ++index) {
		table[index] = vangers::legacy::item_table()[index];
	}
	for (std::size_t index = 0; index < created.size(); ++index) {
		table[base_count + index] = created[index].item;
	}
	delete[] vangers::legacy::item_table();
	vangers::legacy::item_table() = table;
	vangers::legacy::max_item_type() = base_count + static_cast<int>(created.size());

	// Existing shops allocated their price/availability arrays for the base
	// item count. Grow them after appending pack items so shop indexing cannot
	// run past the old arrays. A definition with `shop = "all"` or a matching
	// town name also enters that shop's legacy Pitem list, which is what the
	// existing shop UI renders.
	std::vector<bool> shop_matched(created.size(), false);
	auto apply_shop = [&](uvsShop *shop, const char *town_name) {
		if (shop == nullptr) {
			return;
		}
		if (shop->Price != nullptr) {
			int *prices = new int[vangers::legacy::max_item_type() * 3]();
			std::memcpy(
				prices, shop->Price, sizeof(int) * static_cast<std::size_t>(base_count) * 3
			);
			delete[] shop->Price;
			shop->Price = prices;
		}
		if (shop->ItemHere != nullptr) {
			char *item_here = new char[vangers::legacy::max_item_type()]();
			std::memcpy(item_here, shop->ItemHere, static_cast<std::size_t>(base_count));
			delete[] shop->ItemHere;
			shop->ItemHere = item_here;
		}
		for (std::size_t index = 0; index < created.size(); ++index) {
			const int item_type = base_count + static_cast<int>(index);
			const LiveItemDefinition &definition = *created[index].definition;
			if (shop->Price != nullptr) {
				shop->Price[vangers::legacy::max_item_type() + item_type] = definition.sell_price;
				shop->Price[vangers::legacy::max_item_type() * 2 + item_type] = definition.price;
			}
			if (shop->ItemHere == nullptr || definition.shop.empty()) {
				continue;
			}
			if (definition.shop != "all" &&
				(town_name == nullptr || definition.shop != town_name)) {
				continue;
			}
			shop_matched[index] = true;
			shop->ItemHere[item_type] = 1;
			if (!ShopHasItem(shop, item_type)) {
				shop->addItem(new uvsItem(item_type));
			}
		}
	};
	for (listElem *entry = EscaveTail; entry != nullptr; entry = entry->next) {
		uvsEscave *town = static_cast<uvsEscave *>(entry);
		apply_shop(town->Pshop, town->name);
	}
	for (listElem *entry = SpotTail; entry != nullptr; entry = entry->next) {
		uvsSpot *town = static_cast<uvsSpot *>(entry);
		apply_shop(town->Pshop, town->name);
	}
	if (warnings != nullptr) {
		for (std::size_t index = 0; index < created.size(); ++index) {
			const LiveItemDefinition &definition = *created[index].definition;
			if (!definition.shop.empty() && !shop_matched[index]) {
				warnings->push_back(definition.name + ": shop town not found: " + definition.shop);
			}
		}
	}
	return true;
}

bool AppendMechDefinitions(
	const std::vector<LiveMechDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	if (vangers::legacy::mechos_table() == nullptr || vangers::legacy::max_mechos_type() < 0) {
		if (error != nullptr) {
			*error = "live mech table is not loaded";
		}
		return false;
	}
	g_mech_models.clear();

	for (const LiveMechDefinition &definition : definitions) {
		std::string reason;
		if (!ValidateMechDefinition(definition, &reason)) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		bool duplicate = false;
		for (int index = 0; index < vangers::legacy::max_mechos_type(); ++index) {
			const uvsMechosType *mech = vangers::legacy::mechos_table()[index];
			if (mech != nullptr && mech->name != nullptr && definition.name == mech->name) {
				duplicate = true;
				break;
			}
		}
		if (duplicate) {
			if (warnings != nullptr) {
				warnings->push_back("mech already exists: " + definition.name);
			}
			continue;
		}

		uvsMechosType *mech = new uvsMechosType;
		mech->name = new char[definition.name.size() + 1];
		std::memcpy(mech->name, definition.name.data(), definition.name.size());
		mech->name[definition.name.size()] = '\0';
		mech->type = definition.type;
		mech->price = definition.price;
		mech->sell_price = definition.sell_price;
		for (int index = 0; index < 4; ++index) {
			mech->box[index] = definition.box[index];
		}
		mech->gamer_use = 0;
		mech->gamer_kill = 0;
		mech->MaxSpeed = definition.max_speed;
		mech->MaxArmor = definition.max_armor;
		mech->MaxEnergy = definition.max_energy;
		mech->DeltaEnergy = definition.delta_energy;
		mech->DropEnergy = definition.drop_energy;
		mech->DropTime = definition.drop_time;
		mech->MaxFire = definition.max_fire;
		mech->MaxWater = definition.max_water;
		mech->MaxOxigen = definition.max_oxigen;
		mech->MaxFly = definition.max_fly;
		mech->MaxDamage = definition.max_damage;
		mech->MaxTeleport = definition.max_teleport;
		mech->constractor = 0;

		const int insert_at =
			definition.category == 0
				? MAX_MECHOS_MAIN
				: (definition.category == 1 ? MAX_MECHOS_MAIN + MAX_MECHOS_RAFFA : vangers::legacy::max_mechos_type());
		const int base_count = vangers::legacy::max_mechos_type();
		uvsMechosType **table = new uvsMechosType *[base_count + 1];
		for (int index = 0; index < insert_at; ++index) {
			table[index] = vangers::legacy::mechos_table()[index];
		}
		table[insert_at] = mech;
		for (int index = insert_at; index < base_count; ++index) {
			table[index + 1] = vangers::legacy::mechos_table()[index];
		}
		delete[] vangers::legacy::mechos_table();
		vangers::legacy::mechos_table() = table;
		g_mech_models[insert_at] = definition.model;
		++vangers::legacy::max_mechos_type();
		if (definition.category == 0) {
			++MAX_MECHOS_MAIN;
		} else if (definition.category == 1) {
			++MAX_MECHOS_RAFFA;
		} else {
			++MAX_MECHOS_CONSTRACTOR;
		}
	}
	return true;
}

const char *LiveMechModelName(int type) {
	const auto found = g_mech_models.find(type);
	if (found != g_mech_models.end()) {
		return found->second.c_str();
	}
	if (type >= 0 && type < vangers::legacy::max_mechos_type() && vangers::legacy::mechos_table() != nullptr &&
		vangers::legacy::mechos_table()[type] != nullptr && vangers::legacy::mechos_table()[type]->name != nullptr) {
		return vangers::legacy::mechos_table()[type]->name;
	}
	return "";
}

bool ApplyWorldDefinitions(
	const std::vector<LiveWorldDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	bool has_world = false;
	for (int index = 0; index < WORLD_MAX; ++index) {
		if (vangers::legacy::world_table()[index] != nullptr) {
			has_world = true;
			break;
		}
	}
	if (!has_world) {
		if (error != nullptr) {
			*error = "live world table is not loaded";
		}
		return false;
	}

	std::unordered_map<std::string, bool> replaced;
	for (const LiveWorldDefinition &definition : definitions) {
		if (definition.add) {
			continue;
		}
		std::string reason;
		if (definition.name.empty() || definition.name.size() > 64) {
			reason = "world name must be 1..64 bytes";
		} else if (definition.name.find('\0') != std::string::npos) {
			reason = "world name must not contain NUL";
		} else if (definition.x_power < 1 || definition.x_power > 16 || definition.y_power < 1 ||
				   definition.y_power > 16) {
			reason = "world size powers must be 1..16";
		}
		if (!reason.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		if (replaced.find(definition.name) != replaced.end()) {
			if (warnings != nullptr) {
				warnings->push_back("duplicate live world replacement: " + definition.name);
			}
			continue;
		}

		uvsWorld *world = nullptr;
		for (int index = 0; index < WORLD_MAX; ++index) {
			uvsWorld *candidate = vangers::legacy::world_table()[index];
			if (candidate != nullptr && candidate->name != nullptr &&
				definition.name == candidate->name) {
				world = candidate;
				break;
			}
		}
		if (world == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back("unknown live world: " + definition.name);
			}
			continue;
		}

		world->x_size = 1 << definition.x_power;
		world->y_size = 1 << definition.y_power;
		replaced[definition.name] = true;
	}
	return true;
}

bool ApplyTownDefinitions(
	const std::vector<LiveTownDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	bool has_world = false;
	for (int index = 0; index < WORLD_MAX; ++index) {
		if (vangers::legacy::world_table()[index] != nullptr) {
			has_world = true;
			break;
		}
	}
	if (!has_world) {
		if (error != nullptr) {
			*error = "live world table is not loaded";
		}
		return false;
	}

	std::unordered_map<std::string, bool> replaced;
	for (const LiveTownDefinition &definition : definitions) {
		if (definition.add) {
			continue;
		}
		std::string reason;
		if (definition.name.empty() || definition.name.size() > 64) {
			reason = "town name must be 1..64 bytes";
		} else if (definition.name.find('\0') != std::string::npos) {
			reason = "town name must not contain NUL";
		} else if (definition.x < 0 || definition.y < 0) {
			reason = "town position must be non-negative";
		}
		if (!reason.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		if (replaced.find(definition.name) != replaced.end()) {
			if (warnings != nullptr) {
				warnings->push_back("duplicate live town replacement: " + definition.name);
			}
			continue;
		}

		uvsTarget *target = nullptr;
		uvsWorld *owner = nullptr;
		for (int index = 0; index < WORLD_MAX && target == nullptr; ++index) {
			uvsWorld *world = vangers::legacy::world_table()[index];
			if (world == nullptr) {
				continue;
			}
			for (int escave = 0; escave < world->escTmax && target == nullptr; ++escave) {
				uvsEscave *candidate = world->escT != nullptr ? world->escT[escave] : nullptr;
				if (candidate != nullptr && candidate->name != nullptr &&
					definition.name == candidate->name) {
					target = candidate;
					owner = world;
				}
			}
			for (int spot = 0; spot < world->sptTmax && target == nullptr; ++spot) {
				uvsSpot *candidate = world->sptT != nullptr ? world->sptT[spot] : nullptr;
				if (candidate != nullptr && candidate->name != nullptr &&
					definition.name == candidate->name) {
					target = candidate;
					owner = world;
				}
			}
		}
		if (target == nullptr || owner == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back("unknown live town: " + definition.name);
			}
			continue;
		}
		if (definition.x >= owner->x_size || definition.y >= owner->y_size) {
			if (warnings != nullptr) {
				warnings->push_back("town position is outside world " + definition.name);
			}
			continue;
		}

		target->pos_x = definition.x;
		target->pos_y = definition.y;
		replaced[definition.name] = true;
	}
	return true;
}

bool ApplyWorldAdditions(
	const std::vector<LiveWorldDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	if (definitions.empty()) {
		return true;
	}
	auto find_world = [](const std::string &name) -> uvsWorld * {
		for (int index = 0; index < WORLD_MAX; ++index) {
			uvsWorld *world = vangers::legacy::world_table()[index];
			if (world != nullptr && world->name != nullptr && name == world->name) {
				return world;
			}
		}
		return nullptr;
	};
	for (const LiveWorldDefinition &definition : definitions) {
		if (!definition.add) {
			continue;
		}
		std::string reason;
		if (definition.name.empty() || definition.name.size() > 64 ||
			definition.name.find('\0') != std::string::npos) {
			reason = "world name must be 1..64 bytes";
		} else if (definition.x_power < 1 || definition.x_power > 16 || definition.y_power < 1 ||
				   definition.y_power > 16) {
			reason = "world size powers must be 1..16";
		}
		if (!reason.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		if (find_world(definition.name) != nullptr) {
			// A saved game already contains the pack world.
			continue;
		}
		uvsWorld *template_world = nullptr;
		if (!definition.template_name.empty()) {
			template_world = find_world(definition.template_name);
			if (template_world == nullptr && warnings != nullptr) {
				warnings->push_back(
					definition.name + ": unknown template world " + definition.template_name +
					"; using world 0 tables"
				);
			}
		}
		uvsWorld *world = new uvsWorld;
		world->name = new char[definition.name.size() + 1];
		std::memcpy(world->name, definition.name.data(), definition.name.size());
		world->name[definition.name.size()] = '\0';
		world->x_size = 1 << definition.x_power;
		world->y_size = 1 << definition.y_power;
		if (!uvsAppendWorld(world)) {
			if (warnings != nullptr) {
				warnings->push_back(
					definition.name + ": world limit reached (" + std::to_string(WORLD_MAX) + ")"
				);
			}
			delete world;
			continue;
		}
		const int template_index = template_world != nullptr ? template_world->gIndex : 0;
		uvsCopyWorldColorTables(template_index, world->gIndex);
		uvsSetWorldLightParam(
			world->gIndex, definition.light[0], definition.light[1], definition.light[2]
		);
	}
	return true;
}

bool ApplyPassageDefinitions(
	const std::vector<LivePassageDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	bool has_world = false;
	for (int index = 0; index < WORLD_MAX; ++index) {
		if (vangers::legacy::world_table()[index] != nullptr) {
			has_world = true;
			break;
		}
	}
	if (!has_world) {
		if (error != nullptr) {
			*error = "live world table is not loaded";
		}
		return false;
	}

	auto find_world = [](const std::string &name) -> uvsWorld * {
		for (int index = 0; index < WORLD_MAX; ++index) {
			uvsWorld *world = vangers::legacy::world_table()[index];
			if (world != nullptr && world->name != nullptr && name == world->name) {
				return world;
			}
		}
		return nullptr;
	};

	std::unordered_map<std::string, bool> created;
	for (const LivePassageDefinition &definition : definitions) {
		std::string reason;
		if (definition.name.empty() || definition.name.size() > 64 ||
			definition.name.find('\0') != std::string::npos) {
			reason = "passage name must be 1..64 bytes";
		} else if (definition.x < 0 || definition.y < 0) {
			reason = "passage position must be non-negative";
		}
		if (!reason.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		if (created.find(definition.name) != created.end()) {
			if (warnings != nullptr) {
				warnings->push_back("duplicate live passage: " + definition.name);
			}
			continue;
		}

		uvsWorld *from = find_world(definition.from_world);
		uvsWorld *to = find_world(definition.to_world);
		if (from == nullptr || to == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back("unknown live passage world: " + definition.name);
			}
			continue;
		}
		if (definition.x >= from->x_size || definition.y >= from->y_size) {
			if (warnings != nullptr) {
				warnings->push_back("passage position is outside world: " + definition.name);
			}
			continue;
		}
		bool duplicate = false;
		for (listElem *entry = PassageTail; entry != nullptr && !duplicate; entry = entry->next) {
			uvsPassage *existing = static_cast<uvsPassage *>(entry);
			if (existing->name == nullptr) {
				continue;
			}
			duplicate = definition.name == existing->name ||
						(existing->Pworld == from && existing->Poutput == to);
		}
		if (duplicate) {
			if (warnings != nullptr) {
				warnings->push_back("passage already exists: " + definition.name);
			}
			continue;
		}

		uvsPassage *passage = new uvsPassage;
		passage->name = new char[definition.name.size() + 1];
		std::memcpy(passage->name, definition.name.data(), definition.name.size());
		passage->name[definition.name.size()] = '\0';
		passage->Pworld = from;
		passage->Poutput = to;
		passage->pos_x = definition.x;
		passage->pos_y = definition.y;
		passage->link(PassageTail);
		++from->pssTmax;
		created[definition.name] = true;
	}
	return true;
}

bool ApplyTabutaskDefinitions(
	const std::vector<LiveTabutaskOfferDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	if (definitions.empty()) {
		return true;
	}
	if (TabuTaskTypeTail == nullptr || MAX_TABUTASK <= 0) {
		if (error != nullptr) {
			*error = "live tabutask list is not loaded";
		}
		return false;
	}
	if (MAX_TABUTASK + static_cast<int>(definitions.size()) > MAX_TABUTASK_RESERVED) {
		if (error != nullptr) {
			*error = "live tabutask offers exceed the reserved task range";
		}
		return false;
	}

	struct TownRef {
		std::string name;
		uvsEscave *escave = nullptr;
		uvsSpot *spot = nullptr;
	};
	std::vector<TownRef> towns;
	for (listElem *entry = EscaveTail; entry != nullptr; entry = entry->next) {
		uvsEscave *town = static_cast<uvsEscave *>(entry);
		if (town->name != nullptr) {
			towns.push_back({town->name, town, nullptr});
		}
	}
	for (listElem *entry = SpotTail; entry != nullptr; entry = entry->next) {
		uvsSpot *town = static_cast<uvsSpot *>(entry);
		if (town->name != nullptr) {
			towns.push_back({town->name, nullptr, town});
		}
	}
	auto town_id = [](const TownRef &town) {
		return town.escave != nullptr ? town.escave->TabuTaskID : town.spot->TabuTaskID;
	};
	auto town_count = [](const TownRef &town) {
		return town.escave != nullptr ? town.escave->TabuTaskCount : town.spot->TabuTaskCount;
	};
	auto set_town_id = [](TownRef &town, int id) {
		if (town.escave != nullptr) {
			town.escave->TabuTaskID = id;
		} else {
			town.spot->TabuTaskID = id;
		}
	};
	auto set_town_count = [](TownRef &town, int count) {
		if (town.escave != nullptr) {
			town.escave->TabuTaskCount = count;
		} else {
			town.spot->TabuTaskCount = count;
		}
	};
	auto find_town = [&towns](const std::string &name) -> TownRef * {
		for (TownRef &town : towns) {
			if (town.name == name) {
				return &town;
			}
		}
		return nullptr;
	};
	struct PendingGroup {
		TownRef *town = nullptr;
		std::vector<uvsTabuTaskType *> tasks;
	};
	std::vector<PendingGroup> groups;

	auto find_item = [](const std::string &name) {
		for (int index = 0; index < vangers::legacy::max_item_type(); ++index) {
			if (vangers::legacy::item_table()[index] != nullptr && vangers::legacy::item_table()[index]->name != nullptr &&
				name == vangers::legacy::item_table()[index]->name) {
				return index;
			}
		}
		return -1;
	};
	auto find_mech = [](const std::string &name) {
		for (int index = 0; index < vangers::legacy::max_mechos_type(); ++index) {
			if (vangers::legacy::mechos_table()[index] != nullptr && vangers::legacy::mechos_table()[index]->name != nullptr &&
				name == vangers::legacy::mechos_table()[index]->name) {
				return index;
			}
		}
		return -1;
	};
	auto find_world = [](const std::string &name) -> uvsWorld * {
		for (int index = 0; index < WORLD_MAX; ++index) {
			if (vangers::legacy::world_table()[index] != nullptr && vangers::legacy::world_table()[index]->name != nullptr &&
				name == vangers::legacy::world_table()[index]->name) {
				return vangers::legacy::world_table()[index];
			}
		}
		return nullptr;
	};

	for (const LiveTabutaskOfferDefinition &definition : definitions) {
		TownRef *offer_town = find_town(definition.town);
		if (offer_town == nullptr || town_id(*offer_town) < 0 || town_count(*offer_town) <= 0) {
			if (warnings != nullptr) {
				warnings->push_back(
					definition.name + ": only a town with a base task group can receive pack offers"
				);
			}
			continue;
		}
		const int target_id = vangers::core::TabutaskTargetId(definition.target);
		const int work_id = definition.work_id >= 0
								? definition.work_id
								: vangers::core::TabutaskWorkId(definition.work);
		if (target_id < 0 || work_id < 0) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": unknown target or work");
			}
			continue;
		}
		uvsWorld *world = find_world(definition.world);
		if (world == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": unknown world " + definition.world);
			}
			continue;
		}
		uvsTarget *target = nullptr;
		if (target_id == UVS_TARGET::ESCAVE && EscaveTail != nullptr) {
			uvsEscave *town =
				static_cast<uvsEscave *>(EscaveTail->seekName(definition.target_town.c_str()));
			if (town != nullptr) {
				target = static_cast<uvsTarget *>(town);
			}
		} else if (target_id == UVS_TARGET::SPOT && SpotTail != nullptr) {
			uvsSpot *town =
				static_cast<uvsSpot *>(SpotTail->seekName(definition.target_town.c_str()));
			if (town != nullptr) {
				target = static_cast<uvsTarget *>(town);
			}
		}
		if ((target_id == UVS_TARGET::ESCAVE || target_id == UVS_TARGET::SPOT) &&
			target == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back(
					definition.name + ": unknown target town " + definition.target_town
				);
			}
			continue;
		}

		const bool vangers_target = target_id == UVS_TARGET::VANGERS;
		const std::size_t item_count =
			vangers_target ? definition.flags.size() : definition.items.size();
		std::vector<int> item_values;
		item_values.reserve(item_count);
		bool items_ok = true;
		for (std::size_t index = 0; index < item_count; ++index) {
			if (vangers_target) {
				item_values.push_back(definition.flags[index]);
				continue;
			}
			const int item = find_item(definition.items[index]);
			if (item < 0) {
				if (warnings != nullptr) {
					warnings->push_back(
						definition.name + ": unknown item " + definition.items[index]
					);
				}
				items_ok = false;
				break;
			}
			item_values.push_back(item);
		}
		if (!items_ok) {
			continue;
		}
		int race_mech = -1;
		if (target_id == UVS_TARGET::RACE && !definition.race_mech.empty()) {
			race_mech = find_mech(definition.race_mech);
			if (race_mech < 0) {
				if (warnings != nullptr) {
					warnings->push_back(
						definition.name + ": unknown race mech " + definition.race_mech
					);
				}
				continue;
			}
		}

		uvsTabuTaskType *task = new uvsTabuTaskType;
		task->cash = definition.cash;
		task->luck = definition.luck;
		task->cycle = definition.cycle;
		task->target = target_id;
		task->work_on_target = work_id;
		task->item_number = static_cast<int>(item_values.size());
		task->item = new int[task->item_number];
		task->item_count = new int[task->item_number];
		task->real_count = new int[task->item_number];
		for (int index = 0; index < task->item_number; ++index) {
			task->item[index] = item_values[static_cast<std::size_t>(index)];
			task->item_count[index] = definition.counts[static_cast<std::size_t>(index)];
			task->real_count[index] = 0;
		}
		task->param = target_id == UVS_TARGET::RACE ? race_mech : definition.param;
		task->priority = definition.priority;
		task->Ptarget = target;
		task->Pworld = world;
		if (target_id == UVS_TARGET::RACE && task->item_number > 0) {
			task->real_count[0] = definition.race_start;
		}
		PendingGroup *group = nullptr;
		for (PendingGroup &candidate : groups) {
			if (candidate.town == offer_town) {
				group = &candidate;
				break;
			}
		}
		if (group == nullptr) {
			groups.push_back(PendingGroup{offer_town, {}});
			group = &groups.back();
		}
		group->tasks.push_back(task);
	}

	// Insert each town's offers directly after its base task range. Later
	// towns shift their ids by the number of inserted tasks, so base task ids
	// stay stable while any existing task town can receive offers.
	std::sort(
		groups.begin(),
		groups.end(),
		[&town_id](const PendingGroup &left, const PendingGroup &right) {
			return town_id(*left.town) < town_id(*right.town);
		}
	);
	for (PendingGroup &group : groups) {
		const int inserted = static_cast<int>(group.tasks.size());
		const int insert_pos = town_id(*group.town) + town_count(*group.town);
		std::vector<listElem *> order;
		for (listElem *entry = TabuTaskTypeTail; entry != nullptr; entry = entry->next) {
			order.push_back(entry);
		}
		if (insert_pos < 0 || insert_pos > static_cast<int>(order.size())) {
			if (warnings != nullptr) {
				warnings->push_back(group.town->name + ": base task range is inconsistent");
			}
			for (uvsTabuTaskType *task : group.tasks) {
				delete task;
			}
			continue;
		}
		order.insert(order.begin() + insert_pos, group.tasks.begin(), group.tasks.end());
		for (std::size_t index = 0; index < order.size(); ++index) {
			order[index]->next = index + 1 < order.size() ? order[index + 1] : nullptr;
			order[index]->prev = index > 0 ? order[index - 1] : order.back();
		}
		TabuTaskTypeTail = order.front();
		MAX_TABUTASK += inserted;
		set_town_count(*group.town, town_count(*group.town) + inserted);
		for (TownRef &town : towns) {
			if (town_id(town) >= insert_pos) {
				set_town_id(town, town_id(town) + inserted);
			}
		}
	}
	return true;
}

uvsShop *CloneShop(const uvsShop *source) {
	if (source == nullptr) {
		return nullptr;
	}
	uvsShop *shop = new uvsShop;
	shop->locked = source->locked;
	if (source->Price != nullptr) {
		shop->Price = new int[vangers::legacy::max_item_type() * 3];
		std::memcpy(
			shop->Price, source->Price, sizeof(int) * static_cast<std::size_t>(vangers::legacy::max_item_type()) * 3
		);
	}
	if (source->ItemHere != nullptr) {
		shop->ItemHere = new char[vangers::legacy::max_item_type()];
		std::memcpy(shop->ItemHere, source->ItemHere, static_cast<std::size_t>(vangers::legacy::max_item_type()));
	}
	for (listElem *entry = source->Pmechos; entry != nullptr; entry = entry->next) {
		const uvsMechos *mech = static_cast<const uvsMechos *>(entry);
		uvsMechos *copy = new uvsMechos(mech->type);
		copy->color = mech->color;
		copy->status = mech->status;
		copy->teleport = mech->teleport;
		copy->link(shop->Pmechos);
	}
	for (listElem *entry = source->Pitem; entry != nullptr; entry = entry->next) {
		const uvsItem *item = static_cast<const uvsItem *>(entry);
		uvsItem *copy = new uvsItem;
		copy->pos_x = item->pos_x;
		copy->pos_y = item->pos_y;
		copy->pos_z = item->pos_z;
		copy->type = item->type;
		copy->param1 = item->param1;
		copy->param2 = item->param2;
		copy->link(shop->Pitem);
	}
	return shop;
}

listElem *CloneTradeList(const listElem *source) {
	listElem *result = nullptr;
	for (const listElem *entry = source; entry != nullptr; entry = entry->next) {
		const uvsTradeItem *trade = static_cast<const uvsTradeItem *>(entry);
		uvsTradeItem *copy = new uvsTradeItem;
		copy->type = trade->type;
		if (trade->town_name != nullptr) {
			const std::size_t length = std::strlen(trade->town_name);
			copy->town_name = new char[length + 1];
			std::memcpy(copy->town_name, trade->town_name, length + 1);
		}
		copy->link(result);
	}
	return result;
}

listElem *CloneItemList(const listElem *source) {
	listElem *result = nullptr;
	for (const listElem *entry = source; entry != nullptr; entry = entry->next) {
		const uvsItem *item = static_cast<const uvsItem *>(entry);
		uvsItem *copy = new uvsItem;
		copy->pos_x = item->pos_x;
		copy->pos_y = item->pos_y;
		copy->pos_z = item->pos_z;
		copy->type = item->type;
		copy->param1 = item->param1;
		copy->param2 = item->param2;
		copy->link(result);
	}
	return result;
}

bool ApplyTownAdditions(
	const std::vector<LiveTownDefinition> &definitions,
	std::vector<std::string> *warnings,
	std::string *error
) {
	if (warnings != nullptr) {
		warnings->clear();
	}
	if (error != nullptr) {
		error->clear();
	}
	if (definitions.empty()) {
		return true;
	}

	auto find_world = [](const std::string &name) -> uvsWorld * {
		for (int index = 0; index < WORLD_MAX; ++index) {
			if (vangers::legacy::world_table()[index] != nullptr && vangers::legacy::world_table()[index]->name != nullptr &&
				name == vangers::legacy::world_table()[index]->name) {
				return vangers::legacy::world_table()[index];
			}
		}
		return nullptr;
	};
	auto town_exists = [](const std::string &name) {
		for (listElem *entry = EscaveTail; entry != nullptr; entry = entry->next) {
			const uvsEscave *town = static_cast<const uvsEscave *>(entry);
			if (town->name != nullptr && name == town->name) {
				return true;
			}
		}
		for (listElem *entry = SpotTail; entry != nullptr; entry = entry->next) {
			const uvsSpot *town = static_cast<const uvsSpot *>(entry);
			if (town->name != nullptr && name == town->name) {
				return true;
			}
		}
		return false;
	};

	for (const LiveTownDefinition &definition : definitions) {
		if (!definition.add) {
			continue;
		}
		std::string reason;
		if (definition.name.empty() || definition.name.size() > 64 ||
			definition.name.find('\0') != std::string::npos) {
			reason = "town name must be 1..64 bytes";
		} else if (definition.template_name.empty()) {
			reason = "template town is required";
		} else if (definition.x < 0 || definition.y < 0) {
			reason = "town position must be non-negative";
		}
		if (!reason.empty()) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": " + reason);
			}
			continue;
		}
		if (town_exists(definition.name)) {
			// A saved game already contains the pack town.
			continue;
		}
		uvsWorld *world = find_world(definition.world);
		if (world == nullptr) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": unknown world " + definition.world);
			}
			continue;
		}
		if (definition.x >= world->x_size || definition.y >= world->y_size) {
			if (warnings != nullptr) {
				warnings->push_back(definition.name + ": position is outside world");
			}
			continue;
		}

		if (definition.escave) {
			uvsEscave *source = nullptr;
			if (EscaveTail != nullptr) {
				source = static_cast<uvsEscave *>(
					EscaveTail->seekName(definition.template_name.c_str())
				);
			}
			if (source == nullptr) {
				if (warnings != nullptr) {
					warnings->push_back(
						definition.name + ": unknown escave template " + definition.template_name
					);
				}
				continue;
			}
			uvsEscave *town = new uvsEscave;
			town->name = new char[definition.name.size() + 1];
			std::memcpy(town->name, definition.name.data(), definition.name.size());
			town->name[definition.name.size()] = '\0';
			town->Pworld = world;
			town->pos_x = definition.x;
			town->pos_y = definition.y;
			town->TradeCount = source->TradeCount;
			town->Ptrade = CloneTradeList(source->Ptrade);
			town->Pgood = nullptr;
			town->Pitem = CloneItemList(source->Pitem);
			town->Pshop = CloneShop(source->Pshop);
			if (!uvsCloneBunchForTown(town, source)) {
				town->Pbunch = source->Pbunch;
			}
			town->TabuTaskID = 0;
			town->TabuTaskCount = 0;
			town->link(EscaveTail);
			++world->escTmax;
		} else {
			uvsSpot *source = nullptr;
			if (SpotTail != nullptr) {
				source =
					static_cast<uvsSpot *>(SpotTail->seekName(definition.template_name.c_str()));
			}
			if (source == nullptr) {
				if (warnings != nullptr) {
					warnings->push_back(
						definition.name + ": unknown spot template " + definition.template_name
					);
				}
				continue;
			}
			uvsSpot *town = new uvsSpot;
			town->name = new char[definition.name.size() + 1];
			std::memcpy(town->name, definition.name.data(), definition.name.size());
			town->name[definition.name.size()] = '\0';
			town->Pworld = world;
			town->pos_x = definition.x;
			town->pos_y = definition.y;
			town->TradeCount = source->TradeCount;
			town->Ptrade = CloneTradeList(source->Ptrade);
			town->Pgood = nullptr;
			town->Pitem = CloneItemList(source->Pitem);
			town->Pshop = CloneShop(source->Pshop);
			town->TabuTaskID = 0;
			town->TabuTaskCount = 0;
			town->link(SpotTail);
			++world->sptTmax;
		}
	}
	return true;
}

} // namespace vangers::uvs
