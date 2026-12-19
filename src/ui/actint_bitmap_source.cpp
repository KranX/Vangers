#include "../legacy/legacy_state.h"
#include "ui/actint_bitmap_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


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

bool CreateMenus(const std::vector<BitmapMenuSource> &sources, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->b_menuList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	for (const BitmapMenuSource &source : sources) {
		vangers::legacy::act_int_dispatcher()->b_menuList->connect(BuildMenu(source));
	}
	g_bitmap_menus_parity_report = "ok";
	g_source_bitmap_menus_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntBitmapMenus(bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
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
	return CreateMenus(sources, error);
}

bool SourceActIntBitmapMenusActive() {
	return g_source_bitmap_menus_active;
}

std::string SourceActIntBitmapMenusParityReport() {
	return g_bitmap_menus_parity_report;
}

} // namespace vangers::ui
