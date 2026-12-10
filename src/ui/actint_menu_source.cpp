#include "ui/actint_menu_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "settings/text_encoding.h"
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
};

struct MenuSource {
	int type = 0;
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
	std::string bml;
	std::string ibs;
	std::vector<int> keys;
	std::vector<int> up_keys;
	std::vector<int> down_keys;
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
		return Fail(error, "HUD menu item " + std::to_string(index) + " is missing a field");
	}
	item->name = *name;
	item->function = *function;
	item->font = *font;
	item->space = *space;
	item->flags = *flags;
	item->submenu_id = *submenu_id;
	item->keys = *keys;
	return true;
}

bool BuildMenuSource(
	const TomlTable &record,
	std::size_t index,
	MenuSource *menu,
	std::string *error
) {
	const auto type = GetInteger(record, "type");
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
	if (!type || !x || !y || !size_x || !size_y || !visible_items || !item_y || !active_time ||
		!cur_function || !flags || !vspace || !bcol || !anchor || !trigger_code || !keys ||
		!up_keys || !down_keys) {
		return Fail(error, "HUD menu " + std::to_string(index) + " is missing a field");
	}
	if (*type != 1 && *type != 2 && *type != FMENU_TARGETS_MENU) {
		return Fail(error, "HUD menu " + std::to_string(index) + " has an unexpected type");
	}
	menu->type = *type;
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
	if (const auto bml = GetString(record, "bml")) {
		menu->bml = *bml;
	}
	if (const auto ibs = GetString(record, "ibs")) {
		menu->ibs = *ibs;
	}

	const auto *items = GetTableArray(record, "items");
	if (items == nullptr || items->empty()) {
		return Fail(error, "HUD menu " + std::to_string(*type) + " has no items");
	}
	menu->items.reserve(items->size());
	for (std::size_t item_index = 0; item_index < items->size(); ++item_index) {
		const TomlValue &entry = (*items)[item_index];
		if (!entry.is_table()) {
			return Fail(error, "HUD menu item is not a table");
		}
		MenuItemSource item;
		if (!BuildItemSource(entry.as_table(std::nothrow), item_index, &item, error)) {
			return false;
		}
		menu->items.push_back(std::move(item));
	}
	return true;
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

	for (const MenuItemSource &item_source : source.items) {
		auto *item = new fncMenuItem;
		item->fnc_code = item_source.function;
		item->font = item_source.font;
		item->space = item_source.space;
		item->flags = item_source.flags;
		item->submenuID = item_source.submenu_id;
		const std::string name = vangers::settings::utf8_to_cp866(item_source.name);
		item->init_name(name.c_str());
		for (const int key : item_source.keys) {
			item->add_key(key);
		}
		menu->add_item(item);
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
	return CheckString(path + ".name", name, compiled->name, report) &&
		   CheckInt(path + ".function", source.function, compiled->fnc_code, report) &&
		   CheckInt(path + ".font", source.font, compiled->font, report) &&
		   CheckInt(path + ".space", source.space, compiled->space, report) &&
		   CheckInt(path + ".flags", source.flags, compiled->flags, report) &&
		   CheckInt(path + ".submenu_id", source.submenu_id, compiled->submenuID, report) &&
		   CheckKeys(path + ".keys", source.keys, compiled->scankey, report);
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
		compiled->upMenuItem != nullptr) {
		*report = path + ": unexpected prompt or up-menu data";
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

bool FindCompiledMenu(int type, fncMenu **menu, std::string *error) {
	fncMenu *found = nullptr;
	int count = 0;
	int remaining = aScrDisp->menuList->Size;
	for (auto *candidate = static_cast<fncMenu *>(aScrDisp->menuList->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<fncMenu *>(candidate->next), --remaining) {
		if (candidate->type != type || (candidate->flags & FM_ITEM_MENU)) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			"compiled HUD menu " + std::to_string(type) + " count is " + std::to_string(count)
		);
	}
	*menu = found;
	return true;
}

bool ReplaceMenus(const std::vector<MenuSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::vector<std::unique_ptr<fncMenu>> built;
	built.reserve(sources.size());
	std::vector<fncMenu *> targets;
	targets.reserve(sources.size());
	for (const MenuSource &source : sources) {
		fncMenu *menu = nullptr;
		if (!FindCompiledMenu(source.type, &menu, error)) {
			return false;
		}
		if (menu->bml != nullptr || menu->ibs != nullptr) {
			return Fail(error, "HUD menus must be replaced before ActInt init");
		}
		targets.push_back(menu);
		built.emplace_back(BuildMenu(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareMenu(sources[index], targets[index], &parity);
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
	const std::string path = LayoutSourceRoot() + "/data/actint/hud_menus/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error, "cannot parse HUD menu source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "HUD menu source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "menus");
	if (records == nullptr || records->size() != 3) {
		return Fail(error, "HUD menu source must contain exactly three menus: " + path);
	}
	std::vector<MenuSource> sources;
	sources.reserve(records->size());
	std::set<int> types;
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "HUD menu entry is not a table: " + path);
		}
		MenuSource source;
		if (!BuildMenuSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		if (!types.insert(source.type).second) {
			return Fail(error, "HUD menu type is duplicated: " + path);
		}
		sources.push_back(std::move(source));
	}
	if (types.count(1) == 0 || types.count(2) == 0 || types.count(FMENU_TARGETS_MENU) == 0) {
		return Fail(error, "HUD menu source is missing a required menu type: " + path);
	}
	return ReplaceMenus(sources, error);
}

bool SourceActIntMenusActive() {
	return g_source_menus_active;
}

std::string SourceActIntMenusParityReport() {
	return g_menus_parity_report;
}

} // namespace vangers::ui
