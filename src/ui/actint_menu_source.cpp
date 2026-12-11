#include "ui/actint_menu_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "settings/text_encoding.h"
#include "ui/actint_source_mode.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

extern actIntDispatcher *aScrDisp;

namespace vangers::ui {
namespace {

bool g_source_menus_active = false;
std::string g_menus_parity_report = "not checked";

using TomlValue = toml::ordered_value;
using TomlTable = toml::ordered_table;

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

const TomlValue *Find(const TomlTable &table, std::string_view key) {
	const auto found = table.find(std::string(key));
	return found == table.end() ? nullptr : &found->second;
}

std::optional<int> GetInteger(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_integer()) {
		return std::nullopt;
	}
	return static_cast<int>(value->as_integer(std::nothrow));
}

std::optional<std::string> GetString(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_string()) {
		return std::nullopt;
	}
	return value->as_string(std::nothrow);
}

std::optional<std::vector<int>> GetIntegerArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return std::nullopt;
	}
	std::vector<int> result;
	for (const TomlValue &entry : value->as_array(std::nothrow)) {
		if (!entry.is_integer()) {
			return std::nullopt;
		}
		result.push_back(static_cast<int>(entry.as_integer(std::nothrow)));
	}
	return result;
}

const toml::ordered_value::array_type *GetTableArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return nullptr;
	}
	return &value->as_array(std::nothrow);
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

char *CopyString(std::string_view text) {
	char *copy = new char[text.size() + 1];
	std::memcpy(copy, text.data(), text.size());
	copy[text.size()] = '\0';
	return copy;
}

struct MenuItemSource {
	std::string name;
	int function = -1;
	int font = 0;
	int space = 1;
	int flags = 0;
	int submenu_id = -1;
	std::vector<int> keys;
	bool has_event = false;
	ActIntAction event_action = ActIntAction::none;
	int event_data = 0;
};

struct MenuSource {
	int type = 0;
	int index = 0;
	int x = 0;
	int y = 0;
	int size_x = 0;
	int size_y = 0;
	int visible_items = FM_NUM_V_ITEMS;
	int item_y = 0;
	int active_time = 0;
	int cur_function = 0;
	int flags = 0;
	int vspace = I_STR_SPACE;
	int bcol = -1;
	int anchor = 0;
	int trigger_code = -1;
	int owner_item = -1;
	std::string bml;
	std::string ibs;
	std::vector<int> keys;
	std::vector<int> up_keys;
	std::vector<int> down_keys;
	bool has_up_menu_item = false;
	MenuItemSource up_menu_item;
	std::vector<MenuItemSource> items;
};

bool BuildItemSource(
	const TomlTable &record,
	std::size_t index,
	MenuItemSource *item,
	std::string *error
) {
	const auto name = GetString(record, "name");
	const auto function = GetInteger(record, "function");
	const auto font = GetInteger(record, "font");
	const auto space = GetInteger(record, "space");
	const auto flags = GetInteger(record, "flags");
	const auto submenu_id = GetInteger(record, "submenu_id");
	const auto keys = GetIntegerArray(record, "keys");
	if (!name || !function || !font || !space || !flags || !submenu_id || !keys) {
		return Fail(error, "menu item " + std::to_string(index) + " is missing a field");
	}
	item->name = *name;
	item->function = *function;
	item->font = *font;
	item->space = *space;
	item->flags = *flags;
	item->submenu_id = *submenu_id;
	item->keys = *keys;

	const TomlValue *event_action = Find(record, "event_action");
	const TomlValue *event_data = Find(record, "event_data");
	if (event_action != nullptr || event_data != nullptr) {
		if (event_action == nullptr || !event_action->is_string() || event_data == nullptr ||
			!event_data->is_integer()) {
			return Fail(error, "menu item " + std::to_string(index) + " has a bad event");
		}
		const std::string action_name = event_action->as_string(std::nothrow);
		ActIntAction action;
		if (!ActIntActionFromName(action_name.c_str(), &action)) {
			return Fail(
				error,
				"menu item " + std::to_string(index) + " has unknown event action " + action_name
			);
		}
		item->has_event = true;
		item->event_action = action;
		item->event_data = static_cast<int>(event_data->as_integer(std::nothrow));
	}
	return true;
}

