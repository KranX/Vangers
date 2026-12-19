#include "../legacy/legacy_state.h"
#include "ui/actint_surface_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


namespace vangers::ui {
namespace {

bool g_source_surfaces_active = false;
std::string g_surfaces_parity_report = "not checked";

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

std::vector<int> GetIntArray(const TomlTable &table, std::string_view key) {
	std::vector<int> result;
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return result;
	}
	const auto &array = value->as_array(std::nothrow);
	result.reserve(array.size());
	for (const TomlValue &entry : array) {
		if (!entry.is_integer()) {
			return {};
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

struct BmlSource {
	int id = 0;
	int flags = 0;
	int anchor = 0;
	std::optional<std::string> name;
};

struct IbsSource {
	int id = 0;
	int font = 0;
	std::optional<std::string> name;
	std::vector<int> ind_pos_x;
	std::vector<int> ind_pos_y;
	std::vector<int> back_ids;
};

struct ColorSchemeSource {
	int index = 0;
	std::vector<int> colors;
};

bool CreateSurfaces(
	const std::vector<BmlSource> &bmls,
	const std::vector<IbsSource> &ibss,
	int color_count,
	int color_len,
	const std::vector<ColorSchemeSource> &colors,
	std::string *error
) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->backList == nullptr || vangers::legacy::act_int_dispatcher()->ibsList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	if (color_count != static_cast<int>(colors.size()) || color_count < 1 || color_len < 1) {
		return Fail(error, "source color scheme meta is invalid");
	}
	if (vangers::legacy::color_schemes() != nullptr) {
		return Fail(error, "ActInt color schemes already exist");
	}
	for (const BmlSource &source : bmls) {
		auto *back = new bmlObject;
		back->ID = source.id;
		back->flags = source.flags;
		back->anchor = static_cast<unsigned int>(source.anchor);
		back->name = source.name ? CopyString(*source.name) : nullptr;
		vangers::legacy::act_int_dispatcher()->backList->connect(back);
	}
	for (const IbsSource &source : ibss) {
		auto *ibs = new ibsObject;
		ibs->ID = source.id;
		ibs->fontID = source.font;
		ibs->name = source.name ? CopyString(*source.name) : nullptr;
		for (int position = 0; position < 4; ++position) {
			ibs->indPosX[position] = source.ind_pos_x[position];
			ibs->indPosY[position] = source.ind_pos_y[position];
		}
		ibs->backObjIDs.assign(source.back_ids.begin(), source.back_ids.end());
		vangers::legacy::act_int_dispatcher()->ibsList->connect(ibs);
	}
	vangers::legacy::num_color_schemes() = color_count;
	vangers::legacy::color_scheme_len() = color_len;
	vangers::legacy::color_schemes() = new unsigned char *[color_count];
	for (int scheme = 0; scheme < color_count; ++scheme) {
		vangers::legacy::color_schemes()[scheme] = new unsigned char[color_len];
		for (int color = 0; color < color_len; ++color) {
			vangers::legacy::color_schemes()[scheme][color] =
				static_cast<unsigned char>(colors[scheme].colors[color]);
		}
	}
	g_surfaces_parity_report = "ok";
	g_source_surfaces_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntSurfaces(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/surfaces/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt surface source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt surface source root is not a table: " + path);
	}
	const TomlTable &root = document.as_table(std::nothrow);
	const auto *bml_records = GetTableArray(root, "bml_objects");
	const auto *ibs_records = GetTableArray(root, "ibs_objects");
	const auto *meta_records = GetTableArray(root, "color_scheme_meta");
	const auto *color_records = GetTableArray(root, "color_schemes");
	if (bml_records == nullptr || ibs_records == nullptr || meta_records == nullptr ||
		meta_records->size() != 1 || color_records == nullptr) {
		return Fail(error, "ActInt surface source is incomplete: " + path);
	}

	std::vector<BmlSource> bmls;
	bmls.reserve(bml_records->size());
	for (std::size_t index = 0; index < bml_records->size(); ++index) {
		const TomlValue &entry = (*bml_records)[index];
		if (!entry.is_table()) {
			return Fail(error, "BML surface entry is not a table: " + path);
		}
		const TomlTable &record = entry.as_table(std::nothrow);
		const auto id = GetInteger(record, "id");
		const auto flags = GetInteger(record, "flags");
		const auto anchor = GetInteger(record, "anchor");
		if (!id || !flags || !anchor) {
			return Fail(error, "BML surface " + std::to_string(index) + " is missing a field");
		}
		BmlSource source;
		source.id = *id;
		source.flags = *flags;
		source.anchor = *anchor;
		if (const auto name = GetString(record, "name")) {
			source.name = *name;
		}
		bmls.push_back(std::move(source));
	}

	std::vector<IbsSource> ibss;
	ibss.reserve(ibs_records->size());
	for (std::size_t index = 0; index < ibs_records->size(); ++index) {
		const TomlValue &entry = (*ibs_records)[index];
		if (!entry.is_table()) {
			return Fail(error, "IBS surface entry is not a table: " + path);
		}
		const TomlTable &record = entry.as_table(std::nothrow);
		const auto id = GetInteger(record, "id");
		const auto font = GetInteger(record, "font");
		if (!id || !font) {
			return Fail(error, "IBS surface " + std::to_string(index) + " is missing a field");
		}
		IbsSource source;
		source.id = *id;
		source.font = *font;
		source.ind_pos_x = GetIntArray(record, "ind_pos_x");
		source.ind_pos_y = GetIntArray(record, "ind_pos_y");
		source.back_ids = GetIntArray(record, "back_ids");
		if (source.ind_pos_x.size() != 4 || source.ind_pos_y.size() != 4) {
			return Fail(error, "IBS surface " + std::to_string(*id) + " has invalid positions");
		}
		if (const auto name = GetString(record, "name")) {
			source.name = *name;
		}
		ibss.push_back(std::move(source));
	}

	if (!(*meta_records)[0].is_table()) {
		return Fail(error, "color scheme meta is not a table");
	}
	const TomlTable &meta_table = (*meta_records)[0].as_table(std::nothrow);
	const auto color_count = GetInteger(meta_table, "count");
	const auto color_len = GetInteger(meta_table, "length");
	if (!color_count || !color_len) {
		return Fail(error, "color scheme meta is incomplete");
	}
	std::vector<ColorSchemeSource> colors;
	colors.reserve(color_records->size());
	for (std::size_t index = 0; index < color_records->size(); ++index) {
		const TomlValue &entry = (*color_records)[index];
		if (!entry.is_table()) {
			return Fail(error, "color scheme entry is not a table");
		}
		const TomlTable &record = entry.as_table(std::nothrow);
		const auto scheme_index = GetInteger(record, "index");
		if (!scheme_index) {
			return Fail(error, "color scheme " + std::to_string(index) + " has no index");
		}
		ColorSchemeSource source;
		source.index = *scheme_index;
		source.colors = GetIntArray(record, "colors");
		if (static_cast<int>(source.colors.size()) != *color_len) {
			return Fail(error, "color scheme " + std::to_string(*scheme_index) + " has no colors");
		}
		colors.push_back(std::move(source));
	}
	return CreateSurfaces(bmls, ibss, *color_count, *color_len, colors, error);
}

bool SourceActIntSurfacesActive() {
	return g_source_surfaces_active;
}

std::string SourceActIntSurfacesParityReport() {
	return g_surfaces_parity_report;
}

} // namespace vangers::ui
