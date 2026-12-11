#include "ui/actint_bitmap_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "ui/actint_source_mode.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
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

bool g_source_bitmap_menus_active = false;
std::string g_bitmap_menus_parity_report = "not checked";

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

struct BitmapItemSource {
	int id = 0;
	int x = 0;
	int y = 0;
	std::string bml;
};

struct BitmapMenuSource {
	int id = 0;
	int size_x = 0;
	int size_y = 0;
	int active_time = 0;
	int flags = 0;
	std::vector<BitmapItemSource> items;
};

bool BuildItemSource(
	const TomlTable &record,
	std::size_t index,
	BitmapItemSource *item,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto bml = GetString(record, "bml");
	if (!id || !x || !y || !bml || bml->empty()) {
		return Fail(error, "bitmap menu item " + std::to_string(index) + " is missing a field");
	}
	item->id = *id;
	item->x = *x;
	item->y = *y;
	item->bml = *bml;
	return true;
}

bool BuildMenuSource(
	const TomlTable &record,
	std::size_t index,
	BitmapMenuSource *menu,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto active_time = GetInteger(record, "active_time");
	const auto flags = GetInteger(record, "flags");
	if (!id || !size_x || !size_y || !active_time || !flags) {
		return Fail(error, "bitmap menu " + std::to_string(index) + " is missing a field");
	}
	if (*id <= 0 || *size_x <= 0 || *size_y <= 0) {
		return Fail(error, "bitmap menu " + std::to_string(index) + " has invalid geometry");
	}
	menu->id = *id;
	menu->size_x = *size_x;
	menu->size_y = *size_y;
	menu->active_time = *active_time;
	menu->flags = *flags;

	const auto *items = GetTableArray(record, "items");
	if (items == nullptr || items->empty()) {
		return Fail(error, "bitmap menu " + std::to_string(index) + " has no items");
	}
	menu->items.reserve(items->size());
	for (std::size_t item_index = 0; item_index < items->size(); ++item_index) {
		const TomlValue &entry = (*items)[item_index];
		if (!entry.is_table()) {
			return Fail(error, "bitmap menu item is not a table");
		}
		BitmapItemSource item;
		if (!BuildItemSource(entry.as_table(std::nothrow), item_index, &item, error)) {
			return false;
		}
		menu->items.push_back(std::move(item));
	}
	return true;
}