bool BuildMenuSource(
	const TomlTable &record,
	std::size_t index,
	MenuSource *menu,
	std::string *error
) {
	const auto type = GetInteger(record, "type");
	const auto record_index = GetInteger(record, "index");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto visible_items = GetInteger(record, "visible_items");
	const auto item_y = GetInteger(record, "item_y");
	const auto active_time = GetInteger(record, "active_time");
	const auto cur_function = GetInteger(record, "cur_function");
	const auto flags = GetInteger(record, "flags");
	const auto vspace = GetInteger(record, "vspace");
	const auto bcol = GetInteger(record, "bcol");
	const auto anchor = GetInteger(record, "anchor");
	const auto trigger_code = GetInteger(record, "trigger_code");
	const auto keys = GetIntegerArray(record, "keys");
	const auto up_keys = GetIntegerArray(record, "up_keys");
	const auto down_keys = GetIntegerArray(record, "down_keys");
	if (!type || !record_index || !x || !y || !size_x || !size_y || !visible_items || !item_y ||
		!active_time || !cur_function || !flags || !vspace || !bcol || !anchor || !trigger_code ||
		!keys || !up_keys || !down_keys) {
		return Fail(error, "menu " + std::to_string(index) + " is missing a field");
	}
	if (*type <= 0 || *record_index < 0) {
		return Fail(error, "menu " + std::to_string(index) + " has an unexpected type");
	}
	menu->type = *type;
	menu->index = *record_index;
	menu->x = *x;
	menu->y = *y;
	menu->size_x = *size_x;
	menu->size_y = *size_y;
	menu->visible_items = *visible_items;
	menu->item_y = *item_y;
	menu->active_time = *active_time;
	menu->cur_function = *cur_function;
	menu->flags = *flags;
	menu->vspace = *vspace;
	menu->bcol = *bcol;
	menu->anchor = *anchor;
	menu->trigger_code = *trigger_code;
	menu->keys = *keys;
	menu->up_keys = *up_keys;
	menu->down_keys = *down_keys;
	if (const auto owner = GetInteger(record, "owner_item")) {
		menu->owner_item = *owner;
	}
	if (const auto item_id = GetInteger(record, "item_id")) {
		menu->owner_item = *item_id;
	}
	if (const auto bml = GetString(record, "bml")) {
		menu->bml = *bml;
	}
	if (const auto ibs = GetString(record, "ibs")) {
		menu->ibs = *ibs;
	}

	if (const auto *up = GetTableArray(record, "up_menu_item")) {
		if (up->size() != 1 || !(*up)[0].is_table()) {
			return Fail(error, "menu " + std::to_string(index) + " has a bad up menu item");
		}
		if (!BuildItemSource((*up)[0].as_table(std::nothrow), 0, &menu->up_menu_item, error)) {
			return false;
		}
		menu->has_up_menu_item = true;
	}

	const auto *items = GetTableArray(record, "items");
	if (items != nullptr) {
		menu->items.reserve(items->size());
		for (std::size_t item_index = 0; item_index < items->size(); ++item_index) {
			const TomlValue &entry = (*items)[item_index];
			if (!entry.is_table()) {
				return Fail(error, "menu item is not a table");
			}
			MenuItemSource item;
			if (!BuildItemSource(entry.as_table(std::nothrow), item_index, &item, error)) {
				return false;
			}
			menu->items.push_back(std::move(item));
		}
	}
	return true;
}

fncMenuItem *BuildMenuItem(const MenuItemSource &source) {
	auto *item = new fncMenuItem;
	item->fnc_code = source.function;
	item->font = source.font;
	item->space = source.space;
	item->flags = source.flags;
	item->submenuID = source.submenu_id;
	const std::string name = vangers::settings::utf8_to_cp866(source.name);
	item->init_name(name.c_str());
	for (const int key : source.keys) {
		item->add_key(key);
	}
	if (source.has_event) {
		item->eventPtr = new actEvent;
		item->eventPtr->action = source.event_action;
		item->eventPtr->data = source.event_data;
		item->eventPtr->ptr = nullptr;
	}
	return item;
}

fncMenu *BuildMenu(const MenuSource &source) {
	auto *menu = new fncMenu;
	menu->type = source.type;
	menu->PosX = source.x;
	menu->PosY = source.y;
	menu->anchor = static_cast<unsigned int>(source.anchor);
	menu->SizeX = source.size_x;
	menu->SizeY = source.size_y;
	menu->VItems = source.visible_items;
	menu->itemY = source.item_y;
	menu->curFunction = source.cur_function;
	menu->activeCount = source.active_time;
	menu->flags = source.flags;
	menu->vSpace = source.vspace;
	menu->bCol = source.bcol;
	menu->trigger_code = source.trigger_code;
	menu->fncCode = -1;
	menu->curCount = 0;
	if (!source.bml.empty()) {
		menu->bml_name = CopyString(source.bml);
	}
	if (!source.ibs.empty()) {
		menu->ibs_name = CopyString(source.ibs);
	}
	for (const int key : source.keys) {
		menu->add_key(key);
	}
	for (const int key : source.up_keys) {
		menu->up_key->add_key(key);
	}
	for (const int key : source.down_keys) {
		menu->down_key->add_key(key);
	}
	if (source.has_up_menu_item) {
		menu->upMenuItem = BuildMenuItem(source.up_menu_item);
	}

	for (const MenuItemSource &item_source : source.items) {
		menu->add_item(BuildMenuItem(item_source));
	}
	return menu;
}

std::vector<int> CollectKeyCodes(const aKeyObj *keys) {
	std::vector<int> codes;
	if (keys == nullptr || keys->codes == nullptr) {
		return codes;
	}
	int remaining = keys->codes->Size;
	for (auto *key = static_cast<iScanCode *>(keys->codes->first); key != nullptr && remaining > 0;
		key = static_cast<iScanCode *>(key->next), --remaining) {
		codes.push_back(key->code);
	}
	return codes;
}

bool CheckInt(const std::string &path, int source, int compiled, std::string *report) {
	if (source == compiled) {
		return true;
	}
	*report =
		path + ": source " + std::to_string(source) + " != compiled " + std::to_string(compiled);
	return false;
}

bool CheckString(
	const std::string &path,
	const std::string &source,
	const char *compiled,
	std::string *report
) {
	const std::string compiled_text = compiled != nullptr ? compiled : "";
	if (source == compiled_text) {
		return true;
	}
	*report = path + ": source \"" + source + "\" != compiled \"" + compiled_text + "\"";
	return false;
}

bool CheckKeys(
	const std::string &path,
	const std::vector<int> &source,
	const aKeyObj *compiled,
	std::string *report
) {
	const std::vector<int> compiled_keys = CollectKeyCodes(compiled);
	if (source.size() != compiled_keys.size()) {
		*report = path + ".size: source " + std::to_string(source.size()) + " != compiled " +
				  std::to_string(compiled_keys.size());
		return false;
	}
	for (std::size_t index = 0; index < source.size(); ++index) {
		if (source[index] != compiled_keys[index]) {
			*report = path + "[" + std::to_string(index) + "]: source " +
					  std::to_string(source[index]) + " != compiled " +
					  std::to_string(compiled_keys[index]);
			return false;
		}
	}
	return true;
}

bool CompareItem(
	const std::string &path,
	const MenuItemSource &source,
	const fncMenuItem *compiled,
	std::string *report
) {
	const std::string name = vangers::settings::utf8_to_cp866(source.name);
	if (!CheckString(path + ".name", name, compiled->name, report) ||
		!CheckInt(path + ".function", source.function, compiled->fnc_code, report) ||
		!CheckInt(path + ".font", source.font, compiled->font, report) ||
		!CheckInt(path + ".space", source.space, compiled->space, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags, report) ||
		!CheckInt(path + ".submenu_id", source.submenu_id, compiled->submenuID, report) ||
		!CheckKeys(path + ".keys", source.keys, compiled->scankey, report)) {
		return false;
	}
	if (source.has_event) {
		if (compiled->eventPtr == nullptr) {
			*report = path + ": source has an event but compiled has none";
			return false;
		}
		if (!CheckInt(
				path + ".event_action",
				static_cast<int>(source.event_action),
				static_cast<int>(compiled->eventPtr->action),
				report
			) ||
			!CheckInt(path + ".event_data", source.event_data, compiled->eventPtr->data, report)) {
			return false;
		}
		return true;
	}
	if (compiled->eventPtr != nullptr) {
		*report = path + ": compiled has an event but source has none";
		return false;
	}
	return true;
}