aciBitmapMenu *BuildMenu(const BitmapMenuSource &source) {
	auto *menu = new aciBitmapMenu;
	menu->ID = source.id;
	menu->SizeX = source.size_x;
	menu->SizeY = source.size_y;
	menu->activeCount = source.active_time;
	menu->flags = source.flags;
	menu->curCount = 0;
	for (const BitmapItemSource &item_source : source.items) {
		auto *item = new aciBitmapMenuItem;
		item->ID = item_source.id;
		item->PosX = item_source.x;
		item->PosY = item_source.y;
		item->init_name(const_cast<char *>(item_source.bml.c_str()));
		menu->add_item(item);
	}
	return menu;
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

bool CompareItem(
	const std::string &path,
	const BitmapItemSource &source,
	const aciBitmapMenuItem *compiled,
	std::string *report
) {
	if (!CheckInt(path + ".id", source.id, compiled->ID, report) ||
		!CheckInt(path + ".x", source.x, compiled->PosX, report) ||
		!CheckInt(path + ".y", source.y, compiled->PosY, report) ||
		!CheckInt(path + ".size_x", 0, compiled->SizeX, report) ||
		!CheckInt(path + ".size_y", 0, compiled->SizeY, report) ||
		!CheckInt(path + ".num_states", 0, compiled->numStates, report) ||
		!CheckInt(path + ".cur_state", 0, compiled->curState, report) ||
		!CheckInt(path + ".flags", 0, compiled->flags, report) ||
		!CheckString(path + ".bml", source.bml, compiled->fname, report)) {
		return false;
	}
	return true;
}

bool CompareMenu(
	const BitmapMenuSource &source,
	const aciBitmapMenu *compiled,
	std::string *report
) {
	const std::string path = "bitmap_menus[" + std::to_string(source.id) + "]";
	if (!CheckInt(path + ".id", source.id, compiled->ID, report) ||
		!CheckInt(path + ".size_x", source.size_x, compiled->SizeX, report) ||
		!CheckInt(path + ".size_y", source.size_y, compiled->SizeY, report) ||
		!CheckInt(path + ".x", 0, compiled->PosX, report) ||
		!CheckInt(path + ".y", 0, compiled->PosY, report) ||
		!CheckInt(path + ".active_time", source.active_time, compiled->activeCount, report) ||
		!CheckInt(path + ".cur_count", 0, compiled->curCount, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags, report)) {
		return false;
	}
	if (compiled->pictBuf != nullptr || compiled->upMenu != nullptr) {
		*report = path + ": unexpected runtime bitmap menu data";
		return false;
	}
	if (source.items.size() != static_cast<std::size_t>(compiled->items->Size)) {
		*report = path + ".items.size: source " + std::to_string(source.items.size()) +
				  " != compiled " + std::to_string(compiled->items->Size);
		return false;
	}
	const aciBitmapMenuItem *item = static_cast<const aciBitmapMenuItem *>(compiled->items->first);
	for (std::size_t index = 0; index < source.items.size(); ++index) {
		if (!CompareItem(
				path + ".items[" + std::to_string(index) + "]", source.items[index], item, report
			)) {
			return false;
		}
		item = static_cast<const aciBitmapMenuItem *>(item->next);
	}
	return true;
}

void SwapMenu(aciBitmapMenu *menu, aciBitmapMenu *source) {
	using std::swap;
	swap(menu->ID, source->ID);
	swap(menu->SizeX, source->SizeX);
	swap(menu->SizeY, source->SizeY);
	swap(menu->PosX, source->PosX);
	swap(menu->PosY, source->PosY);
	swap(menu->flags, source->flags);
	swap(menu->activeCount, source->activeCount);
	swap(menu->curCount, source->curCount);
	swap(menu->items, source->items);
	swap(menu->pictBuf, source->pictBuf);
	swap(menu->upMenu, source->upMenu);
}

bool FindCompiledMenu(int id, aciBitmapMenu **menu, std::string *error) {
	aciBitmapMenu *found = nullptr;
	int count = 0;
	int remaining = aScrDisp->b_menuList->Size;
	for (auto *candidate = static_cast<aciBitmapMenu *>(aScrDisp->b_menuList->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<aciBitmapMenu *>(candidate->next), --remaining) {
		if (candidate->ID != id) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			"compiled bitmap menu " + std::to_string(id) + " count is " + std::to_string(count)
		);
	}
	*menu = found;
	return true;
}

bool CreateMenus(const std::vector<BitmapMenuSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->b_menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	for (const BitmapMenuSource &source : sources) {
		aScrDisp->b_menuList->connect(BuildMenu(source));
	}
	g_bitmap_menus_parity_report = "ok";
	g_source_bitmap_menus_active = true;
	return true;
}

bool ReplaceMenus(const std::vector<BitmapMenuSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->b_menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	if (aScrDisp->b_menuList->Size != static_cast<int>(sources.size())) {
		return Fail(
			error,
			"source bitmap menu count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(aScrDisp->b_menuList->Size)
		);
	}
	std::vector<std::unique_ptr<aciBitmapMenu>> built;
	built.reserve(sources.size());
	std::vector<aciBitmapMenu *> targets;
	targets.reserve(sources.size());
	std::set<int> ids;
	for (const BitmapMenuSource &source : sources) {
		if (!ids.insert(source.id).second) {
			return Fail(error, "bitmap menu id is duplicated: " + std::to_string(source.id));
		}
		aciBitmapMenu *menu = nullptr;
		if (!FindCompiledMenu(source.id, &menu, error)) {
			return false;
		}
		if (menu->pictBuf != nullptr) {
			return Fail(error, "bitmap menus must be replaced before ActInt init");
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
	g_bitmap_menus_parity_report = parity;
	g_source_bitmap_menus_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntBitmapMenus(bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string path =
		LayoutSourceRoot() + "/data/actint/bitmaps/" + (low_res ? "low" : "high") + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt bitmap menu source " + path + ": " +
				FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt bitmap menu source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "bitmap_menus");
	if (records == nullptr || records->empty()) {
		return Fail(error, "ActInt bitmap menu source has no menus: " + path);
	}
	std::vector<BitmapMenuSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "ActInt bitmap menu entry is not a table: " + path);
		}
		BitmapMenuSource source;
		if (!BuildMenuSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	if (ActIntSourceOnlyMode()) {
		return CreateMenus(sources, error);
	}
	return ReplaceMenus(sources, error);
}

bool SourceActIntBitmapMenusActive() {
	return g_source_bitmap_menus_active;
}

std::string SourceActIntBitmapMenusParityReport() {
	return g_bitmap_menus_parity_report;
}

} // namespace vangers::ui