bool CompareMenu(const MenuSource &source, const fncMenu *compiled, std::string *report) {
	const std::string path = "menus[" + std::to_string(source.type) + "]";
	if (!CheckInt(path + ".x", source.x, compiled->PosX, report) ||
		!CheckInt(path + ".y", source.y, compiled->PosY, report) ||
		!CheckInt(path + ".size_x", source.size_x, compiled->SizeX, report) ||
		!CheckInt(path + ".size_y", source.size_y, compiled->SizeY, report) ||
		!CheckInt(path + ".visible_items", source.visible_items, compiled->VItems, report) ||
		!CheckInt(path + ".item_y", source.item_y, compiled->itemY, report) ||
		!CheckInt(path + ".active_time", source.active_time, compiled->activeCount, report) ||
		!CheckInt(path + ".cur_function", source.cur_function, compiled->curFunction, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags, report) ||
		!CheckInt(path + ".vspace", source.vspace, compiled->vSpace, report) ||
		!CheckInt(path + ".bcol", source.bcol, compiled->bCol, report) ||
		!CheckInt(path + ".anchor", source.anchor, static_cast<int>(compiled->anchor), report) ||
		!CheckInt(path + ".trigger_code", source.trigger_code, compiled->trigger_code, report) ||
		!CheckInt(path + ".fnc_code", -1, compiled->fncCode, report) ||
		!CheckInt(path + ".cur_count", 0, compiled->curCount, report) ||
		!CheckString(path + ".bml", source.bml, compiled->bml_name, report) ||
		!CheckString(path + ".ibs", source.ibs, compiled->ibs_name, report) ||
		!CheckKeys(path + ".keys", source.keys, compiled->scankey, report) ||
		!CheckKeys(path + ".up_keys", source.up_keys, compiled->up_key, report) ||
		!CheckKeys(path + ".down_keys", source.down_keys, compiled->down_key, report)) {
		return false;
	}
	if (compiled->prefix != nullptr || compiled->postfix != nullptr ||
		compiled->upMenu != nullptr || compiled->subMenu != nullptr ||
		compiled->iScreenOwner != nullptr) {
		*report = path + ": unexpected runtime menu data";
		return false;
	}
	if (source.has_up_menu_item) {
		if (compiled->upMenuItem == nullptr) {
			*report = path + ": source has an up menu item but compiled has none";
			return false;
		}
		if (!CompareItem(
				path + ".up_menu_item", source.up_menu_item, compiled->upMenuItem, report
			)) {
			return false;
		}
	} else if (compiled->upMenuItem != nullptr) {
		*report = path + ": compiled has an up menu item but source has none";
		return false;
	}
	if (source.items.size() != static_cast<std::size_t>(compiled->items->Size)) {
		*report = path + ".items.size: source " + std::to_string(source.items.size()) +
				  " != compiled " + std::to_string(compiled->items->Size);
		return false;
	}
	const fncMenuItem *item = static_cast<const fncMenuItem *>(compiled->items->first);
	for (std::size_t index = 0; index < source.items.size(); ++index) {
		if (!CompareItem(
				path + ".items[" + std::to_string(index) + "]", source.items[index], item, report
			)) {
			return false;
		}
		item = static_cast<const fncMenuItem *>(item->next);
	}
	return true;
}

void SwapMenu(fncMenu *menu, fncMenu *source) {
	using std::swap;
	swap(menu->type, source->type);
	swap(menu->PosX, source->PosX);
	swap(menu->PosY, source->PosY);
	swap(menu->anchor, source->anchor);
	swap(menu->SizeX, source->SizeX);
	swap(menu->SizeY, source->SizeY);
	swap(menu->VItems, source->VItems);
	swap(menu->itemY, source->itemY);
	swap(menu->curFunction, source->curFunction);
	swap(menu->fncCode, source->fncCode);
	swap(menu->activeCount, source->activeCount);
	swap(menu->curCount, source->curCount);
	swap(menu->flags, source->flags);
	swap(menu->vSpace, source->vSpace);
	swap(menu->bCol, source->bCol);
	swap(menu->prefix, source->prefix);
	swap(menu->postfix, source->postfix);
	swap(menu->PrefixX, source->PrefixX);
	swap(menu->PrefixY, source->PrefixY);
	swap(menu->PrefixSX, source->PrefixSX);
	swap(menu->PrefixSY, source->PrefixSY);
	swap(menu->PrefixDelta, source->PrefixDelta);
	swap(menu->scankey, source->scankey);
	swap(menu->up_key, source->up_key);
	swap(menu->down_key, source->down_key);
	swap(menu->ibs, source->ibs);
	swap(menu->bml, source->bml);
	swap(menu->bml_name, source->bml_name);
	swap(menu->ibs_name, source->ibs_name);
	swap(menu->trigger, source->trigger);
	swap(menu->trigger_code, source->trigger_code);
	swap(menu->items, source->items);
	swap(menu->inactive_items, source->inactive_items);
	swap(menu->firstItem, source->firstItem);
	swap(menu->curItem, source->curItem);
	swap(menu->up_obj, source->up_obj);
	swap(menu->down_obj, source->down_obj);
	swap(menu->upMenuItem, source->upMenuItem);
	swap(menu->upMenu, source->upMenu);
	swap(menu->subMenu, source->subMenu);
	swap(menu->iScreenOwner, source->iScreenOwner);
}

bool FindCompiledMenuInList(
	iList *list,
	int type,
	bool item_menu,
	fncMenu **menu,
	std::string *error
) {
	fncMenu *found = nullptr;
	int count = 0;
	int remaining = list->Size;
	for (auto *candidate = static_cast<fncMenu *>(list->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<fncMenu *>(candidate->next), --remaining) {
		if (candidate->type != type) {
			continue;
		}
		if (((candidate->flags & FM_ITEM_MENU) != 0) != item_menu) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			std::string("compiled menu ") + std::to_string(type) + " count is " +
				std::to_string(count)
		);
	}
	*menu = found;
	return true;
}

bool FindCompiledItemMenu(int item_id, bool iscreen, fncMenu **menu, std::string *error) {
	iList *list = iscreen ? aScrDisp->i_itemList : aScrDisp->itemList;
	invItem *found = nullptr;
	int count = 0;
	int remaining = list->Size;
	for (auto *item = static_cast<invItem *>(list->first); item != nullptr && remaining > 0;
		item = static_cast<invItem *>(item->next), --remaining) {
		if (item->ID != item_id) {
			continue;
		}
		found = item;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			std::string("compiled ") + (iscreen ? "iScreen" : "game") + " item " +
				std::to_string(item_id) + " count is " + std::to_string(count)
		);
	}
	if (found->menu == nullptr) {
		return Fail(
			error,
			std::string("compiled ") + (iscreen ? "iScreen" : "game") + " item " +
				std::to_string(item_id) + " has no menu"
		);
	}
	*menu = static_cast<fncMenu *>(found->menu);
	return true;
}

int CountItemMenus(iList *list) {
	int count = 0;
	int remaining = list->Size;
	for (auto *item = static_cast<invItem *>(list->first); item != nullptr && remaining > 0;
		item = static_cast<invItem *>(item->next), --remaining) {
		if (item->menu != nullptr) {
			++count;
		}
	}
	return count;
}

bool CheckMenuCoverage(
	iList *list,
	std::size_t source_count,
	const char *list_name,
	std::string *error
) {
	if (list->Size == static_cast<int>(source_count)) {
		return true;
	}
	return Fail(
		error,
		std::string(list_name) + ": source " + std::to_string(source_count) + " != compiled " +
			std::to_string(list->Size)
	);
}

bool CheckMenuCount(
	std::size_t source_count,
	int compiled_count,
	const char *list_name,
	std::string *error
) {
	if (compiled_count == static_cast<int>(source_count)) {
		return true;
	}
	return Fail(
		error,
		std::string(list_name) + ": source " + std::to_string(source_count) + " != compiled " +
			std::to_string(compiled_count)
	);
}

invItem *FindSourceItem(iList *list, int id) {
	int remaining = list->Size;
	for (auto *item = static_cast<invItem *>(list->first); item != nullptr && remaining > 0;
		item = static_cast<invItem *>(item->next), --remaining) {
		if (item->ID == id) {
			return item;
		}
	}
	return nullptr;
}

bool CreateMenus(
	const std::vector<MenuSource> &game_sources,
	const std::vector<MenuSource> &iscreen_sources,
	const std::vector<MenuSource> &iscreen_item_sources,
	std::string *error
) {
	if (aScrDisp == nullptr || aScrDisp->menuList == nullptr || aScrDisp->i_menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	int index = 0;
	for (const MenuSource &source : game_sources) {
		if (source.index != index) {
			return Fail(
				error,
				"game menu list order is not contiguous at index " + std::to_string(source.index)
			);
		}
		fncMenu *menu = BuildMenu(source);
		aScrDisp->menuList->connect(menu);
		if (source.owner_item >= 0) {
			invItem *owner = FindSourceItem(aScrDisp->itemList, source.owner_item);
			if (owner == nullptr) {
				return Fail(
					error, "game item " + std::to_string(source.owner_item) + " does not exist"
				);
			}
			owner->menu = menu;
		}
		++index;
	}
	index = 0;
	for (const MenuSource &source : iscreen_sources) {
		if (source.index != index) {
			return Fail(
				error,
				"iScreen menu list order is not contiguous at index " + std::to_string(source.index)
			);
		}
		aScrDisp->i_menuList->connect(BuildMenu(source));
		++index;
	}
	std::set<int> item_ids;
	for (const MenuSource &source : iscreen_item_sources) {
		if (source.owner_item < 0) {
			return Fail(error, "iScreen item menu is missing its item id");
		}
		if (!item_ids.insert(source.owner_item).second) {
			return Fail(
				error, "iScreen item " + std::to_string(source.owner_item) + " has two menus"
			);
		}
		invItem *owner = FindSourceItem(aScrDisp->i_itemList, source.owner_item);
		if (owner == nullptr) {
			return Fail(
				error, "iScreen item " + std::to_string(source.owner_item) + " does not exist"
			);
		}
		if (owner->menu != nullptr) {
			return Fail(
				error, "iScreen item " + std::to_string(source.owner_item) + " already has a menu"
			);
		}
		owner->menu = BuildMenu(source);
	}
	g_menus_parity_report = "ok";
	g_source_menus_active = true;
	return true;
}

bool ReplaceMenus(
	const std::vector<MenuSource> &game_sources,
	const std::vector<MenuSource> &iscreen_sources,
	const std::vector<MenuSource> &iscreen_item_sources,
	std::string *error
) {
	if (aScrDisp == nullptr || aScrDisp->menuList == nullptr || aScrDisp->i_menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::vector<const MenuSource *> sources;
	std::vector<fncMenu *> targets;
	sources.reserve(game_sources.size() + iscreen_sources.size() + iscreen_item_sources.size());
	targets.reserve(sources.capacity());
	std::set<int> game_types;
	std::set<int> iscreen_types;

	for (const MenuSource &source : game_sources) {
		if (!game_types.insert(source.type).second) {
			return Fail(error, "game menu type is duplicated: " + std::to_string(source.type));
		}
		fncMenu *menu = nullptr;
		if (!FindCompiledMenuInList(
				aScrDisp->menuList, source.type, source.owner_item >= 0, &menu, error
			)) {
			return false;
		}
		if (source.owner_item >= 0) {
			invItem *owner = nullptr;
			int remaining = aScrDisp->itemList->Size;
			for (auto *item = static_cast<invItem *>(aScrDisp->itemList->first);
				item != nullptr && remaining > 0;
				item = static_cast<invItem *>(item->next), --remaining) {
				if (item->ID == source.owner_item) {
					owner = item;
					break;
				}
			}
			if (owner == nullptr || owner->menu != static_cast<iListElement *>(menu)) {
				return Fail(
					error,
					"game item " + std::to_string(source.owner_item) + " does not own menu " +
						std::to_string(source.type)
				);
			}
		}
		sources.push_back(&source);
		targets.push_back(menu);
	}

	for (const MenuSource &source : iscreen_sources) {
		if (!iscreen_types.insert(source.type).second) {
			return Fail(error, "iScreen menu type is duplicated: " + std::to_string(source.type));
		}
		fncMenu *menu = nullptr;
		if (!FindCompiledMenuInList(aScrDisp->i_menuList, source.type, false, &menu, error)) {
			return false;
		}
		sources.push_back(&source);
		targets.push_back(menu);
	}

	for (const MenuSource &source : iscreen_item_sources) {
		fncMenu *menu = nullptr;
		if (!FindCompiledItemMenu(source.owner_item, true, &menu, error)) {
			return false;
		}
		if (menu->type != source.type) {
			return Fail(
				error,
				"iScreen item " + std::to_string(source.owner_item) + " menu type " +
					std::to_string(menu->type) + " != source " + std::to_string(source.type)
			);
		}
		sources.push_back(&source);
		targets.push_back(menu);
	}

	if (!CheckMenuCoverage(aScrDisp->menuList, game_sources.size(), "game menus", error) ||
		!CheckMenuCoverage(aScrDisp->i_menuList, iscreen_sources.size(), "iScreen menus", error) ||
		!CheckMenuCount(
			iscreen_item_sources.size(),
			CountItemMenus(aScrDisp->i_itemList),
			"iScreen item menus",
			error
		)) {
		return false;
	}

	std::vector<std::unique_ptr<fncMenu>> built;
	built.reserve(sources.size());
	for (const MenuSource *source : sources) {
		fncMenu *menu = targets[built.size()];
		if (menu->bml != nullptr || menu->ibs != nullptr) {
			return Fail(error, "menus must be replaced before ActInt init");
		}
		built.emplace_back(BuildMenu(*source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareMenu(*sources[index], targets[index], &parity);
	}

	for (std::size_t index = 0; index < sources.size(); ++index) {
		SwapMenu(targets[index], built[index].get());
	}
	built.clear();
	g_menus_parity_report = parity;
	g_source_menus_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntMenus(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/menus/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt menu source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt menu source root is not a table: " + path);
	}
	const TomlTable &root = document.as_table(std::nothrow);
	auto read_array = [&](std::string_view key, std::vector<MenuSource> *out) -> bool {
		const auto *records = GetTableArray(root, key);
		if (records == nullptr) {
			return Fail(error, "ActInt menu source is missing " + std::string(key) + ": " + path);
		}
		out->reserve(records->size());
		for (std::size_t index = 0; index < records->size(); ++index) {
			const TomlValue &entry = (*records)[index];
			if (!entry.is_table()) {
				return Fail(
					error, "ActInt menu entry is not a table in " + std::string(key) + ": " + path
				);
			}
			MenuSource source;
			if (!BuildMenuSource(entry.as_table(std::nothrow), index, &source, error)) {
				return false;
			}
			out->push_back(std::move(source));
		}
		return true;
	};

	std::vector<MenuSource> game_sources;
	std::vector<MenuSource> iscreen_sources;
	std::vector<MenuSource> iscreen_item_sources;
	if (!read_array("game_menus", &game_sources) ||
		!read_array("iscreen_menus", &iscreen_sources) ||
		!read_array("iscreen_item_menus", &iscreen_item_sources)) {
		return false;
	}

	std::set<int> game_types;
	for (const MenuSource &source : game_sources) {
		game_types.insert(source.type);
	}
	if (game_types.count(1) == 0 || game_types.count(2) == 0 ||
		game_types.count(FMENU_TARGETS_MENU) == 0) {
		return Fail(error, "ActInt menu source is missing a required menu type: " + path);
	}
	for (const MenuSource &source : iscreen_item_sources) {
		if (source.owner_item < 0) {
			return Fail(error, "ActInt iScreen item menu is missing item_id: " + path);
		}
	}
	if (ActIntSourceOnlyMode()) {
		return CreateMenus(game_sources, iscreen_sources, iscreen_item_sources, error);
	}
	return ReplaceMenus(game_sources, iscreen_sources, iscreen_item_sources, error);
}

bool SourceActIntMenusActive() {
	return g_source_menus_active;
}

std::string SourceActIntMenusParityReport() {
	return g_menus_parity_report;
}

} // namespace vangers::ui
